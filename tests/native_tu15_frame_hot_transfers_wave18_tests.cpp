// Differential + refusal + sanitizer test suite for Wave 18 native frame direct transfers:
//   1.  native_frame_effect_event_timers       (0x17dc60, RET 0, full loop + transfer_abi)
//   2.  native_frame_effect_event_start_fast   (0x17b130, RET 0, all early-outs + const-dur + transfer_abi + random busy refusal)
//   3.  native_frame_mp_gametype_slot          (0x15cab0, RET 4, both table==0 and table!=0 paths)
//   4.  native_frame_weapon_firing_check       (0x106230, RET 0, full trigger loop)
//   5.  native_frame_havok_collector_init      (0x2e8fc0, RET 4, 100% native)
//   6.  native_frame_inverse_transform_point   (0x145200, RET 0, scale==0 / scale==1 / scale!=1 pure SSE)
//   7.  native_frame_object_orientation_fast   (0x0fa8c0, RET 4, all 3 early-exit paths + busy refusal)
//   8.  native_frame_mp_round_timer_fast       (0x13b990, RET 0, all 4 fast paths + expiry busy refusal)
//   9.  native_frame_team_hostility_fast       (0x1e7810 + 0xc1e90, RET 0, SP/invalid/other + MP busy refusal)
//   10. native_frame_anim_graph_search         (0x1e5250 + 0x1e5810, RET 0, all 4 phases + hit/miss)
//   11. native_frame_object_world_matrix       (0x0bc190 + 0x144bf0 + 0x145560, RET 4, parent==-1 and parent!=-1)
//   12. native_frame_object_activation_fast    (0x0bbbc0, RET 4, dl!=0 fast paths + dl==0 / d4!=-1 busy refusals)
#include "physics/runtime/native_tu15_frame_effect_event_timers_scope.hpp"
#include "physics/runtime/native_tu15_frame_effect_event_start_fast_scope.hpp"
#include "physics/runtime/native_tu15_frame_mp_gametype_slot_scope.hpp"
#include "physics/runtime/native_tu15_frame_weapon_firing_check_scope.hpp"
#include "physics/runtime/native_tu15_frame_havok_collector_init_scope.hpp"
#include "physics/runtime/native_tu15_frame_inverse_transform_point_scope.hpp"
#include "physics/runtime/native_tu15_frame_object_orientation_fast_scope.hpp"
#include "physics/runtime/native_tu15_frame_mp_round_timer_fast_scope.hpp"
#include "physics/runtime/native_tu15_frame_team_hostility_fast_scope.hpp"
#include "physics/runtime/native_tu15_frame_anim_graph_search_scope.hpp"
#include "physics/runtime/native_tu15_frame_object_world_matrix_scope.hpp"
#include "physics/runtime/native_tu15_frame_object_activation_fast_scope.hpp"
#include "native_tu15_motion_transfer_common.hpp"
#include <bit>
#include <cmath>
#include <cstdio>
#include <cstring>
#include <optional>
#include <random>
#include <utility>
#include <vector>

namespace {
using namespace motion_transfer_test;
using namespace halo2::physics_step_detail;
using Owner = halo2::native_frame_tick::Owner;
using Image = halo2::SourcePhysicsContactImage;
using WState = halo2::physics_world_runtime_detail::WorldState;

Word sext(Word v, unsigned bytes) {
    if (bytes == 1u) return static_cast<Word>(static_cast<std::int32_t>(static_cast<std::int8_t>(v & 0xffu)));
    if (bytes == 2u) return static_cast<Word>(static_cast<std::int32_t>(static_cast<std::int16_t>(v & 0xffffu)));
    return v;
}

struct Harness {
    SourceRuntimeMemory bank;
    Services services;
    Observer empty_obs;
    Serial serial{bank, Serial::Visibility::CallBoundary};
    Word pc{};
    bool trace{}, second_trace{}, body_pose_publication_active{};
    std::optional<std::pair<Word, Word>> nested_caller_frame{};
    bool watching{};
    unsigned execution_depth{1};
    std::vector<Word> vehicle_input_resets;

    struct DummyRequired {
        Harness *self;
        void operator()(SourcePhysicsContactMemory &, const SourcePhysicsContactRuntimeCall &, Abi &,
                        const Observer &) const {}
        static bool matches(const Services::RequiredOwner &fn, const void *ctx) noexcept {
            const auto *p = fn.target<DummyRequired>();
            return p && p->self == ctx;
        }
    };
    static bool valid_frame_transfer(const void *ctx, const Owner &owner, const Services &active) noexcept {
        const auto &self = *static_cast<const Harness *>(ctx);
        return &active == &self.services && owner.receipts == &self && &owner.bank == &self.bank &&
               &owner.cursor == &self.pc && &owner.serial == &self.serial &&
               active.immutable_instruction_cursor.identifies(active) &&
               DummyRequired::matches(active.required_owner, &self);
    }
    static bool unwatched(const void *ctx, Word, std::size_t) noexcept {
        return !static_cast<const Harness *>(ctx)->watching;
    }
    Owner owner() { return Owner{bank, serial, this, pc, stack, stack + 0x2000u, unwatched}; }
    void init_services() {
        services.instruction = [this](Word p) { pc = p; };
        services.instruction_cursor = {&pc, &trace, &second_trace, literal_sites, std::this_thread::get_id(),
                                       &services.instruction.target_type(), true, true};
        services.required_owner = DummyRequired{this};
        services.required_owner_policy = {&services.required_owner.target_type(),
                                          std::this_thread::get_id(), this, DummyRequired::matches};
        PhysicsLiveWorldTu15::seal(services);
    }
    void mount_page(Word base, std::size_t size = 0x1000u) {
        std::vector<std::byte> zeros(size, std::byte{0});
        bank.mount(base, zeros, Access::ReadWrite, "test");
    }
    void put32(Word addr, Word v) { bank.write(addr, std::as_bytes(std::span(&v, 1))); }
    void put16(Word addr, std::uint16_t v) { bank.write(addr, std::as_bytes(std::span(&v, 1))); }
    void put8(Word addr, std::uint8_t v) { bank.write(addr, std::as_bytes(std::span(&v, 1))); }
    void putf(Word addr, float v) { put32(addr, std::bit_cast<Word>(v)); }
};

struct MockPort {
    WState &s;
    std::array<Word, 8> gp;
    decltype(WState::flags) flags;
    Word *cursor;
    void *trace = nullptr;
};

Abi make_abi(std::mt19937 &rng, Word sp, unsigned x87_depth = 0) {
    Abi a{};
    for (auto &g : a.gp) g = std::uint32_t(rng());
    a.gp[4] = sp;
    a.eflags = 0x202u | (std::uint32_t(rng()) & 0x8d5u);
    a.floating_point = halo2::SourcePhysicsFactoryFloatingPoint{0x27fu, 0x1f80u};
    a.x87_depth = static_cast<std::uint8_t>(x87_depth);
    a.x87_status = static_cast<std::uint16_t>(((8u - x87_depth) & 7u) << 11u);
    for (unsigned i = 0; i < x87_depth; ++i) a.x87[i] = static_cast<long double>(int(rng() % 50) - 25) * 0.5L;
    for (auto &x : a.xmm) for (auto &w : x) w = Word(rng());
    return a;
}

float rand_f(std::mt19937 &rng) {
    return static_cast<float>(static_cast<int>(rng() % 2001) - 1000) * 0.05f;
}

void assert_eq(const char *tag, const Abi &ref, const Abi &dir, Word ref_pc, Word dir_pc,
               const Harness &hr, const Harness &hd, std::initializer_list<std::pair<Word, std::size_t>> mems) {
    if (ref.gp != dir.gp) {
        std::fprintf(stderr, "FAIL %s: GP mismatch\n", tag);
        for (int i = 0; i < 8; ++i)
            if (ref.gp[i] != dir.gp[i]) std::fprintf(stderr, "  gp[%d]: ref=0x%08x dir=0x%08x\n", i, ref.gp[i], dir.gp[i]);
        std::exit(1);
    }
    if ((ref.eflags & 0x8d5u) != (dir.eflags & 0x8d5u)) {
        std::fprintf(stderr, "FAIL %s: EFLAGS ref=0x%x dir=0x%x\n", tag, ref.eflags, dir.eflags);
        std::exit(1);
    }
    if (ref.xmm != dir.xmm) {
        std::fprintf(stderr, "FAIL %s: XMM mismatch\n", tag);
        std::exit(1);
    }
    if (ref.x87_depth != dir.x87_depth || ref.x87_status != dir.x87_status) {
        std::fprintf(stderr, "FAIL %s: x87 mismatch\n", tag);
        std::exit(1);
    }
    if (ref_pc != dir_pc) {
        std::fprintf(stderr, "FAIL %s: cursor ref=0x%x dir=0x%x\n", tag, ref_pc, dir_pc);
        std::exit(1);
    }
    for (auto [addr, len] : mems) {
        std::vector<std::byte> a(len), b(len);
        hr.bank.read(addr, a);
        hd.bank.read(addr, b);
        if (a != b) {
            std::fprintf(stderr, "FAIL %s: mem [0x%x..+0x%zx] mismatch\n", tag, addr, len);
            std::exit(1);
        }
    }
}

void ref_17dc60(WState &s) {
    s.set(0, r(s.memory, 0xfcu + s.gp[2], 4), 4, 0);
    s.flags.minus(s.reg(0, 4, 0), 0xffffffffu, 4);
    if (s.flags.zf) goto L17dcd6;
    s.xmm[1] = _mm_xor_ps(s.xmm[1], s.xmm[1]);
    s.xmm[2] = _mm_set_ss(f(r(s.memory, 0x46a0d0u, 4)));
    s.push(0x17dc76u, s.reg(5, 4, 0));
    s.push(0x17dc77u, s.reg(6, 4, 0));
    s.set(6, r(s.memory, 0x51df74u, 4), 4, 0);
L17dc80:
    s.set(1, r(s.memory, 0x44u + s.gp[6], 4), 4, 0);
    s.set(5, sext(r(s.memory, 0x5cu + s.gp[2], 2), 2), 4, 0);
    s.set(0, s.flags.logic(s.reg(0, 4, 0) & 0xffffu, 4), 4, 0);
    s.set(0, s.flags.product(s.reg(0, 4, 0), 0x54u), 4, 0);
    s.set(0, s.flags.plus(s.reg(0, 4, 0), s.reg(1, 4, 0), 4), 4, 0);
    s.set(1, r(s.memory, 0x14u + s.gp[0], 4), 4, 0);
    s.flags.minus(s.reg(1, 4, 0), s.reg(5, 4, 0), 4);
    if (!s.flags.zf) goto L17dcc0;
    s.xmm[0] = _mm_set_ss(f(r(s.memory, 0x64u + s.gp[2], 4)));
    w(s.memory, s.observe, 0x17dc9du, 0xcu + s.gp[0], 1, s.flags.logic(r(s.memory, 0xcu + s.gp[0], 1) | 1u, 1));
    s.flags.scalar_compare(s.xmm[0], s.xmm[1], false);
    w(s.memory, s.observe, 0x17dca4u, 4u + s.gp[0], 4, u(_mm_cvtss_f32(s.xmm[1])));
    if (s.flags.cf || s.flags.zf) goto L17dcb9;
    s.xmm[3] = _mm_div_ss(s.xmm[2], s.xmm[0]);
    w(s.memory, s.observe, 0x17dcb2u, 8u + s.gp[0], 4, u(_mm_cvtss_f32(s.xmm[3])));
    goto L17dccc;
L17dcb9:
    w(s.memory, s.observe, 0x17dcb9u, 8u + s.gp[0], 4, u(_mm_cvtss_f32(s.xmm[2])));
    goto L17dccc;
L17dcc0:
    s.set(5, sext(r(s.memory, 0x5eu + s.gp[2], 2), 2), 4, 0);
    s.flags.minus(s.reg(1, 4, 0), s.reg(5, 4, 0), 4);
    if (!s.flags.zf) goto L17dccc;
    w(s.memory, s.observe, 0x17dcc8u, 0xcu + s.gp[0], 1, s.flags.logic(r(s.memory, 0xcu + s.gp[0], 1) & 0xfeu, 1));
L17dccc:
    s.set(0, r(s.memory, 0x38u + s.gp[0], 4), 4, 0);
    s.flags.minus(s.reg(0, 4, 0), 0xffffffffu, 4);
    if (!s.flags.zf) goto L17dc80;
    s.set(6, s.pop(), 4, 0);
    s.set(5, s.pop(), 4, 0);
L17dcd6:
    if (s.services.instruction) s.services.instruction(0x17dcd6u);
    s.pop();
}

void ref_17b130(WState &s) {
    s.flags.minus(s.reg(2, 4, 0), 0xffffffffu, 4);
    if (s.flags.zf) goto L17b1ed;
    s.set(1, r(s.memory, 0x4f720cu, 4), 4, 0);
    s.set(0, s.reg(2, 4, 0), 4, 0);
    s.push(0x17b141u, s.reg(6, 4, 0));
    s.set(6, r(s.memory, 0x38u + s.gp[1], 4), 4, 0);
    s.set(0, s.flags.logic(s.reg(0, 4, 0) & 0xffffu, 4), 4, 0);
    s.flags.minus(s.reg(0, 4, 0), s.reg(6, 4, 0), 4);
    if (s.flags.sf == s.flags.of) goto L17b1ec;
    s.set(6, r(s.memory, 0x24u + s.gp[1], 4), 4, 0);
    s.set(6, s.flags.product(s.reg(6, 4, 0), s.reg(0, 4, 0)), 4, 0);
    s.set(6, s.flags.plus(s.reg(6, 4, 0), r(s.memory, 0x44u + s.gp[1], 4), 4), 4, 0);
    s.set(0, r(s.memory, s.gp[6], 2), 2, 0);
    s.flags.logic(s.reg(0, 2, 0), 2);
    if (s.flags.zf) goto L17b1ec;
    s.set(0, sext(s.reg(0, 2, 0), 2), 4, 0);
    s.set(2, s.flags.right(s.reg(2, 4, 0), 0x10u, 4, true), 4, 0);
    s.flags.minus(s.reg(0, 4, 0), s.reg(2, 4, 0), 4);
    if (!s.flags.zf) goto L17b1ec;
    s.set(1, r(s.memory, 4u + s.gp[6], 4), 4, 0);
    s.set(2, r(s.memory, 0x4f0414u, 4), 4, 0);
    s.set(1, s.flags.logic(s.reg(1, 4, 0) & 0xffffu, 4), 4, 0);
    s.set(1, s.flags.shift(s.reg(1, 4, 0), 4u, 4), 4, 0);
    s.flags.logic(s.reg(7, 2, 0), 2);
    s.set(1, r(s.memory, 8u + s.gp[1] + s.gp[2], 4), 4, 0);
    if (s.flags.sf != s.flags.of) goto L17b1ec;
    s.set(2, r(s.memory, 0x14u + s.gp[1], 4), 4, 0);
    s.set(0, sext(s.reg(7, 2, 0), 2), 4, 0);
    s.flags.minus(s.reg(0, 4, 0), s.reg(2, 4, 0), 4);
    if (s.flags.sf == s.flags.of) goto L17b1ec;
    s.set(2, r(s.memory, 0x18u + s.gp[1], 4), 4, 0);
    s.set(0, s.flags.product(s.reg(0, 4, 0), 0x38u), 4, 0);
    w(s.memory, s.observe, 0x17b19cu, 2u + s.gp[6], 1, s.flags.logic(r(s.memory, 2u + s.gp[6], 1) & 0xfeu, 1));
    s.xmm[0] = _mm_xor_ps(s.xmm[0], s.xmm[0]);
    s.set(0, s.flags.plus(s.reg(0, 4, 0), s.reg(2, 4, 0), 4), 4, 0);
    s.set(1, s.reg(0, 4, 0), 4, 0);
    w(s.memory, s.observe, 0x17b1a7u, 0x5cu + s.gp[6], 2, s.reg(7, 2, 0));
    w(s.memory, s.observe, 0x17b1abu, 0x60u + s.gp[6], 4, u(_mm_cvtss_f32(s.xmm[0])));
    s.xmm[0] = _mm_set_ss(f(r(s.memory, 8u + s.gp[1], 4)));
    s.flags.scalar_compare(s.xmm[0], _mm_set_ss(f(r(s.memory, 0xcu + s.gp[1], 4))), true);
    s.set(0, s.flags.bits() | 2u, 1, 8);
    s.flags.logic(s.reg(0, 1, 8) & 0x44u, 1);
    s.set(0, r(s.memory, 8u + s.gp[1], 4), 4, 0);
    if (s.flags.pf) std::exit(2);
    w(s.memory, s.observe, 0x17b1c2u, 0x64u + s.gp[6], 4, s.reg(0, 4, 0));
    s.set(2, s.reg(6, 4, 0), 4, 0);
    s.set(6, s.pop(), 4, 0);
    ref_17dc60(s);
    return;
L17b1ec:
    s.set(6, s.pop(), 4, 0);
L17b1ed:
    if (s.services.instruction) s.services.instruction(0x17b1edu);
    s.pop();
}

void ref_15cab0(WState &s) {
    s.set(1, r(s.memory, 0x4f63b8u, 4), 4, 0);
    s.set(1, r(s.memory, 0xc14u + s.gp[1], 4), 4, 0);
    s.push(0x15cabcu, s.reg(5, 4, 0));
    s.set(5, r(s.memory, 8u + s.gp[4], 4), 4, 0);
    s.push(0x15cac1u, s.reg(6, 4, 0));
    s.set(6, r(s.memory, 0x56dfa0u + s.gp[1] * 4u, 4), 4, 0);
    s.set(0, s.flags.logic(s.reg(0, 4, 0) | 0xffffffffu, 4), 4, 0);
    s.flags.logic(s.reg(6, 4, 0), 4);
    if (s.flags.zf) goto L15cb40;
    s.set(6, s.flags.logic(0u, 4), 4, 0);
    s.flags.logic(s.reg(5, 4, 0), 4);
    if (s.flags.zf || (s.flags.sf != s.flags.of)) goto L15cb33;
    s.push(0x15cad6u, s.reg(3, 4, 0));
L15cad7:
    s.set(1, r(s.memory, s.gp[7] + s.gp[6] * 2u, 2), 2, 0);
    s.set(3, sext(s.reg(1, 2, 0), 2), 4, 0);
    s.flags.minus(s.reg(3, 4, 0), s.reg(2, 4, 0), 4);
    s.set(3, s.flags.zf, 1, 0);
    s.flags.minus(s.reg(2, 4, 0), 9u, 4);
    if (s.flags.zf) goto L15caed;
    s.flags.minus(s.reg(2, 4, 0), 1u, 4);
    if (!s.flags.zf) goto L15cafb;
L15caed:
    s.flags.minus(s.reg(1, 2, 0), 9u, 2);
    if (s.flags.zf) goto L15caf9;
    s.flags.minus(s.reg(1, 2, 0), 1u, 2);
    if (!s.flags.zf) goto L15cafb;
L15caf9: s.set(3, 1u, 1, 0);
L15cafb:
    s.flags.minus(s.reg(1, 2, 0), 0xcu, 2);
    if (!s.flags.zf) goto L15cb06;
    s.set(3, s.flags.logic(s.reg(3, 1, 0) | 1u, 1), 1, 0);
    goto L15cb29;
L15cb06:
    s.flags.minus(s.reg(1, 2, 0), 0xdu, 2);
    if (!s.flags.zf) goto L15cb1d;
L15cb0c:
    s.flags.minus(s.reg(2, 4, 0), 1u, 4);
    if (s.flags.zf) goto L15cb25;
    s.flags.minus(s.reg(2, 4, 0), 9u, 4);
    if (s.flags.zf) goto L15cb25;
    s.set(1, 1u, 4, 0);
    goto L15cb27;
L15cb1d:
    s.flags.minus(s.reg(1, 2, 0), 0xeu, 2);
    if (!s.flags.zf) goto L15cb29;
    goto L15cb0c;
L15cb25: s.set(1, s.flags.logic(0u, 4), 4, 0);
L15cb27: s.set(3, s.flags.logic(s.reg(3, 1, 0) | s.reg(1, 1, 0), 1), 1, 0);
L15cb29:
    s.flags.logic(s.reg(3, 1, 0), 1);
    if (!s.flags.zf) goto L15cb38;
    s.set(6, s.flags.increment(s.reg(6, 4, 0), 4, false), 4, 0);
    s.flags.minus(s.reg(6, 4, 0), s.reg(5, 4, 0), 4);
    if (s.flags.sf != s.flags.of) goto L15cad7;
    s.set(3, s.pop(), 4, 0);
L15cb33:
    s.set(6, s.pop(), 4, 0); s.set(5, s.pop(), 4, 0);
    if (s.services.instruction) s.services.instruction(0x15cb35u);
    s.pop(); s.gp[4] += 4u; return;
L15cb38:
    s.set(3, s.pop(), 4, 0); s.set(0, s.reg(6, 4, 0), 4, 0);
    s.set(6, s.pop(), 4, 0); s.set(5, s.pop(), 4, 0);
    if (s.services.instruction) s.services.instruction(0x15cb3du);
    s.pop(); s.gp[4] += 4u; return;
L15cb40:
    s.set(1, s.flags.logic(0u, 4), 4, 0);
    s.flags.logic(s.reg(5, 4, 0), 4);
    if (s.flags.zf || (s.flags.sf != s.flags.of)) goto L15cb33;
L15cb46:
    s.flags.minus(r(s.memory, s.gp[7] + s.gp[1] * 2u, 2), 0u, 2);
    if (s.flags.zf) goto L15cb57;
    s.set(1, s.flags.increment(s.reg(1, 4, 0), 4, false), 4, 0);
    s.flags.minus(s.reg(1, 4, 0), s.reg(5, 4, 0), 4);
    if (s.flags.sf != s.flags.of) goto L15cb46;
    s.set(6, s.pop(), 4, 0); s.set(5, s.pop(), 4, 0);
    if (s.services.instruction) s.services.instruction(0x15cb54u);
    s.pop(); s.gp[4] += 4u; return;
L15cb57:
    s.set(6, s.pop(), 4, 0); s.set(0, s.reg(1, 4, 0), 4, 0); s.set(5, s.pop(), 4, 0);
    if (s.services.instruction) s.services.instruction(0x15cb5bu);
    s.pop(); s.gp[4] += 4u;
}

void ref_106230(WState &s) {
    s.set(1, r(s.memory, 0x4ecbd0u, 4), 4, 0);
    s.set(2, r(s.memory, 0x44u + s.gp[1], 4), 4, 0);
    s.set(0, s.flags.logic(s.reg(0, 4, 0) & 0xffffu, 4), 4, 0);
    s.set(0, s.gp[0] * 3u, 4, 0);
    s.set(1, r(s.memory, 8u + s.gp[2] + s.gp[0] * 4u, 4), 4, 0);
    s.set(0, r(s.memory, s.gp[1], 4), 4, 0);
    s.set(2, r(s.memory, 0x4f0414u, 4), 4, 0);
    s.set(0, s.flags.logic(s.reg(0, 4, 0) & 0xffffu, 4), 4, 0);
    s.set(0, s.flags.shift(s.reg(0, 4, 0), 4u, 4), 4, 0);
    s.push(0x106255u, s.reg(7, 4, 0));
    s.set(7, r(s.memory, 8u + s.gp[0] + s.gp[2], 4), 4, 0);
    s.set(2, r(s.memory, 0x2c8u + s.gp[7], 4), 4, 0);
    s.set(0, s.flags.logic(0u, 1), 1, 0);
    s.flags.logic(s.reg(2, 4, 0), 4);
    if (s.flags.zf || (s.flags.sf != s.flags.of)) goto L10629e;
    s.push(0x106266u, s.reg(6, 4, 0));
    s.set(6, 0x20cu + s.gp[1], 4, 0);
L106270:
    s.set(1, r(s.memory, s.gp[6], 1), 1, 0);
    s.flags.minus(s.reg(1, 1, 0), 3u, 1); if (s.flags.zf) goto L106295;
    s.flags.minus(s.reg(1, 1, 0), 7u, 1); if (s.flags.zf) goto L106295;
    s.flags.minus(s.reg(1, 1, 0), 5u, 1); if (s.flags.zf) goto L106295;
    s.flags.minus(s.reg(1, 1, 0), 6u, 1); if (s.flags.zf) goto L106295;
    s.flags.minus(s.reg(1, 1, 0), 2u, 1); if (!s.flags.zf) goto L106297;
    s.flags.minus(r(s.memory, 0x294u + s.gp[7], 2), 0u, 2); if (s.flags.zf) goto L106297;
L106295: s.set(0, 1u, 1, 0);
L106297:
    s.set(6, s.flags.plus(s.reg(6, 4, 0), 0xcu, 4), 4, 0);
    s.set(2, s.flags.increment(s.reg(2, 4, 0), 4, true), 4, 0);
    if (!s.flags.zf) goto L106270;
    s.set(6, s.pop(), 4, 0);
L10629e:
    s.set(7, s.pop(), 4, 0);
    if (s.services.instruction) s.services.instruction(0x10629fu);
    s.pop();
}

void ref_2e8fc0(WState &s) {
    s.set(0, s.reg(1, 4, 0), 4, 0);
    s.set(1, r(s.memory, 4u + s.gp[4], 4), 4, 0);
    w(s.memory, s.observe, 0x2e8fc6u, 6u + s.gp[0], 2, 1u);
    w(s.memory, s.observe, 0x2e8fccu, 8u + s.gp[0], 4, 0u);
    w(s.memory, s.observe, 0x2e8fd3u, 0xcu + s.gp[0], 4, s.reg(1, 4, 0));
    w(s.memory, s.observe, 0x2e8fd6u, s.gp[0], 4, 0x4613a0u);
    if (s.services.instruction) s.services.instruction(0x2e8fdcu);
    s.pop(); s.gp[4] += 4u;
}

void ref_145200(WState &s) {
    s.xmm[1] = _mm_set_ss(f(r(s.memory, s.gp[1], 4)));
    s.xmm[0] = _mm_xor_ps(s.xmm[0], s.xmm[0]);
    s.flags.scalar_compare(s.xmm[1], s.xmm[0], true);
    s.set(0, s.flags.bits() | 2u, 1, 8);
    s.flags.logic(s.reg(0, 1, 8) & 0x44u, 1);
    if (!s.flags.pf) {
        w(s.memory, s.observe, 0x1452dfu, s.gp[2], 4, u(_mm_cvtss_f32(s.xmm[0])));
        w(s.memory, s.observe, 0x1452e3u, 4u + s.gp[2], 4, u(_mm_cvtss_f32(s.xmm[0])));
        w(s.memory, s.observe, 0x1452e8u, 8u + s.gp[2], 4, u(_mm_cvtss_f32(s.xmm[0])));
        s.set(0, s.reg(2, 4, 0), 4, 0);
        if (s.services.instruction) s.services.instruction(0x1452efu);
        s.pop(); return;
    }
    s.xmm[4] = _mm_set_ss(f(r(s.memory, s.gp[1], 4)));
    s.xmm[3] = _mm_set_ss(f(r(s.memory, 0x46a0d0u, 4)));
    s.xmm[0] = _mm_sub_ss(_mm_set_ss(f(r(s.memory, s.gp[6], 4))), _mm_set_ss(f(r(s.memory, 0x28u + s.gp[1], 4))));
    s.xmm[1] = _mm_sub_ss(_mm_set_ss(f(r(s.memory, 4u + s.gp[6], 4))), _mm_set_ss(f(r(s.memory, 0x2cu + s.gp[1], 4))));
    s.xmm[2] = _mm_sub_ss(_mm_set_ss(f(r(s.memory, 8u + s.gp[6], 4))), _mm_set_ss(f(r(s.memory, 0x30u + s.gp[1], 4))));
    s.flags.scalar_compare(s.xmm[4], s.xmm[3], true);
    s.set(0, s.flags.bits() | 2u, 1, 8);
    s.flags.logic(s.reg(0, 1, 8) & 0x44u, 1);
    if (s.flags.pf) {
        s.xmm[3] = _mm_div_ss(s.xmm[3], s.xmm[4]);
        s.xmm[4] = _mm_mul_ss(s.xmm[3], s.xmm[0]); s.xmm[0] = s.xmm[4];
        s.xmm[4] = _mm_mul_ss(s.xmm[3], s.xmm[1]);
        s.xmm[3] = _mm_mul_ss(s.xmm[3], s.xmm[2]);
        s.xmm[1] = s.xmm[4]; s.xmm[2] = s.xmm[3];
    }
    s.xmm[3] = _mm_mul_ss(_mm_set_ss(f(r(s.memory, 0xcu + s.gp[1], 4))), s.xmm[2]);
    s.xmm[4] = _mm_mul_ss(_mm_set_ss(f(r(s.memory, 8u + s.gp[1], 4))), s.xmm[1]);
    s.xmm[3] = _mm_add_ss(s.xmm[3], s.xmm[4]);
    s.xmm[4] = _mm_mul_ss(_mm_set_ss(f(r(s.memory, 4u + s.gp[1], 4))), s.xmm[0]);
    s.xmm[3] = _mm_add_ss(s.xmm[3], s.xmm[4]);
    w(s.memory, s.observe, 0x145288u, s.gp[2], 4, u(_mm_cvtss_f32(s.xmm[3])));
    s.xmm[3] = _mm_mul_ss(_mm_set_ss(f(r(s.memory, 0x18u + s.gp[1], 4))), s.xmm[2]);
    s.xmm[4] = _mm_mul_ss(_mm_set_ss(f(r(s.memory, 0x14u + s.gp[1], 4))), s.xmm[1]);
    s.xmm[3] = _mm_add_ss(s.xmm[3], s.xmm[4]);
    s.xmm[4] = _mm_mul_ss(_mm_set_ss(f(r(s.memory, 0x10u + s.gp[1], 4))), s.xmm[0]);
    s.xmm[3] = _mm_add_ss(s.xmm[3], s.xmm[4]);
    w(s.memory, s.observe, 0x1452afu, 4u + s.gp[2], 4, u(_mm_cvtss_f32(s.xmm[3])));
    s.xmm[3] = _mm_mul_ss(_mm_set_ss(f(r(s.memory, 0x24u + s.gp[1], 4))), s.xmm[2]);
    s.xmm[2] = _mm_mul_ss(_mm_set_ss(f(r(s.memory, 0x20u + s.gp[1], 4))), s.xmm[1]);
    s.xmm[1] = _mm_set_ss(f(r(s.memory, 0x1cu + s.gp[1], 4)));
    s.xmm[3] = _mm_add_ss(s.xmm[3], s.xmm[2]);
    s.xmm[1] = _mm_mul_ss(s.xmm[1], s.xmm[0]);
    s.xmm[3] = _mm_add_ss(s.xmm[3], s.xmm[1]);
    w(s.memory, s.observe, 0x1452d7u, 8u + s.gp[2], 4, u(_mm_cvtss_f32(s.xmm[3])));
    s.set(0, s.reg(2, 4, 0), 4, 0);
    if (s.services.instruction) s.services.instruction(0x1452deu);
    s.pop();
}

void ref_fa8c0(WState &s) {
    s.set(1, r(s.memory, 0x4ecbd0u, 4), 4, 0);
    s.set(2, r(s.memory, 0x44u + s.gp[1], 4), 4, 0);
    s.push(0xfa8c9u, s.reg(3, 4, 0));
    s.push(0xfa8cau, s.reg(5, 4, 0));
    s.set(5, r(s.memory, 0xcu + s.gp[4], 4), 4, 0);
    s.set(0, s.flags.logic(s.reg(5, 4, 0) & 0xffffu, 4), 4, 0);
    s.set(0, s.gp[0] * 3u, 4, 0);
    s.set(3, r(s.memory, 8u + s.gp[2] + s.gp[0] * 4u, 4), 4, 0);
    s.flags.minus(r(s.memory, 0x14u + s.gp[3], 4), 0xffffffffu, 4);
    if (!s.flags.zf) goto Lfaa2a;
    s.set(0, s.flags.right(r(s.memory, 4u + s.gp[3], 4), 7u, 4, false), 4, 0);
    s.flags.logic(s.reg(0, 1, 0) & 1u, 1);
    if (!s.flags.zf) goto Lfaa2a;
    s.set(1, r(s.memory, s.gp[3], 4), 4, 0);
    s.set(2, r(s.memory, 0x4f0414u, 4), 4, 0);
    s.set(1, s.flags.shift(s.flags.logic(s.reg(1, 4, 0) & 0xffffu, 4), 4u, 4), 4, 0);
    s.set(0, r(s.memory, 8u + s.gp[1] + s.gp[2], 4), 4, 0);
    s.flags.logic(r(s.memory, 0xbcu + s.gp[0], 1) & 1u, 1);
    if (!s.flags.zf) std::exit(2);
Lfaa2a:
    s.set(5, s.pop(), 4, 0); s.set(3, s.pop(), 4, 0);
    if (s.services.instruction) s.services.instruction(0xfaa2cu);
    s.pop(); s.gp[4] += 4u;
}

void ref_13b990(WState &s) {
    s.set(0, r(s.memory, 0x4f3218u, 4), 4, 0);
    s.set(1, r(s.memory, 0x1128u + s.gp[0], 1), 1, 0);
    s.flags.logic(s.reg(1, 1, 0), 1);
    if (s.flags.zf) goto L13b9e7;
    s.set(1, r(s.memory, 0x112cu + s.gp[0], 4), 4, 0);
    s.flags.logic(s.reg(1, 4, 0), 4);
    if (s.flags.zf || (s.flags.sf != s.flags.of)) goto L13b9e7;
    s.set(2, r(s.memory, 0x1129u + s.gp[0], 1), 1, 0);
    s.set(1, s.flags.increment(s.reg(1, 4, 0), 4, true), 4, 0);
    s.flags.logic(s.reg(2, 1, 0), 1);
    w(s.memory, s.observe, 0x13b9b2u, 0x112cu + s.gp[0], 4, s.reg(1, 4, 0));
    if (!s.flags.zf) goto L13b9e7;
    s.set(0, r(s.memory, 0x51df54u, 4), 4, 0);
    s.xmm[1] = _mm_set_ss(f(r(s.memory, 0x46a11cu, 4)));
    s.xmm[0] = _mm_cvtsi32_ss(s.xmm[0], si(s.reg(1, 4, 0)));
    s.xmm[0] = _mm_mul_ss(s.xmm[0], _mm_set_ss(f(r(s.memory, 4u + s.gp[0], 4))));
    s.flags.scalar_compare(s.xmm[1], s.xmm[0], false);
    if (!s.flags.cf) std::exit(2);
L13b9e7:
    if (s.services.instruction) s.services.instruction(0x13b9e7u);
    s.pop();
}

void ref_1e7810(WState &s) {
    s.flags.minus(s.reg(1, 2, 0), 0xffffu, 2);
    s.set(0, 1u, 1, 0);
    if (s.flags.zf) goto L1e787a;
    s.flags.minus(s.reg(6, 2, 0), 0xffffu, 2);
    if (s.flags.zf) goto L1e787a;
    s.set(2, r(s.memory, 0x4f3218u, 4), 4, 0);
    s.set(2, r(s.memory, 8u + s.gp[2], 4), 4, 0);
    s.flags.minus(s.reg(2, 4, 0), 1u, 4);
    if (!s.flags.zf) goto L1e7866;
    s.flags.logic(s.reg(1, 2, 0), 2); if (s.flags.sf != s.flags.of) goto L1e787c;
    s.flags.minus(s.reg(1, 2, 0), 0x10u, 2); if (s.flags.sf == s.flags.of) goto L1e787c;
    s.flags.logic(s.reg(6, 2, 0), 2); if (s.flags.sf != s.flags.of) goto L1e787c;
    s.flags.minus(s.reg(6, 2, 0), 0x10u, 2); if (s.flags.sf == s.flags.of) goto L1e787c;
    s.set(2, sext(s.reg(1, 2, 0), 2), 4, 0);
    s.set(1, r(s.memory, 0x5020c4u, 4), 4, 0);
    s.set(0, sext(s.reg(6, 2, 0), 2), 4, 0);
    s.set(2, s.flags.shift(s.reg(2, 4, 0), 4u, 4), 4, 0);
    s.set(1, s.flags.plus(s.reg(1, 4, 0), 0xc4u, 4), 4, 0);
    s.set(2, s.flags.plus(s.reg(2, 4, 0), s.reg(0, 4, 0), 4), 4, 0);
    s.push(0x1e7859u, s.reg(1, 4, 0));
    s.push(0x1e785au, 0x1e785fu);
    s.set(1, s.flags.logic(s.reg(2, 4, 0) & 0x1fu, 4), 4, 0);
    s.set(0, s.flags.shift(1u, s.reg(1, 1, 0), 4), 4, 0);
    s.set(1, r(s.memory, 4u + s.gp[4], 4), 4, 0);
    s.set(2, s.flags.right(s.reg(2, 4, 0), 5u, 4, true), 4, 0);
    s.set(0, s.flags.logic(s.reg(0, 4, 0) & r(s.memory, s.gp[1] + s.gp[2] * 4u, 4), 4), 4, 0);
    s.set(0, s.flags.minus(0u, s.reg(0, 4, 0), 4), 4, 0);
    s.set(0, s.flags.borrow(s.reg(0, 4, 0), s.reg(0, 4, 0), 4), 4, 0);
    s.set(0, s.flags.minus(0u, s.reg(0, 4, 0), 4), 4, 0);
    s.pop(); s.gp[4] += 4u;
    s.set(0, s.flags.minus(0u, s.reg(0, 1, 0), 1), 1, 0);
    s.set(0, s.flags.borrow(s.reg(0, 1, 0), s.reg(0, 1, 0), 1), 1, 0);
    s.set(0, s.flags.increment(s.reg(0, 1, 0), 1, false), 1, 0);
    if (s.services.instruction) s.services.instruction(0x1e7865u);
    s.pop(); return;
L1e7866:
    s.flags.minus(s.reg(2, 4, 0), 2u, 4);
    if (s.flags.zf) std::exit(2);
    s.flags.minus(s.reg(1, 2, 0), s.reg(6, 2, 0), 2);
    s.set(0, !s.flags.zf, 1, 0);
    if (s.services.instruction) s.services.instruction(0x1e7879u);
    s.pop(); return;
L1e787a: s.set(0, 1u, 1, 0);
L1e787c:
    if (s.services.instruction) s.services.instruction(0x1e787cu);
    s.pop();
}

void ref_1e5250(WState &s) {
    s.push(0x1e5250u, s.reg(1, 4, 0));
    s.set(0, sext(r(s.memory, 8u + s.gp[6], 2), 2), 4, 0);
    s.set(0, s.flags.increment(s.reg(0, 4, 0), 4, false), 4, 0);
    s.push(0x1e5256u, s.reg(5, 4, 0));
    w(s.memory, s.observe, 0x1e5257u, 4u + s.gp[4], 4, s.reg(0, 4, 0));
    s.push(0x1e525bu, s.reg(7, 4, 0));
    auto search = [&](Word pc, Word ret) { s.push(pc, ret); halo2::native_record_search_detail::bridge(s); };
L1e5260:
    s.set(7, s.flags.logic(0u, 4), 4, 0);
    s.flags.minus(r(s.memory, 0xau + s.gp[6], 2), 4u, 2);
    if (s.flags.sf == s.flags.of) goto L1e5347;
L1e5270:
    s.flags.logic(s.reg(7, 4, 0), 4);
    if (!s.flags.zf) goto L1e531a;
    s.set(5, r(s.memory, 0xau + s.gp[6], 2), 2, 0);
    s.set(0, sext(s.reg(5, 2, 0), 2), 4, 0);
    s.flags.minus(s.reg(0, 4, 0), 3u, 4);
    if (!s.flags.cf && !s.flags.zf) goto L1e52fe;
    if (s.gp[0] == 0u) {
        s.set(0, r(s.memory, 0xcu + s.gp[6], 4), 4, 0);
        s.push(0x1e528eu, 0x14u); s.push(0x1e5290u, s.gp[0]); s.set(1, 0x34u + s.gp[3], 4, 0); s.push(0x1e5294u, s.gp[1]);
        s.set(7, s.flags.logic(0u, 4), 4, 0); search(0x1e5297u, 0x1e529cu);
        s.flags.logic(s.gp[0], 4); if (s.flags.zf) goto L1e52fa;
        s.set(2, r(s.memory, 0x10u + s.gp[6], 4), 4, 0); s.push(0x1e52a3u, 0x14u); s.push(0x1e52a5u, s.gp[2]);
        goto L1e52ef;
    } else if (s.gp[0] == 1u) {
        s.set(0, r(s.memory, 0xcu + s.gp[6], 4), 4, 0);
        s.push(0x1e52abu, 0x14u); s.push(0x1e52adu, s.gp[0]); s.set(1, 0x34u + s.gp[3], 4, 0); s.push(0x1e52b1u, s.gp[1]);
        goto L1e52dd;
    } else if (s.gp[0] == 2u) {
        s.push(0x1e52b4u, 0x14u); s.push(0x1e52b6u, 0x30000d9u); s.set(2, 0x34u + s.gp[3], 4, 0); s.push(0x1e52beu, s.gp[2]);
        s.set(7, s.flags.logic(0u, 4), 4, 0); search(0x1e52c1u, 0x1e52c6u);
        s.flags.logic(s.gp[0], 4); if (s.flags.zf) goto L1e52fa;
        s.set(1, r(s.memory, 0x10u + s.gp[6], 4), 4, 0); s.push(0x1e52cdu, 0x14u); s.push(0x1e52cfu, s.gp[1]);
        goto L1e52ef;
    } else {
        s.push(0x1e52d2u, 0x14u); s.push(0x1e52d4u, 0x30000d9u); s.set(2, 0x34u + s.gp[3], 4, 0); s.push(0x1e52dcu, s.gp[2]);
    }
L1e52dd:
    s.set(7, s.flags.logic(0u, 4), 4, 0); search(0x1e52dfu, 0x1e52e4u);
    s.flags.logic(s.gp[0], 4); if (s.flags.zf) goto L1e52fa;
    s.push(0x1e52e8u, 0x14u); s.push(0x1e52eau, 0x30000d9u);
L1e52ef:
    s.set(0, s.flags.plus(s.gp[0], 4u, 4), 4, 0); s.push(0x1e52f2u, s.gp[0]);
    search(0x1e52f3u, 0x1e52f8u); s.set(7, s.gp[0], 4, 0);
L1e52fa:
    s.flags.logic(s.gp[7], 4); if (!s.flags.zf) goto L1e530b;
L1e52fe:
    s.set(5, s.flags.increment(s.gp[5], 4, false), 4, 0);
    w(s.memory, s.observe, 0x1e52ffu, 0xau + s.gp[6], 2, s.reg(5, 2, 0));
    w(s.memory, s.observe, 0x1e5303u, 8u + s.gp[4], 4, 0u);
L1e530b:
    s.flags.minus(r(s.memory, 0xau + s.gp[6], 2), 4u, 2);
    if (s.flags.sf != s.flags.of) goto L1e5270;
    s.flags.logic(s.gp[7], 4); if (s.flags.zf) goto L1e5347;
L1e531a:
    s.set(1, r(s.memory, 8u + s.gp[4], 4), 4, 0);
    s.flags.minus(s.gp[1], r(s.memory, 0xcu + s.gp[7], 4), 4);
    if (s.flags.sf != s.flags.of) goto L1e532c;
    w(s.memory, s.observe, 0x1e5323u, 0xau + s.gp[6], 2, s.flags.increment(r(s.memory, 0xau + s.gp[6], 2), 2, false));
    goto L1e5260;
L1e532c:
    s.set(0, r(s.memory, 0x10u + s.gp[7], 4), 4, 0);
    s.set(2, r(s.memory, s.gp[0] + s.gp[1] * 8u, 4), 4, 0);
    s.set(0, s.gp[0] + s.gp[1] * 8u, 4, 0);
    w(s.memory, s.observe, 0x1e5335u, s.gp[6], 4, s.gp[2]);
    s.set(0, r(s.memory, 4u + s.gp[0], 4), 4, 0);
    s.set(7, s.pop(), 4, 0);
    w(s.memory, s.observe, 0x1e533bu, 4u + s.gp[6], 4, s.gp[0]);
    w(s.memory, s.observe, 0x1e533eu, 8u + s.gp[6], 2, s.reg(1, 2, 0));
    s.set(0, 1u, 1, 0);
    s.set(5, s.pop(), 4, 0); s.set(1, s.pop(), 4, 0);
    if (s.services.instruction) s.services.instruction(0x1e5346u);
    s.pop(); return;
L1e5347:
    s.set(7, s.pop(), 4, 0); s.set(0, s.flags.logic(0u, 1), 1, 0);
    s.set(5, s.pop(), 4, 0); s.set(1, s.pop(), 4, 0);
    if (s.services.instruction) s.services.instruction(0x1e534cu);
    s.pop();
}

void ref_bc190(WState &s) {
    s.push(0xbc190u, s.reg(3, 4, 0));
    s.set(3, r(s.memory, 8u + s.gp[4], 4), 4, 0);
    s.push(0xbc195u, s.reg(5, 4, 0));
    s.set(5, r(s.memory, 0x4ecbd0u, 4), 4, 0);
    s.set(1, r(s.memory, 0x44u + s.gp[5], 4), 4, 0);
    s.set(0, s.flags.logic(s.reg(0, 4, 0) & 0xffffu, 4), 4, 0);
    s.push(0xbc1a4u, s.reg(6, 4, 0));
    s.set(0, s.gp[0] + s.gp[0] * 2u, 4, 0);
    s.push(0xbc1a8u, s.reg(7, 4, 0));
    s.set(7, r(s.memory, 8u + s.gp[1] + s.gp[0] * 4u, 4), 4, 0);
    s.set(0, 0x7cu + s.gp[7], 4, 0);
    s.set(1, 0x70u + s.gp[7], 4, 0);
    s.set(6, 0x64u + s.gp[7], 4, 0);
    s.set(2, s.reg(3, 4, 0), 4, 0);
    s.push(0xbc1b8u, 0xbc1bdu);
    auto unreachable = [](WState &) { std::exit(2); };
    if (!halo2::native_basis_matrix_detail::bridge(s, unreachable)) std::exit(2);
    s.set(0, r(s.memory, 0x14u + s.gp[7], 4), 4, 0);
    s.flags.minus(s.reg(0, 4, 0), 0xffffffffu, 4);
    if (!s.flags.zf) {
        s.set(0, s.flags.logic(s.reg(0, 4, 0) & 0xffffu, 4), 4, 0);
        s.set(2, s.gp[0] + s.gp[0] * 2u, 4, 0);
        s.set(0, r(s.memory, 0x44u + s.gp[5], 4), 4, 0);
        s.set(0, r(s.memory, 8u + s.gp[0] + s.gp[2] * 4u, 4), 4, 0);
        s.set(2, sext(r(s.memory, 0x18u + s.gp[7], 1), 1), 4, 0);
        s.set(1, sext(r(s.memory, 0x116u + s.gp[0], 2), 2), 4, 0);
        s.set(2, s.flags.product(s.reg(2, 4, 0), 0x34u), 4, 0);
        s.set(2, s.flags.plus(s.reg(2, 4, 0), s.reg(0, 4, 0), 4), 4, 0);
        s.set(1, s.flags.plus(s.reg(1, 4, 0), s.reg(2, 4, 0), 4), 4, 0);
        s.push(0xbc1e6u, s.reg(3, 4, 0));
        s.set(2, s.reg(3, 4, 0), 4, 0);
        s.push(0xbc1e9u, 0xbc1eeu);
        if (!halo2::native_transform_product_detail::bridge(s, unreachable)) std::exit(2);
    }
    s.set(7, s.pop(), 4, 0);
    s.set(6, s.pop(), 4, 0);
    s.set(5, s.pop(), 4, 0);
    s.set(0, s.reg(3, 4, 0), 4, 0);
    s.set(3, s.pop(), 4, 0);
    if (s.services.instruction) s.services.instruction(0xbc1f4u);
    s.pop(); s.gp[4] += 4u;
}

void ref_bbbc0(WState &s) {
    s.set(0, r(s.memory, 4u + s.gp[4], 4), 4, 0);
    s.push(0xbbbc4u, s.reg(3, 4, 0));
    s.push(0xbbbc5u, s.reg(5, 4, 0));
    s.set(0, s.flags.logic(s.reg(0, 4, 0) & 0xffffu, 4), 4, 0);
    s.push(0xbbbcbu, s.reg(6, 4, 0));
    s.set(6, r(s.memory, 0x4ecbd0u, 4), 4, 0);
    s.push(0xbbbd2u, s.reg(7, 4, 0));
    s.set(7, s.gp[0] + s.gp[0] * 2u, 4, 0);
    s.set(0, r(s.memory, 0x44u + s.gp[6], 4), 4, 0);
    s.set(7, s.flags.shift(s.reg(7, 4, 0), 2u, 4), 4, 0);
    s.set(1, r(s.memory, 3u + s.gp[0] + s.gp[7], 1), 4, 0);
    s.set(5, r(s.memory, 8u + s.gp[0] + s.gp[7], 4), 4, 0);
    s.set(0, s.flags.plus(s.reg(0, 4, 0), s.reg(7, 4, 0), 4), 4, 0);
    s.set(3, 1u, 4, 0);
    s.set(3, s.flags.shift(s.reg(3, 4, 0), s.reg(1, 1, 0), 4), 4, 0);
    s.flags.logic(s.reg(3, 4, 0) & 0x1883u, 4);
    if (s.flags.zf) goto Lbbc52;
    s.set(1, r(s.memory, 0xc0u + s.gp[5], 1), 1, 0);
    s.set(1, s.flags.right(s.reg(1, 1, 0), 6u, 1, false), 1, 0);
    s.flags.logic(s.reg(1, 1, 0) & 1u, 1);
    if (s.flags.zf) goto Lbbc52;
    s.set(0, r(s.memory, 0xb4u + s.gp[5], 4), 4, 0);
    s.flags.minus(s.reg(0, 4, 0), 0xffffffffu, 4);
    if (s.flags.zf) goto Lbbc52;
    s.flags.logic(s.reg(2, 1, 0) & s.reg(2, 1, 0), 1);
    if (!s.flags.zf) goto Lbbc44;
    std::exit(2);
Lbbc52:
    s.flags.logic(s.reg(2, 1, 0) & s.reg(2, 1, 0), 1);
    if (s.flags.zf) std::exit(2);
    w(s.memory, s.observe, 0xbbc56u, 0xc1u + s.gp[5], 1, s.flags.logic(r(s.memory, 0xc1u + s.gp[5], 1) | 1u, 1));
Lbbc44:
    s.flags.logic(s.reg(3, 1, 0) & 0x1cu, 1);
    if (!s.flags.zf) {
        s.set(0, r(s.memory, 0x44u + s.gp[6], 4), 4, 0);
        s.set(7, r(s.memory, 8u + s.gp[0] + s.gp[7], 4), 4, 0);
        goto Lbbc6b;
    }
    s.flags.logic(s.reg(3, 1, 0) & 0x20u, 1);
    if (s.flags.zf) goto Lbbc81;
    s.set(1, r(s.memory, 0x44u + s.gp[6], 4), 4, 0);
    s.set(7, r(s.memory, 8u + s.gp[1] + s.gp[7], 4), 4, 0);
Lbbc6b:
    s.set(0, r(s.memory, 0xd4u + s.gp[7], 4), 4, 0);
    s.flags.minus(s.reg(0, 4, 0), 0xffffffffu, 4);
    if (!s.flags.zf) std::exit(2);
Lbbc81:
    s.set(7, s.pop(), 4, 0); s.set(6, s.pop(), 4, 0);
    s.set(5, s.pop(), 4, 0); s.set(3, s.pop(), 4, 0);
    if (s.services.instruction) s.services.instruction(0xbbc85u);
    s.pop(); s.gp[4] += 4u;
}
} // namespace

int main() {
    std::mt19937 rng(0x20261225u);
    int diff = 0, ref_tests = 0;

    // 1. 0x17dc60 (effect_event_timers, port + transfer_abi)
    for (int t = 0; t < 150; ++t) {
        Harness hr, hd; hr.init_services(); hd.init_services();
        for (auto *h : {&hr, &hd}) {
            h->mount_page(stack, 0x2000u); h->mount_page(0x46a000u); h->mount_page(0x51d000u); h->mount_page(0x300000u, 0x4000u);
            h->putf(0x46a0d0u, 1.0f); h->put32(0x51df74u, 0x300000u); h->put32(0x300044u, 0x300100u);
        }
        const Word eff = 0x302000u;
        const int len = t % 4;
        const float dur = (t % 3 == 0) ? 0.0f : (std::fabs(rand_f(rng)) + 0.01f);
        for (auto *h : {&hr, &hd}) {
            h->put16(eff + 0x5cu, 2u); h->put16(eff + 0x5eu, 5u); h->putf(eff + 0x64u, dur);
            h->put32(eff + 0xfcu, len == 0 ? 0xffffffffu : 0x00010000u);
            for (int k = 0; k < len; ++k) {
                const Word row = 0x300100u + Word(k) * 0x54u;
                h->put32(row + 0x14u, k == 0 ? 2u : (k == 1 ? 5u : 9u));
                h->put8(row + 0xcu, 0x55u);
                h->put32(row + 0x38u, (k + 1 < len) ? (0x00010000u | Word(k + 1)) : 0xffffffffu);
            }
        }
        const Word sp = stack + 0x1000u + (Word(rng()) & 0xfcu), site = 0x17d000u + Word(t), resume = site + 5u;
        Abi abi = make_abi(rng, sp, t % 8); abi.gp[2] = eff;
        WState sr(hr.bank, hr.empty_obs, hr.services, Image::TitleUpdate15); sr.load(abi);
        WState sd(hd.bank, hd.empty_obs, hd.services, Image::TitleUpdate15); sd.load(abi);
        sr.push(site, resume); ref_17dc60(sr);
        halo2::native_frame_effect_event_timers::Scope<Harness> sc(hd.owner(), hd.services, hd);
        if (t % 2 == 0) {
            MockPort p{sd, sd.gp, sd.flags, &hd.pc};
            if (!halo2::native_frame_effect_event_timers::transfer_port(p, site, resume)) return 1;
            assert_eq("0x17dc60 port", sr.save(), sd.save(), hr.pc, hd.pc, hr, hd, {{stack, 0x2000u}, {0x300000u, 0x3000u}});
        } else {
            sd.push(site, resume);
            Abi ad = sd.save();
            if (!halo2::native_frame_effect_event_timers::transfer_abi(hd.bank, ad, hd.empty_obs, hd.services, site, resume)) return 1;
            assert_eq("0x17dc60 abi", sr.save(), ad, hr.pc, hd.pc, hr, hd, {{stack, 0x2000u}, {0x300000u, 0x3000u}});
        }
        ++diff;
    }

    // 2. 0x17b130 (effect_event_start_fast, port + transfer_abi)
    for (int t = 0; t < 180; ++t) {
        Harness hr, hd; hr.init_services(); hd.init_services();
        for (auto *h : {&hr, &hd}) {
            h->mount_page(stack, 0x2000u); h->mount_page(0x46a000u); h->mount_page(0x4f0000u);
            h->mount_page(0x4f7000u); h->mount_page(0x51d000u); h->mount_page(0x300000u, 0x4000u);
            h->putf(0x46a0d0u, 1.0f); h->put32(0x4f720cu, 0x300000u); h->put32(0x4f0414u, 0x301000u);
            h->put32(0x51df74u, 0x300080u); h->put32(0x300080u + 0x44u, 0x302000u);
            h->put32(0x300038u, 10u); h->put32(0x300024u, 0x120u); h->put32(0x300044u, 0x300200u);
        }
        const int mode = t % 6; // 0:-1, 1:cap, 2:salt0, 3:salt_mismatch, 4:ev_oob, 5:const_dur
        const Word idx = 2u, salt = 0x1234u;
        const Word row = 0x300200u + idx * 0x120u, tag = 0x301400u, evs = 0x301600u;
        const float dur = (t % 2) ? 0.0f : 1.5f;
        for (auto *h : {&hr, &hd}) {
            h->put16(row, mode == 2 ? 0u : static_cast<std::uint16_t>(salt));
            h->put32(row + 4u, 0x00010003u);
            h->put8(row + 2u, 0xffu);
            h->put32(row + 0xfcu, (t % 3 == 0) ? 0xffffffffu : 0x00010000u);
            h->put32(0x302000u + 0x14u, 1u); h->put32(0x302000u + 0x38u, 0xffffffffu);
            h->put32(0x301000u + (3u << 4u) + 8u, tag);
            h->put32(tag + 0x14u, 4u); h->put32(tag + 0x18u, evs);
            h->putf(evs + 0x38u + 8u, dur); h->putf(evs + 0x38u + 0xcu, dur);
        }
        const Word sp = stack + 0x1000u + (Word(rng()) & 0xfcu), site = 0x17b000u + Word(t), resume = site + 5u;
        Abi abi = make_abi(rng, sp, t % 8);
        abi.gp[2] = mode == 0 ? 0xffffffffu : (mode == 1 ? 0x12340015u : (mode == 3 ? 0x56780002u : ((salt << 16u) | idx)));
        abi.gp[7] = (Word(rng()) & 0xffff0000u) | (mode == 4 ? 0x0009u : 0x0001u);
        WState sr(hr.bank, hr.empty_obs, hr.services, Image::TitleUpdate15); sr.load(abi);
        WState sd(hd.bank, hd.empty_obs, hd.services, Image::TitleUpdate15); sd.load(abi);
        sr.push(site, resume); ref_17b130(sr);
        halo2::native_frame_effect_event_start_fast::Scope<Harness> sc(hd.owner(), hd.services, hd);
        if (t % 2 == 0) {
            MockPort p{sd, sd.gp, sd.flags, &hd.pc};
            if (!halo2::native_frame_effect_event_start_fast::transfer_port(p, site, resume)) return 1;
            assert_eq("0x17b130 port", sr.save(), sd.save(), hr.pc, hd.pc, hr, hd, {{stack, 0x2000u}, {0x300000u, 0x3000u}});
        } else {
            sd.push(site, resume);
            Abi ad = sd.save();
            if (!halo2::native_frame_effect_event_start_fast::transfer_abi(hd.bank, ad, hd.empty_obs, hd.services, site, resume)) return 1;
            assert_eq("0x17b130 abi", sr.save(), ad, hr.pc, hd.pc, hr, hd, {{stack, 0x2000u}, {0x300000u, 0x3000u}});
        }
        ++diff;
    }

    // 3. 0x15cab0 (mp_gametype_slot)
    for (int t = 0; t < 200; ++t) {
        Harness hr, hd; hr.init_services(); hd.init_services();
        for (auto *h : {&hr, &hd}) {
            h->mount_page(stack, 0x2000u); h->mount_page(0x4f6000u); h->mount_page(0x56d000u, 0x2000u); h->mount_page(0x300000u, 0x2000u);
            h->put32(0x4f63b8u, 0x300000u);
        }
        const Word mode_idx = rng() & 7u, tbl = (t % 3 == 0) ? 0u : 1u, cnt = rng() % 10u;
        const Word target_val = rng() % 16u;
        std::vector<std::uint16_t> elems(cnt);
        for (auto &e : elems) e = std::uint16_t(rng() % 16u);
        for (auto *h : {&hr, &hd}) {
            h->put32(0x300000u + 0xc14u, mode_idx);
            h->put32(0x56dfa0u + mode_idx * 4u, tbl);
            for (Word k = 0; k < cnt; ++k) h->put16(0x301000u + k * 2u, elems[k]);
        }
        const Word sp = stack + 0x1000u + (Word(rng()) & 0xfcu), site = 0x15c000u + Word(t), resume = site + 5u;
        hr.put32(sp, cnt); hd.put32(sp, cnt);
        Abi abi = make_abi(rng, sp, t % 8); abi.gp[7] = 0x301000u; abi.gp[2] = target_val;
        WState sr(hr.bank, hr.empty_obs, hr.services, Image::TitleUpdate15); sr.load(abi);
        WState sd(hd.bank, hd.empty_obs, hd.services, Image::TitleUpdate15); sd.load(abi);
        sr.push(site, resume); ref_15cab0(sr);
        halo2::native_frame_mp_gametype_slot::Scope<Harness> sc(hd.owner(), hd.services, hd);
        MockPort p{sd, sd.gp, sd.flags, &hd.pc};
        if (!halo2::native_frame_mp_gametype_slot::transfer_port(p, site, resume)) return 1;
        assert_eq("0x15cab0", sr.save(), sd.save(), hr.pc, hd.pc, hr, hd, {{stack, 0x2000u}});
        ++diff;
    }

    // 4. 0x106230 (weapon_firing_check)
    for (int t = 0; t < 150; ++t) {
        Harness hr, hd; hr.init_services(); hd.init_services();
        for (auto *h : {&hr, &hd}) {
            h->mount_page(stack, 0x2000u); h->mount_page(0x4ec000u); h->mount_page(0x4f0000u); h->mount_page(0x300000u, 0x4000u);
            h->put32(0x4ecbd0u, 0x300000u); h->put32(0x300044u, 0x300100u); h->put32(0x4f0414u, 0x301000u);
        }
        const Word idx = rng() & 0xfu, obj = 0x302000u, tag = 0x303000u, cnt = rng() % 5u;
        const std::uint16_t t294 = (t % 2) ? 0u : 1u;
        std::vector<std::uint8_t> st(cnt);
        for (auto &b : st) b = std::uint8_t(rng() % 9u);
        for (auto *h : {&hr, &hd}) {
            h->put32(0x300100u + idx * 12u + 8u, obj);
            h->put32(obj, 0x00010004u);
            h->put32(0x301000u + (4u << 4u) + 8u, tag);
            h->put32(tag + 0x2c8u, cnt); h->put16(tag + 0x294u, t294);
            for (Word k = 0; k < cnt; ++k) h->put8(obj + 0x20cu + k * 0xcu, st[k]);
        }
        const Word sp = stack + 0x1000u + (Word(rng()) & 0xfcu), site = 0x106000u + Word(t), resume = site + 5u;
        Abi abi = make_abi(rng, sp, t % 8); abi.gp[0] = (Word(rng()) & 0xffff0000u) | idx;
        WState sr(hr.bank, hr.empty_obs, hr.services, Image::TitleUpdate15); sr.load(abi);
        WState sd(hd.bank, hd.empty_obs, hd.services, Image::TitleUpdate15); sd.load(abi);
        sr.push(site, resume); ref_106230(sr);
        halo2::native_frame_weapon_firing_check::Scope<Harness> sc(hd.owner(), hd.services, hd);
        MockPort p{sd, sd.gp, sd.flags, &hd.pc};
        if (!halo2::native_frame_weapon_firing_check::transfer_port(p, site, resume)) return 1;
        assert_eq("0x106230", sr.save(), sd.save(), hr.pc, hd.pc, hr, hd, {{stack, 0x2000u}});
        ++diff;
    }

    // 5. 0x2e8fc0 (havok_collector_init)
    for (int t = 0; t < 100; ++t) {
        Harness hr, hd; hr.init_services(); hd.init_services();
        hr.mount_page(stack, 0x2000u); hd.mount_page(stack, 0x2000u);
        hr.mount_page(0x300000u); hd.mount_page(0x300000u);
        const Word sp = stack + 0x1000u + (Word(rng()) & 0xfcu), site = 0x2e8000u + Word(t), resume = site + 5u;
        const Word arg = rng();
        hr.put32(sp, arg); hd.put32(sp, arg);
        Abi abi = make_abi(rng, sp, t % 8); abi.gp[1] = 0x300100u;
        WState sr(hr.bank, hr.empty_obs, hr.services, Image::TitleUpdate15); sr.load(abi);
        WState sd(hd.bank, hd.empty_obs, hd.services, Image::TitleUpdate15); sd.load(abi);
        sr.push(site, resume); ref_2e8fc0(sr);
        halo2::native_frame_havok_collector_init::Scope<Harness> sc(hd.owner(), hd.services, hd);
        MockPort p{sd, sd.gp, sd.flags, &hd.pc};
        if (!halo2::native_frame_havok_collector_init::transfer_port(p, site, resume)) return 1;
        assert_eq("0x2e8fc0", sr.save(), sd.save(), hr.pc, hd.pc, hr, hd, {{stack, 0x2000u}, {0x300000u, 0x200u}});
        ++diff;
    }

    // 6. 0x145200 (inverse_transform_point)
    for (int t = 0; t < 200; ++t) {
        Harness hr, hd; hr.init_services(); hd.init_services();
        for (auto *h : {&hr, &hd}) {
            h->mount_page(stack, 0x2000u); h->mount_page(0x46a000u); h->mount_page(0x300000u, 0x2000u);
            h->putf(0x46a0d0u, 1.0f);
        }
        const Word xf = 0x300100u, src = 0x300200u, dst = 0x300300u;
        const float sc_val = (t % 4 == 0) ? 0.0f : ((t % 4 == 1) ? 1.0f : (std::fabs(rand_f(rng)) + 0.1f));
        hr.putf(xf, sc_val); hd.putf(xf, sc_val);
        for (int k = 1; k < 13; ++k) { const float v = rand_f(rng); hr.putf(xf + k * 4u, v); hd.putf(xf + k * 4u, v); }
        for (int k = 0; k < 3; ++k) { const float v = rand_f(rng); hr.putf(src + k * 4u, v); hd.putf(src + k * 4u, v); }
        const Word sp = stack + 0x1000u + (Word(rng()) & 0xfcu), site = 0x145000u + Word(t), resume = site + 5u;
        Abi abi = make_abi(rng, sp, t % 8); abi.gp[1] = xf; abi.gp[6] = src; abi.gp[2] = dst;
        WState sr(hr.bank, hr.empty_obs, hr.services, Image::TitleUpdate15); sr.load(abi);
        WState sd(hd.bank, hd.empty_obs, hd.services, Image::TitleUpdate15); sd.load(abi);
        sr.push(site, resume); ref_145200(sr);
        halo2::native_frame_inverse_transform_point::Scope<Harness> sc(hd.owner(), hd.services, hd);
        MockPort p{sd, sd.gp, sd.flags, &hd.pc};
        if (!halo2::native_frame_inverse_transform_point::transfer_port(p, site, resume)) return 1;
        assert_eq("0x145200", sr.save(), sd.save(), hr.pc, hd.pc, hr, hd, {{stack, 0x2000u}, {0x300000u, 0x400u}});
        ++diff;
    }

    // 7. 0x0fa8c0 (object_orientation_fast)
    for (int t = 0; t < 150; ++t) {
        Harness hr, hd; hr.init_services(); hd.init_services();
        for (auto *h : {&hr, &hd}) {
            h->mount_page(stack, 0x2000u); h->mount_page(0x4ec000u); h->mount_page(0x4f0000u); h->mount_page(0x300000u, 0x4000u);
            h->put32(0x4ecbd0u, 0x300000u); h->put32(0x300044u, 0x300100u); h->put32(0x4f0414u, 0x301000u);
        }
        const int mode = t % 3;
        const Word idx = rng() & 0xfu, obj = 0x302000u, tag = 0x303000u;
        for (auto *h : {&hr, &hd}) {
            h->put32(0x300100u + idx * 12u + 8u, obj);
            h->put32(obj, 0x00010005u);
            h->put32(obj + 0x14u, mode == 0 ? 0x00020001u : 0xffffffffu);
            h->put32(obj + 4u, mode == 1 ? 0x80u : 0u);
            h->put32(0x301000u + (5u << 4u) + 8u, tag);
            h->put8(tag + 0xbcu, 0u);
        }
        const Word sp = stack + 0x1000u + (Word(rng()) & 0xfcu), site = 0xfa000u + Word(t), resume = site + 5u;
        hr.put32(sp, 0x00010000u | idx); hd.put32(sp, 0x00010000u | idx);
        Abi abi = make_abi(rng, sp, t % 8);
        WState sr(hr.bank, hr.empty_obs, hr.services, Image::TitleUpdate15); sr.load(abi);
        WState sd(hd.bank, hd.empty_obs, hd.services, Image::TitleUpdate15); sd.load(abi);
        sr.push(site, resume); ref_fa8c0(sr);
        halo2::native_frame_object_orientation_fast::Scope<Harness> sc(hd.owner(), hd.services, hd);
        MockPort p{sd, sd.gp, sd.flags, &hd.pc};
        if (!halo2::native_frame_object_orientation_fast::transfer_port(p, site, resume)) return 1;
        assert_eq("0x0fa8c0", sr.save(), sd.save(), hr.pc, hd.pc, hr, hd, {{stack, 0x2000u}});
        ++diff;
    }

    // 8. 0x13b990 (mp_round_timer_fast)
    for (int t = 0; t < 160; ++t) {
        Harness hr, hd; hr.init_services(); hd.init_services();
        for (auto *h : {&hr, &hd}) {
            h->mount_page(stack, 0x2000u); h->mount_page(0x4f3000u); h->mount_page(0x51d000u); h->mount_page(0x46a000u); h->mount_page(0x300000u, 0x3000u);
            h->put32(0x4f3218u, 0x300000u); h->put32(0x51df54u, 0x302000u);
            h->putf(0x46a11cu, 5.0f); h->putf(0x302004u, 1.0f / 30.0f);
        }
        const int mode = t % 4;
        for (auto *h : {&hr, &hd}) {
            h->put8(0x301128u, mode == 0 ? 0u : 1u);
            h->put32(0x30112cu, mode == 1 ? 0u : 300u);
            h->put8(0x301129u, mode == 2 ? 1u : 0u);
        }
        const Word sp = stack + 0x1000u + (Word(rng()) & 0xfcu), site = 0x13b000u + Word(t), resume = site + 5u;
        Abi abi = make_abi(rng, sp, t % 8);
        WState sr(hr.bank, hr.empty_obs, hr.services, Image::TitleUpdate15); sr.load(abi);
        WState sd(hd.bank, hd.empty_obs, hd.services, Image::TitleUpdate15); sd.load(abi);
        sr.push(site, resume); ref_13b990(sr);
        halo2::native_frame_mp_round_timer_fast::Scope<Harness> sc(hd.owner(), hd.services, hd);
        MockPort p{sd, sd.gp, sd.flags, &hd.pc};
        if (!halo2::native_frame_mp_round_timer_fast::transfer_port(p, site, resume)) return 1;
        assert_eq("0x13b990", sr.save(), sd.save(), hr.pc, hd.pc, hr, hd, {{stack, 0x2000u}, {0x301000u, 0x200u}});
        ++diff;
    }

    // 9. 0x1e7810 (team_hostility_fast)
    for (int t = 0; t < 180; ++t) {
        Harness hr, hd; hr.init_services(); hd.init_services();
        const Word b0 = rng(), b1 = rng(), b2 = rng(), b3 = rng(), b4 = rng(), b5 = rng(), b6 = rng(), b7 = rng();
        const int mode = (t % 3 == 0) ? 1 : ((t % 3 == 1) ? 0 : 3);
        for (auto *h : {&hr, &hd}) {
            h->mount_page(stack, 0x2000u); h->mount_page(0x4f3000u); h->mount_page(0x502000u); h->mount_page(0x300000u, 0x2000u);
            h->put32(0x4f3218u, 0x300000u); h->put32(0x300008u, Word(mode));
            h->put32(0x5020c4u, 0x300400u);
            Word bs[8] = {b0, b1, b2, b3, b4, b5, b6, b7};
            for (int k = 0; k < 8; ++k) h->put32(0x3004c4u + k * 4u, bs[k]);
        }
        const Word sp = stack + 0x1000u + (Word(rng()) & 0xfcu), site = 0x1e7000u + Word(t), resume = site + 5u;
        Abi abi = make_abi(rng, sp, t % 8);
        const std::uint16_t t1 = (t % 7 == 0) ? 0xffffu : ((t % 7 == 1) ? 20u : std::uint16_t(rng() & 0xfu));
        const std::uint16_t t2 = (t % 7 == 2) ? 0xffffu : ((t % 7 == 3) ? 0xfffdu : std::uint16_t(rng() & 0xfu));
        abi.gp[1] = (abi.gp[1] & 0xffff0000u) | t1;
        abi.gp[6] = (abi.gp[6] & 0xffff0000u) | t2;
        WState sr(hr.bank, hr.empty_obs, hr.services, Image::TitleUpdate15); sr.load(abi);
        WState sd(hd.bank, hd.empty_obs, hd.services, Image::TitleUpdate15); sd.load(abi);
        sr.push(site, resume); ref_1e7810(sr);
        halo2::native_frame_team_hostility_fast::Scope<Harness> sc(hd.owner(), hd.services, hd);
        MockPort p{sd, sd.gp, sd.flags, &hd.pc};
        if (!halo2::native_frame_team_hostility_fast::transfer_port(p, site, resume)) return 1;
        assert_eq("0x1e7810", sr.save(), sd.save(), hr.pc, hd.pc, hr, hd, {{stack, 0x2000u}});
        ++diff;
    }

    // 10. 0x1e5250 (anim_graph_search)
    for (int t = 0; t < 150; ++t) {
        Harness hr, hd; hr.init_services(); hd.init_services();
        for (auto *h : {&hr, &hd}) {
            h->mount_page(stack, 0x2000u); h->mount_page(0x300000u, 0x4000u);
        }
        const Word graph = 0x300100u, outer_recs = 0x300400u, inner_recs = 0x300800u, entries = 0x300c00u, iter = 0x301000u;
        const Word kc = (t % 3 == 0) ? 0x1111u : 0x2222u;
        const Word k10 = (t % 2 == 0) ? 0x3333u : 0x4444u;
        const std::int16_t init_phase = static_cast<std::int16_t>(t % 5);
        const std::int16_t init_idx = static_cast<std::int16_t>((t % 3) - 1);
        for (auto *h : {&hr, &hd}) {
            // Outer table at graph+0x34: 2 records sorted by key (0x1111, 0x030000d9)
            h->put32(graph + 0x34u, 2u); h->put32(graph + 0x38u, outer_recs);
            h->put32(outer_recs + 0u, 0x1111u); h->put32(outer_recs + 4u, 2u); h->put32(outer_recs + 8u, inner_recs);
            h->put32(outer_recs + 0x14u, 0x030000d9u); h->put32(outer_recs + 0x18u, 2u); h->put32(outer_recs + 0x1cu, inner_recs);
            // Inner table: 2 records (0x3333, 0x030000d9), each with 2 entries
            h->put32(inner_recs + 0u, 0x3333u); h->put32(inner_recs + 0xcu, 2u); h->put32(inner_recs + 0x10u, entries);
            h->put32(inner_recs + 0x14u, 0x030000d9u); h->put32(inner_recs + 0x20u, 2u); h->put32(inner_recs + 0x24u, entries);
            h->put32(entries + 0u, 0xaaaa0001u); h->put32(entries + 4u, 0xbbbb0001u);
            h->put32(entries + 8u, 0xaaaa0002u); h->put32(entries + 12u, 0xbbbb0002u);
            // Iter state
            h->put16(iter + 8u, static_cast<std::uint16_t>(init_idx));
            h->put16(iter + 0xau, static_cast<std::uint16_t>(init_phase));
            h->put32(iter + 0xcu, kc); h->put32(iter + 0x10u, k10);
        }
        const Word sp = stack + 0x1000u + (Word(rng()) & 0xfcu), site = 0x1e5000u + Word(t), resume = site + 5u;
        Abi abi = make_abi(rng, sp, t % 8); abi.gp[3] = graph; abi.gp[6] = iter;
        WState sr(hr.bank, hr.empty_obs, hr.services, Image::TitleUpdate15); sr.load(abi);
        WState sd(hd.bank, hd.empty_obs, hd.services, Image::TitleUpdate15); sd.load(abi);
        sr.push(site, resume); ref_1e5250(sr);
        halo2::native_frame_anim_graph_search::Scope<Harness> sc(hd.owner(), hd.services, hd);
        MockPort p{sd, sd.gp, sd.flags, &hd.pc};
        if (!halo2::native_frame_anim_graph_search::transfer_port(p, site, resume)) return 1;
        assert_eq("0x1e5250", sr.save(), sd.save(), hr.pc, hd.pc, hr, hd, {{stack, 0x2000u}, {0x301000u, 0x20u}});
        ++diff;
    }

    // Refusal tests (busy / watching)
    {
        // 0x17b130 random interval (dur_min != dur_max) must refuse
        Harness h; h.init_services();
        h.mount_page(stack, 0x2000u); h.mount_page(0x4f0000u); h.mount_page(0x4f7000u); h.mount_page(0x300000u, 0x4000u);
        h.put32(0x4f720cu, 0x300000u); h.put32(0x4f0414u, 0x301000u);
        h.put32(0x300038u, 10u); h.put32(0x300024u, 0x120u); h.put32(0x300044u, 0x300200u);
        const Word row = 0x300200u + 2u * 0x120u, tag = 0x301400u, evs = 0x301600u;
        h.put16(row, 0x1234u); h.put32(row + 4u, 0x00010003u);
        h.put32(0x301000u + (3u << 4u) + 8u, tag);
        h.put32(tag + 0x14u, 4u); h.put32(tag + 0x18u, evs);
        h.putf(evs + 0x38u + 8u, 1.0f); h.putf(evs + 0x38u + 0xcu, 2.5f); // different!
        Abi abi = make_abi(rng, stack + 0x1000u); abi.gp[2] = 0x12340002u; abi.gp[7] = 1u;
        WState s(h.bank, h.empty_obs, h.services, Image::TitleUpdate15); s.load(abi);
        halo2::native_frame_effect_event_start_fast::Scope<Harness> sc(h.owner(), h.services, h);
        MockPort p{s, s.gp, s.flags, &h.pc};
        if (halo2::native_frame_effect_event_start_fast::transfer_port(p, 0x17b000u, 0x17b005u)) return 1;
        ++ref_tests;
    }
    {
        // 0x1e7810 MP mode==2 must refuse
        Harness h; h.init_services();
        h.mount_page(stack, 0x2000u); h.mount_page(0x4f3000u); h.mount_page(0x300000u);
        h.put32(0x4f3218u, 0x300000u); h.put32(0x300008u, 2u);
        Abi abi = make_abi(rng, stack + 0x1000u); abi.gp[1] = 1u; abi.gp[6] = 2u;
        WState s(h.bank, h.empty_obs, h.services, Image::TitleUpdate15); s.load(abi);
        halo2::native_frame_team_hostility_fast::Scope<Harness> sc(h.owner(), h.services, h);
        MockPort p{s, s.gp, s.flags, &h.pc};
        if (halo2::native_frame_team_hostility_fast::transfer_port(p, 0x1e7000u, 0x1e7005u)) return 1;
        ++ref_tests;
    }
    {
        // 0x13b990 timer expiring (rem <= thresh) must refuse without mutating timer
        Harness h; h.init_services();
        h.mount_page(stack, 0x2000u); h.mount_page(0x4f3000u); h.mount_page(0x51d000u); h.mount_page(0x46a000u); h.mount_page(0x300000u, 0x3000u);
        h.put32(0x4f3218u, 0x300000u); h.put32(0x51df54u, 0x302000u);
        h.putf(0x46a11cu, 5.0f); h.putf(0x302004u, 1.0f / 30.0f);
        h.put8(0x301128u, 1u); h.put32(0x30112cu, 10u); h.put8(0x301129u, 0u);
        Abi abi = make_abi(rng, stack + 0x1000u);
        WState s(h.bank, h.empty_obs, h.services, Image::TitleUpdate15); s.load(abi);
        halo2::native_frame_mp_round_timer_fast::Scope<Harness> sc(h.owner(), h.services, h);
        MockPort p{s, s.gp, s.flags, &h.pc};
        if (halo2::native_frame_mp_round_timer_fast::transfer_port(p, 0x13b000u, 0x13b005u)) return 1;
        if (r(h.bank, 0x30112cu, 4) != 10u) return 1;
        ++ref_tests;
    }
    {
        // 0x0fa8c0 busy (unattached, !bit7, tag+0xbc bit0 set) must refuse
        Harness h; h.init_services();
        h.mount_page(stack, 0x2000u); h.mount_page(0x4ec000u); h.mount_page(0x4f0000u); h.mount_page(0x300000u, 0x4000u);
        h.put32(0x4ecbd0u, 0x300000u); h.put32(0x300044u, 0x300100u); h.put32(0x4f0414u, 0x301000u);
        h.put32(0x300100u + 8u, 0x302000u); h.put32(0x302000u, 0x00010005u);
        h.put32(0x302014u, 0xffffffffu); h.put32(0x302004u, 0u);
        h.put32(0x301000u + (5u << 4u) + 8u, 0x303000u); h.put8(0x3030bcu, 1u);
        h.put32(stack + 0x1000u, 0x00010000u);
        Abi abi = make_abi(rng, stack + 0x1000u);
        WState s(h.bank, h.empty_obs, h.services, Image::TitleUpdate15); s.load(abi);
        halo2::native_frame_object_orientation_fast::Scope<Harness> sc(h.owner(), h.services, h);
        MockPort p{s, s.gp, s.flags, &h.pc};
        if (halo2::native_frame_object_orientation_fast::transfer_port(p, 0xfa000u, 0xfa005u)) return 1;
        ++ref_tests;
    }
    {
        // watching refusal on 0x17dc60 & 0x1e5250
        Harness h; h.init_services(); h.mount_page(stack, 0x2000u); h.mount_page(0x300000u, 0x2000u);
        h.watching = true;
        Abi abi = make_abi(rng, stack + 0x1000u); abi.gp[2] = 0x300100u; abi.gp[3] = 0x300100u; abi.gp[6] = 0x301000u;
        WState s(h.bank, h.empty_obs, h.services, Image::TitleUpdate15); s.load(abi);
        halo2::native_frame_effect_event_timers::Scope<Harness> sc1(h.owner(), h.services, h);
        halo2::native_frame_anim_graph_search::Scope<Harness> sc2(h.owner(), h.services, h);
        MockPort p{s, s.gp, s.flags, &h.pc};
        if (halo2::native_frame_effect_event_timers::transfer_port(p, 0x17d000u, 0x17d005u)) return 1;
        if (halo2::native_frame_anim_graph_search::transfer_port(p, 0x1e5000u, 0x1e5005u)) return 1;
        ref_tests += 2;
    }

    // 11. 0x0bc190 (object_world_matrix, parent==-1 and parent!=-1)
    for (int t = 0; t < 200; ++t) {
        Harness hr, hd; hr.init_services(); hd.init_services();
        const Word slot_idx = Word(t % 6);
        const Word parent_idx = Word((t + 2) % 6);
        const bool has_parent = (t % 2) == 1;
        const Word obj = 0x301000u, pobj = 0x301400u, out_mat = 0x302000u;
        const std::int8_t node_idx = static_cast<std::int8_t>(t % 3);
        const std::int16_t nodes_off = 0x180;
        const Word pmat = pobj + Word(nodes_off) + Word(node_idx) * 0x34u;
        float pos[3], fwd[3], up[3], pm[13];
        for (int i = 0; i < 3; ++i) { pos[i] = rand_f(rng); fwd[i] = rand_f(rng); up[i] = rand_f(rng); }
        for (int i = 0; i < 13; ++i) pm[i] = rand_f(rng);
        for (auto *h : {&hr, &hd}) {
            h->mount_page(stack, 0x2000u); h->mount_page(0x46a000u); h->mount_page(0x4ec000u); h->mount_page(0x300000u, 0x4000u);
            h->putf(0x46a0d0u, 1.0f);
            h->put32(0x4ecbd0u, 0x300000u); h->put32(0x300044u, 0x300100u);
            h->put32(0x300100u + slot_idx * 12u + 8u, obj);
            h->put32(0x300100u + parent_idx * 12u + 8u, pobj);
            h->put32(obj + 0x14u, has_parent ? (0x00010000u | parent_idx) : 0xffffffffu);
            h->put8(obj + 0x18u, static_cast<std::uint8_t>(node_idx));
            for (int i = 0; i < 3; ++i) {
                h->putf(obj + 0x64u + Word(i * 4), pos[i]);
                h->putf(obj + 0x70u + Word(i * 4), fwd[i]);
                h->putf(obj + 0x7cu + Word(i * 4), up[i]);
            }
            h->put16(pobj + 0x116u, static_cast<std::uint16_t>(nodes_off));
            for (int i = 0; i < 13; ++i) h->putf(pmat + Word(i * 4), pm[i]);
        }
        const Word sp = stack + 0x1000u + (Word(rng()) & 0xfcu), site = 0xbc000u + Word(t), resume = site + 5u;
        hr.put32(sp, out_mat); hd.put32(sp, out_mat);
        Abi abi = make_abi(rng, sp, t % 8); abi.gp[0] = 0x12340000u | slot_idx;
        WState sr(hr.bank, hr.empty_obs, hr.services, Image::TitleUpdate15); sr.load(abi);
        WState sd(hd.bank, hd.empty_obs, hd.services, Image::TitleUpdate15); sd.load(abi);
        sr.push(site, resume); ref_bc190(sr);
        halo2::native_frame_object_world_matrix::Scope<Harness> sc(hd.owner(), hd.services, hd);
        MockPort p{sd, sd.gp, sd.flags, &hd.pc};
        if (!halo2::native_frame_object_world_matrix::transfer_port(p, site, resume)) return 1;
        assert_eq("0x0bc190", sr.save(), sd.save(), hr.pc, hd.pc, hr, hd, {{stack, 0x2000u}, {out_mat, 0x40u}});
        ++diff;
    }

    // 12. 0x0bbbc0 (object_activation_fast, all dl!=0 branches + busy refusals)
    for (int t = 0; t < 200; ++t) {
        Harness hr, hd; hr.init_services(); hd.init_services();
        const Word slot_idx = Word(t % 6);
        const Word obj = 0x301000u;
        const std::uint8_t type_b = static_cast<std::uint8_t>(t % 14);
        const std::uint8_t c0 = static_cast<std::uint8_t>((t / 14) & 1 ? 0x40u : 0x00u);
        const std::uint8_t c1 = static_cast<std::uint8_t>(rng() & 0xffu);
        const Word b4 = ((t / 28) & 1) ? 0x00010005u : 0xffffffffu;
        const std::uint8_t dl = static_cast<std::uint8_t>(1u + (rng() % 255u));
        for (auto *h : {&hr, &hd}) {
            h->mount_page(stack, 0x2000u); h->mount_page(0x4ec000u); h->mount_page(0x300000u, 0x3000u);
            h->put32(0x4ecbd0u, 0x300000u); h->put32(0x300044u, 0x300100u);
            h->put8(0x300100u + slot_idx * 12u + 3u, type_b);
            h->put32(0x300100u + slot_idx * 12u + 8u, obj);
            h->put8(obj + 0xc0u, c0); h->put8(obj + 0xc1u, c1);
            h->put32(obj + 0xb4u, b4); h->put32(obj + 0xd4u, 0xffffffffu);
        }
        const Word sp = stack + 0x1000u + (Word(rng()) & 0xfcu), site = 0xbb000u + Word(t), resume = site + 5u;
        const Word handle = 0x56780000u | slot_idx;
        hr.put32(sp, handle); hd.put32(sp, handle);
        Abi abi = make_abi(rng, sp, t % 8); abi.gp[2] = (abi.gp[2] & ~0xffu) | dl;
        WState sr(hr.bank, hr.empty_obs, hr.services, Image::TitleUpdate15); sr.load(abi);
        WState sd(hd.bank, hd.empty_obs, hd.services, Image::TitleUpdate15); sd.load(abi);
        sr.push(site, resume); ref_bbbc0(sr);
        halo2::native_frame_object_activation_fast::Scope<Harness> sc(hd.owner(), hd.services, hd);
        MockPort p{sd, sd.gp, sd.flags, &hd.pc};
        if (!halo2::native_frame_object_activation_fast::transfer_port(p, site, resume)) return 1;
        assert_eq("0x0bbbc0", sr.save(), sd.save(), hr.pc, hd.pc, hr, hd, {{stack, 0x2000u}, {obj + 0xc0u, 4u}});
        ++diff;
    }
    {
        // 0x0bbbc0 refusal when dl==0 and when d4!=-1 (type=2 -> mask=4)
        Harness h; h.init_services();
        h.mount_page(stack, 0x2000u); h.mount_page(0x4ec000u); h.mount_page(0x300000u, 0x3000u);
        h.put32(0x4ecbd0u, 0x300000u); h.put32(0x300044u, 0x300100u);
        h.put8(0x300100u + 3u, 2u); h.put32(0x300100u + 8u, 0x301000u);
        h.put8(0x3010c1u, 0x42u); h.put32(0x3010d4u, 0x00010002u);
        h.put32(stack + 0x1000u, 0x00010000u);
        halo2::native_frame_object_activation_fast::Scope<Harness> sc(h.owner(), h.services, h);
        Abi abi = make_abi(rng, stack + 0x1000u); abi.gp[2] &= ~0xffu; // dl == 0
        WState s1(h.bank, h.empty_obs, h.services, Image::TitleUpdate15); s1.load(abi);
        MockPort p1{s1, s1.gp, s1.flags, &h.pc};
        if (halo2::native_frame_object_activation_fast::transfer_port(p1, 0xbb000u, 0xbb005u)) return 1;
        abi.gp[2] |= 1u; // dl == 1, but type==2 and d4!=-1 -> would call 0xb7e50
        WState s2(h.bank, h.empty_obs, h.services, Image::TitleUpdate15); s2.load(abi);
        MockPort p2{s2, s2.gp, s2.flags, &h.pc};
        if (halo2::native_frame_object_activation_fast::transfer_port(p2, 0xbb000u, 0xbb005u)) return 1;
        if (r(h.bank, 0x3010c1u, 1) != 0x42u) return 1;
        ref_tests += 2;
    }

    std::printf("PASS wave18: %d differential, %d refusal\n", diff, ref_tests);
    return 0;
}
