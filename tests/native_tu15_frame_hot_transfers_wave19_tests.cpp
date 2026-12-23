// Differential + refusal + sanitizer test suite for Wave 19 native frame direct transfers:
//   1.  native_frame_quaternion_transform        (0x144cb0 + 0x144910, RET 0)
//   2.  native_frame_anim_graph_lookup           (0x1d3f90 + 0x1e5250 + 0x1e5810, RET 0)
//   3.  native_frame_mp_team_enabled             (0x164890, RET 0)
//   4.  native_frame_datum_iterator_next         (0x1a8e50 + 0x16ea60, RET 0)
//   5.  native_frame_object_sync_flag            (0x0b7e50, RET 8)
//   6.  native_frame_anim_state_valid            (0x0b8760, RET 0)
//   7.  native_frame_object_try_get_typed        (0x0bce50, RET 4)
//   8.  native_frame_weapon_damage_source        (0x10b330 + 0x0bce50, RET 8)
//   9.  native_frame_anim_channel_flags          (0x1d3930, RET 0)
//   10. native_frame_object_phantom_tick_fast    (0x11e410, RET 4 + busy refusal)
//   11. native_frame_scratch_allocator_reset     (0x149680, RET 0)
//   12. native_frame_convex_translate_support    (0x2e5db0 + 0x306790, RET 8 + busy refusal)
//   13. native_frame_body_constraint_find_fast   (0x1dd710, RET 4 + busy refusal)
#include "physics/runtime/native_tu15_frame_quaternion_transform_scope.hpp"
#include "physics/runtime/native_tu15_frame_anim_graph_lookup_scope.hpp"
#include "physics/runtime/native_tu15_frame_mp_team_enabled_scope.hpp"
#include "physics/runtime/native_tu15_frame_datum_iterator_next_scope.hpp"
#include "physics/runtime/native_tu15_frame_object_sync_flag_scope.hpp"
#include "physics/runtime/native_tu15_frame_anim_state_valid_scope.hpp"
#include "physics/runtime/native_tu15_frame_object_try_get_typed_scope.hpp"
#include "physics/runtime/native_tu15_frame_weapon_damage_source_scope.hpp"
#include "physics/runtime/native_tu15_frame_anim_channel_flags_scope.hpp"
#include "physics/runtime/native_tu15_frame_object_phantom_tick_fast_scope.hpp"
#include "physics/runtime/native_tu15_frame_scratch_allocator_reset_scope.hpp"
#include "physics/runtime/native_tu15_frame_convex_translate_support_scope.hpp"
#include "physics/runtime/native_tu15_frame_body_constraint_find_fast_scope.hpp"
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

void assert_eq(const char *tag, const Abi &r_abi, const Abi &d_abi, Word rpc, Word dpc,
               const Harness &hr, const Harness &hd, std::initializer_list<std::pair<Word, std::size_t>> ranges) {
    if (r_abi.gp != d_abi.gp) {
        std::fprintf(stderr, "FAIL %s: GP mismatch\n", tag);
        for (int i = 0; i < 8; ++i)
            if (r_abi.gp[i] != d_abi.gp[i])
                std::fprintf(stderr, "  gp[%d] ref=%08x dir=%08x\n", i, r_abi.gp[i], d_abi.gp[i]);
        std::exit(1);
    }
    if ((r_abi.eflags & 0x8d5u) != (d_abi.eflags & 0x8d5u)) {
        std::fprintf(stderr, "FAIL %s: EFLAGS ref=%08x dir=%08x\n", tag, r_abi.eflags & 0x8d5u, d_abi.eflags & 0x8d5u);
        std::exit(1);
    }
    if (r_abi.xmm != d_abi.xmm) {
        std::fprintf(stderr, "FAIL %s: XMM mismatch\n", tag);
        std::exit(1);
    }
    if (r_abi.x87_depth != d_abi.x87_depth || r_abi.x87_status != d_abi.x87_status) {
        std::fprintf(stderr, "FAIL %s: FP state ref=(%u,%04x) dir=(%u,%04x)\n", tag,
                     r_abi.x87_depth, r_abi.x87_status, d_abi.x87_depth, d_abi.x87_status);
        std::exit(1);
    }
    if (rpc != dpc) {
        std::fprintf(stderr, "FAIL %s: cursor ref=%08x dir=%08x\n", tag, rpc, dpc);
        std::exit(1);
    }
    for (auto [addr, sz] : ranges) {
        std::vector<std::byte> br(sz), bd(sz);
        hr.bank.read(addr, br);
        hd.bank.read(addr, bd);
        if (br != bd) {
            std::fprintf(stderr, "FAIL %s: memory mismatch in [%08x, +%zx)\n", tag, addr, sz);
            std::exit(1);
        }
    }
}

void ref_144cb0(WState &s) {
    s.set(0, 4u + s.gp[2], 4, 0);
    s.push(0x144cb3u, 0x144cb8u);
    auto unreachable = [](WState &) { std::exit(2); };
    if (!halo2::native_quaternion_matrix_detail::bridge(s, unreachable)) std::exit(2);
    s.xmm[0] = _mm_xor_ps(s.xmm[0], s.xmm[0]);
    s.set(0, 0x28u + s.gp[2], 4, 0);
    w(s.memory, s.observe, 0x144cbeu, s.gp[0], 4, u(_mm_cvtss_f32(s.xmm[0])));
    w(s.memory, s.observe, 0x144cc2u, 0x2cu + s.gp[2], 4, u(_mm_cvtss_f32(s.xmm[0])));
    w(s.memory, s.observe, 0x144cc7u, 0x30u + s.gp[2], 4, u(_mm_cvtss_f32(s.xmm[0])));
    s.xmm[0] = _mm_set_ss(f(r(s.memory, 0x46a0d0u, 4)));
    w(s.memory, s.observe, 0x144cd4u, s.gp[2], 4, u(_mm_cvtss_f32(s.xmm[0])));
    s.set(1, r(s.memory, s.gp[6], 4), 4, 0);
    w(s.memory, s.observe, 0x144cdau, s.gp[0], 4, s.gp[1]);
    s.set(2, r(s.memory, 4u + s.gp[6], 4), 4, 0);
    w(s.memory, s.observe, 0x144cdfu, 4u + s.gp[0], 4, s.gp[2]);
    s.set(1, r(s.memory, 8u + s.gp[6], 4), 4, 0);
    w(s.memory, s.observe, 0x144ce5u, 8u + s.gp[0], 4, s.gp[1]);
    if (s.services.instruction) s.services.instruction(0x144ce8u);
    s.pop();
}

void ref_1d3f90(WState &s) {
    s.set(2, r(s.memory, 0x4f0414u, 4), 4, 0);
    s.push(0x1d3f96u, s.gp[3]); s.push(0x1d3f97u, s.gp[6]);
    s.set(6, s.gp[1], 4, 0);
    s.set(1, r(s.memory, 0x68u + s.gp[0], 4), 4, 0);
    s.set(1, s.flags.logic(s.gp[1] & 0xffffu, 4), 4, 0);
    s.set(1, s.flags.shift(s.gp[1], 4u, 4), 4, 0);
    s.set(3, r(s.memory, 8u + s.gp[1] + s.gp[2], 4), 4, 0);
    s.set(1, r(s.memory, 0x70u + s.gp[0], 4), 4, 0);
    w(s.memory, s.observe, 0x1d3fadu, 0xcu + s.gp[6], 4, s.gp[1]);
    s.set(2, r(s.memory, 0x74u + s.gp[0], 4), 4, 0);
    w(s.memory, s.observe, 0x1d3fb3u, 0x10u + s.gp[6], 4, s.gp[2]);
    s.push(0x1d3fb6u, 0x1d3fbbu);
    s.push(0x1e5250u, s.gp[1]);
    s.set(0, sext(r(s.memory, 8u + s.gp[6], 2), 2), 4, 0);
    s.set(0, s.flags.increment(s.gp[0], 4, false), 4, 0);
    s.push(0x1e5256u, s.gp[5]);
    w(s.memory, s.observe, 0x1e5257u, 4u + s.gp[4], 4, s.gp[0]);
    s.push(0x1e525bu, s.gp[7]);
    auto search = [&](Word pc, Word ret) { s.push(pc, ret); halo2::native_record_search_detail::bridge(s); };
L1e5260:
    s.set(7, s.flags.logic(0u, 4), 4, 0);
    s.flags.minus(r(s.memory, 0xau + s.gp[6], 2), 4u, 2);
    if (s.flags.sf == s.flags.of) goto L1e5347;
L1e5270:
    s.flags.logic(s.gp[7], 4); if (!s.flags.zf) goto L1e531a;
    s.set(5, r(s.memory, 0xau + s.gp[6], 2), 2, 0);
    s.set(0, sext(s.reg(5, 2, 0), 2), 4, 0);
    s.flags.minus(s.gp[0], 3u, 4);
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
    s.set(5, s.pop(), 4, 0); s.set(1, s.pop(), 4, 0); s.pop(); goto L1d3fbb;
L1e5347:
    s.set(7, s.pop(), 4, 0); s.set(0, s.flags.logic(0u, 1), 1, 0);
    s.set(5, s.pop(), 4, 0); s.set(1, s.pop(), 4, 0); s.pop();
L1d3fbb:
    s.set(6, s.pop(), 4, 0); s.set(3, s.pop(), 4, 0);
    if (s.services.instruction) s.services.instruction(0x1d3fbdu);
    s.pop();
}

void ref_164890(WState &s) {
    s.push(0x164890u, s.gp[1]); s.push(0x164891u, s.gp[6]);
    s.set(6, r(s.memory, 0x4f63b8u, 4), 4, 0);
    s.set(2, r(s.memory, 0xc14u + s.gp[6], 4), 4, 0);
    s.push(0x16489eu, s.gp[7]);
    s.set(7, r(s.memory, 0x56dfa0u + s.gp[2] * 4u, 4), 4, 0);
    s.set(0, s.flags.logic(0u, 1), 1, 0);
    s.flags.logic(s.gp[7], 4); if (s.flags.zf) goto L1648da;
    s.set(2, r(s.memory, 0x4f3218u, 4), 4, 0);
    s.set(2, r(s.memory, 0x184u + s.gp[2], 1), 1, 0);
    s.set(2, s.flags.logic(s.reg(2, 1, 0) & 1u, 1), 1, 0);
    w(s.memory, s.observe, 0x1648bbu, 0xbu + s.gp[4], 1, s.reg(2, 1, 0));
    if (s.flags.zf) goto L1648da;
    s.flags.logic(s.gp[1], 4); if (s.flags.sf != s.flags.of) goto L1648da;
    s.flags.minus(s.gp[1], 8u, 4); if (s.flags.sf == s.flags.of) goto L1648da;
    s.set(0, r(s.memory, 0xcu + s.gp[6], 2), 4, 0);
    s.set(2, s.flags.shift(1u, s.reg(1, 1, 0), 4), 4, 0);
    s.flags.logic(s.gp[2] & s.gp[0], 4);
    s.set(0, !s.flags.zf, 1, 0);
L1648da:
    s.set(7, s.pop(), 4, 0); s.set(6, s.pop(), 4, 0); s.set(1, s.pop(), 4, 0);
    if (s.services.instruction) s.services.instruction(0x1648ddu);
    s.pop();
}

void ref_1a8e50(WState &s) {
    s.set(2, r(s.memory, 0xcu + s.gp[6], 4), 4, 0);
    s.push(0x1a8e53u, s.gp[5]); s.push(0x1a8e54u, s.gp[7]);
    s.set(7, r(s.memory, 4u + s.gp[6], 4), 4, 0);
    s.set(2, s.flags.increment(s.gp[2], 4, false), 4, 0);
    s.set(1, s.gp[7], 4, 0);
    s.push(0x1a8e5bu, 0x1a8e60u);
    {
        s.set(0, s.flags.logic(s.gp[0] | 0xffffffffu, 4), 4, 0);
        s.flags.logic(s.gp[2], 4);
        if (s.flags.sf == s.flags.of) {
            s.push(0x16ea67u, s.gp[7]);
            s.set(7, r(s.memory, 0x38u + s.gp[1], 4), 4, 0);
            s.flags.minus(s.gp[2], s.gp[7], 4);
            if (s.flags.sf != s.flags.of) {
                s.push(0x16ea6fu, s.gp[6]);
                s.set(6, r(s.memory, 0x48u + s.gp[1], 4), 4, 0);
                s.push(0x16ea73u, s.gp[3]);
                for (;;) {
                    s.set(1, s.flags.logic(s.gp[2] & 0x1fu, 4), 4, 0);
                    s.set(3, s.flags.shift(1u, s.reg(1, 1, 0), 4), 4, 0);
                    s.set(1, s.flags.right(s.gp[2], 5u, 4, true), 4, 0);
                    s.flags.logic(r(s.memory, s.gp[6] + s.gp[1] * 4u, 4) & s.gp[3], 4);
                    if (!s.flags.zf) { s.set(3, s.pop(), 4, 0); s.set(0, s.gp[2], 4, 0); s.set(6, s.pop(), 4, 0); break; }
                    s.set(2, s.flags.increment(s.gp[2], 4, false), 4, 0);
                    s.flags.minus(s.gp[2], s.gp[7], 4);
                    if (s.flags.sf == s.flags.of) { s.set(3, s.pop(), 4, 0); s.set(6, s.pop(), 4, 0); break; }
                }
            }
            s.set(7, s.pop(), 4, 0);
        }
        s.pop();
    }
    s.flags.minus(s.gp[0], 0xffffffffu, 4);
    if (!s.flags.zf) {
        s.set(1, r(s.memory, 0x24u + s.gp[7], 4), 4, 0);
        s.set(5, r(s.memory, 0x44u + s.gp[7], 4), 4, 0);
        s.set(1, s.flags.product(s.gp[1], s.gp[0]), 4, 0);
        s.set(1, s.flags.plus(s.gp[1], s.gp[5], 4), 4, 0);
        w(s.memory, s.observe, 0x1a8e70u, 0xcu + s.gp[6], 4, s.gp[0]);
        s.set(2, sext(r(s.memory, s.gp[1], 2), 2), 4, 0);
        s.set(2, s.flags.shift(s.gp[2], 0x10u, 4), 4, 0);
        s.set(2, s.flags.logic(s.gp[2] | s.gp[0], 4), 4, 0);
        w(s.memory, s.observe, 0x1a8e7bu, 8u + s.gp[6], 4, s.gp[2]);
    } else {
        s.set(0, r(s.memory, 0x20u + s.gp[7], 4), 4, 0);
        w(s.memory, s.observe, 0x1a8e83u, 0xcu + s.gp[6], 4, s.gp[0]);
        w(s.memory, s.observe, 0x1a8e86u, 8u + s.gp[6], 4, 0xffffffffu);
        s.set(1, s.flags.logic(0u, 4), 4, 0);
    }
    s.flags.logic(s.gp[1], 4);
    w(s.memory, s.observe, 0x1a8e91u, s.gp[6], 4, s.gp[1]);
    if (!s.flags.zf) {
        s.push(0x1a8e95u, s.gp[3]);
    L1a8e96:
        s.set(1, r(s.memory, s.gp[6], 4), 4, 0);
        s.flags.logic(r(s.memory, 2u + s.gp[1], 1) & 2u, 1);
        if (s.flags.zf) goto L1a8ee3;
        s.set(0, r(s.memory, 0xcu + s.gp[6], 4), 4, 0);
        s.set(0, s.flags.increment(s.gp[0], 4, false), 4, 0);
        s.set(2, r(s.memory, 4u + s.gp[6], 4), 4, 0);
        if (s.flags.sf) goto L1a8ecc;
        s.set(5, r(s.memory, 0x38u + s.gp[2], 4), 4, 0);
        s.flags.minus(s.gp[0], s.gp[5], 4);
        if (s.flags.sf == s.flags.of) goto L1a8ecc;
        s.set(7, r(s.memory, 0x48u + s.gp[2], 4), 4, 0);
    L1a8eb1:
        s.set(1, s.flags.logic(s.gp[0] & 0x1fu, 4), 4, 0);
        s.set(3, s.flags.shift(1u, s.reg(1, 1, 0), 4), 4, 0);
        s.set(1, s.flags.right(s.gp[0], 5u, 4, true), 4, 0);
        s.flags.logic(r(s.memory, s.gp[7] + s.gp[1] * 4u, 4) & s.gp[3], 4);
        if (!s.flags.zf) goto L1a8ef0;
        s.set(0, s.flags.increment(s.gp[0], 4, false), 4, 0);
        s.flags.minus(s.gp[0], s.gp[5], 4);
        if (s.flags.sf != s.flags.of) goto L1a8eb1;
    L1a8ecc:
        s.set(0, r(s.memory, 0x20u + s.gp[2], 4), 4, 0);
        w(s.memory, s.observe, 0x1a8ecfu, 0xcu + s.gp[6], 4, s.gp[0]);
        w(s.memory, s.observe, 0x1a8ed2u, 8u + s.gp[6], 4, 0xffffffffu);
        s.set(1, s.flags.logic(0u, 4), 4, 0);
    L1a8edb:
        s.set(0, s.gp[1], 4, 0); s.flags.logic(s.gp[0], 4);
        w(s.memory, s.observe, 0x1a8edfu, s.gp[6], 4, s.gp[1]);
        if (!s.flags.zf) goto L1a8e96;
    L1a8ee3:
        s.set(3, s.pop(), 4, 0); goto L1a8ee4;
    L1a8ef0:
        s.flags.minus(s.gp[0], 0xffffffffu, 4); if (s.flags.zf) goto L1a8ecc;
        s.set(1, r(s.memory, 0x24u + s.gp[2], 4), 4, 0);
        s.set(5, r(s.memory, 0x44u + s.gp[2], 4), 4, 0);
        s.set(1, s.flags.product(s.gp[1], s.gp[0]), 4, 0);
        s.set(1, s.flags.plus(s.gp[1], s.gp[5], 4), 4, 0);
        w(s.memory, s.observe, 0x1a8f00u, 0xcu + s.gp[6], 4, s.gp[0]);
        s.set(2, sext(r(s.memory, s.gp[1], 2), 2), 4, 0);
        s.set(2, s.flags.shift(s.gp[2], 0x10u, 4), 4, 0);
        s.set(2, s.flags.logic(s.gp[2] | s.gp[0], 4), 4, 0);
        w(s.memory, s.observe, 0x1a8f0bu, 8u + s.gp[6], 4, s.gp[2]);
        goto L1a8edb;
    }
L1a8ee4:
    s.set(1, r(s.memory, s.gp[6], 4), 4, 0);
    s.set(0, s.flags.logic(0u, 4), 4, 0);
    s.flags.logic(s.gp[1], 4);
    s.set(7, s.pop(), 4, 0);
    s.set(0, !s.flags.zf, 1, 0);
    s.set(5, s.pop(), 4, 0);
    if (s.services.instruction) s.services.instruction(0x1a8eefu);
    s.pop();
}

void ref_b7e50(WState &s) {
    s.set(1, r(s.memory, 0x4dc04cu, 4), 4, 0);
    s.set(0, r(s.memory, 8u + s.gp[1], 4), 4, 0);
    s.flags.minus(s.gp[0], 4u, 4); if (s.flags.zf) goto Lb7e63;
    s.flags.minus(s.gp[0], 5u, 4); if (!s.flags.zf) goto Lb7e9a;
Lb7e63:
    s.flags.minus(s.gp[0], 3u, 4); if (s.flags.zf) goto Lb7e9a;
    s.flags.minus(s.gp[0], 5u, 4); if (s.flags.zf) goto Lb7e9a;
    s.set(0, r(s.memory, 4u + s.gp[1], 4), 4, 0);
    s.set(1, r(s.memory, 4u + s.gp[4], 4), 4, 0);
    s.set(2, r(s.memory, 0x20a4u + s.gp[0], 4), 4, 0);
    s.set(0, s.flags.plus(s.gp[0], 0x2098u, 4), 4, 0);
    s.set(1, s.flags.logic(s.gp[1] & 0x3ffu, 4), 4, 0);
    s.flags.logic(r(s.memory, 0x44u + s.gp[2] + s.gp[1] * 8u, 1) & 4u, 1);
    if (s.flags.zf) goto Lb7e9a;
    s.set(2, r(s.memory, 8u + s.gp[4], 4), 4, 0);
    s.set(1, s.gp[1] + s.gp[1] * 8u, 4, 0);
    s.set(0, 0x14u + s.gp[0] + s.gp[1] * 4u, 4, 0);
    w(s.memory, s.observe, 0xb7e97u, 0xcu + s.gp[0], 4, s.flags.logic(r(s.memory, 0xcu + s.gp[0], 4) | s.gp[2], 4));
Lb7e9a:
    if (s.services.instruction) s.services.instruction(0xb7e9au);
    s.pop(); s.gp[4] += 8u;
}

void ref_b8760(WState &s) {
    s.flags.minus(r(s.memory, s.gp[0], 4), 0xffffffffu, 4); if (s.flags.zf) goto Lb8772;
    s.flags.minus(r(s.memory, 6u + s.gp[0], 2), 0xffffu, 2); if (s.flags.zf) goto Lb8772;
    s.set(0, 1u, 4, 0);
    if (s.services.instruction) s.services.instruction(0xb8771u);
    s.pop(); return;
Lb8772:
    s.set(0, s.flags.logic(0u, 4), 4, 0);
    if (s.services.instruction) s.services.instruction(0xb8774u);
    s.pop();
}

void ref_bce50(WState &s) {
    s.push(0xbce50u, s.gp[6]); s.push(0xbce51u, s.gp[7]);
    s.set(6, s.gp[0], 4, 0); s.set(7, s.flags.logic(0u, 4), 4, 0);
    s.flags.minus(s.gp[6], 0xffffffffu, 4); if (s.flags.zf) goto Lbce8d;
    s.set(1, s.flags.logic(s.gp[6] & 0xffffu, 4), 4, 0);
    if (s.flags.sf != s.flags.of) goto Lbce8d;
    s.set(2, r(s.memory, 0x4ecbd0u, 4), 4, 0);
    s.flags.minus(s.gp[1], r(s.memory, 0x38u + s.gp[2], 4), 4);
    if (s.flags.sf == s.flags.of) goto Lbce8d;
    s.set(0, s.flags.product(r(s.memory, 0x24u + s.gp[2], 4), s.gp[1]), 4, 0);
    s.set(0, s.flags.plus(s.gp[0], r(s.memory, 0x44u + s.gp[2], 4), 4), 4, 0);
    s.set(1, r(s.memory, s.gp[0], 2), 2, 0);
    s.flags.logic(s.reg(1, 2, 0), 2); if (s.flags.zf) goto Lbce8d;
    s.set(1, sext(s.reg(1, 2, 0), 2), 4, 0);
    s.set(6, s.flags.right(s.gp[6], 0x10u, 4, true), 4, 0);
    s.flags.minus(s.gp[1], s.gp[6], 4); if (!s.flags.zf) goto Lbce8d;
    s.set(7, s.gp[0], 4, 0);
Lbce8d:
    s.set(0, s.flags.logic(0u, 4), 4, 0);
    s.flags.logic(s.gp[7], 4); if (s.flags.zf) goto Lbcea6;
    s.set(1, r(s.memory, 3u + s.gp[7], 1), 1, 0);
    s.set(2, s.flags.shift(1u, s.reg(1, 1, 0), 4), 4, 0);
    s.flags.logic(r(s.memory, 0xcu + s.gp[4], 4) & s.gp[2], 4);
    if (s.flags.zf) goto Lbcea6;
    s.set(0, r(s.memory, 8u + s.gp[7], 4), 4, 0);
Lbcea6:
    s.set(7, s.pop(), 4, 0); s.set(6, s.pop(), 4, 0);
    if (s.services.instruction) s.services.instruction(0xbcea8u);
    s.pop(); s.gp[4] += 4u;
}

void ref_10b330(WState &s) {
    s.set(4, s.flags.minus(s.gp[4], 8u, 4), 4, 0);
    s.set(1, r(s.memory, 0x4ecbd0u, 4), 4, 0);
    s.set(2, r(s.memory, 0x44u + s.gp[1], 4), 4, 0);
    s.set(1, r(s.memory, 0x51df54u, 4), 4, 0);
    s.set(0, s.flags.logic(s.gp[0] & 0xffffu, 4), 4, 0);
    s.push(0x10b347u, s.gp[3]);
    s.set(0, s.gp[0] * 3u, 4, 0);
    s.push(0x10b34bu, s.gp[6]);
    s.set(6, r(s.memory, 8u + s.gp[2] + s.gp[0] * 4u, 4), 4, 0);
    s.set(0, r(s.memory, 8u + s.gp[1], 4), 4, 0);
    s.set(1, sext(r(s.memory, 2u + s.gp[1], 2), 2), 4, 0);
    s.xmm[0] = _mm_cvtsi32_ss(s.xmm[0], si(s.gp[1]));
    s.set(3, s.flags.logic(0u, 1), 1, 0);
    w(s.memory, s.observe, 0x10b35du, 8u + s.gp[4], 4, u(_mm_cvtss_f32(s.xmm[0])));
    s.fp.push(ext(f(r(s.memory, 8u + s.gp[4], 4))));
    w(s.memory, s.observe, 0x10b367u, 0xcu + s.gp[4], 4,
      halo2::physics_contact_runtime_detail::integer_spill(s.fp.st(0), s.fp.status));
    s.fp.pop();
    s.set(2, r(s.memory, 0x24cu + s.gp[6], 4), 4, 0);
    s.set(1, r(s.memory, 0xcu + s.gp[4], 4), 4, 0);
    s.set(0, s.flags.minus(s.gp[0], s.gp[2], 4), 4, 0);
    s.flags.minus(s.gp[0], s.gp[1], 4);
    if (s.flags.sf == s.flags.of) goto L10b3bc;
    s.push(0x10b37bu, s.gp[7]);
    s.set(7, r(s.memory, 0x194u + s.gp[6], 4), 4, 0);
    s.flags.minus(s.gp[7], 0xffffffffu, 4); if (s.flags.zf) goto L10b3b1;
    s.push(0x10b387u, 0xffffffffu); s.set(0, s.gp[7], 4, 0);
    s.push(0x10b38bu, 0x10b390u); ref_bce50(s);
    s.flags.logic(s.gp[0], 4); if (s.flags.zf) goto L10b3b1;
    s.set(2, r(s.memory, 0x18u + s.gp[4], 4), 4, 0);
    s.set(1, r(s.memory, 0x1cu + s.gp[4], 4), 4, 0);
    w(s.memory, s.observe, 0x10b39cu, s.gp[2], 4, s.gp[7]);
    s.set(0, r(s.memory, 0x177u + s.gp[6], 1), 1, 0);
    s.set(7, s.pop(), 4, 0); s.set(6, s.pop(), 4, 0);
    w(s.memory, s.observe, 0x10b3a6u, s.gp[1], 1, s.reg(0, 1, 0));
    s.set(0, 1u, 1, 0); s.set(3, s.pop(), 4, 0);
    s.set(4, s.flags.plus(s.gp[4], 8u, 4), 4, 0);
    if (s.services.instruction) s.services.instruction(0x10b3aeu);
    s.pop(); s.gp[4] += 8u; return;
L10b3b1:
    s.set(7, s.pop(), 4, 0); s.set(6, s.pop(), 4, 0); s.set(0, s.reg(3, 1, 0), 1, 0);
    s.set(3, s.pop(), 4, 0); s.set(4, s.flags.plus(s.gp[4], 8u, 4), 4, 0);
    if (s.services.instruction) s.services.instruction(0x10b3b9u);
    s.pop(); s.gp[4] += 8u; return;
L10b3bc:
    s.set(6, s.pop(), 4, 0); s.set(0, s.reg(3, 1, 0), 1, 0);
    s.set(3, s.pop(), 4, 0); s.set(4, s.flags.plus(s.gp[4], 8u, 4), 4, 0);
    if (s.services.instruction) s.services.instruction(0x10b3c3u);
    s.pop(); s.gp[4] += 8u;
}

void ref_1d3930(WState &s) {
    s.set(1, r(s.memory, 0x12u + s.gp[0], 2), 4, 0);
    s.set(2, r(s.memory, 0x32u + s.gp[0], 2), 4, 0);
    s.push(0x1d3938u, s.gp[3]); s.set(3, r(s.memory, 0x47c1b4u, 1), 1, 0);
    s.push(0x1d393fu, s.gp[6]); s.set(6, s.flags.logic(s.gp[6] | 0xffffffffu, 4), 4, 0);
    s.flags.logic(s.reg(3, 1, 0), 1); if (s.flags.zf) goto L1d398a;
    s.flags.minus(r(s.memory, 0x20u + s.gp[0], 4), s.gp[6], 4); if (s.flags.zf) goto L1d398a;
    s.flags.minus(r(s.memory, 0x26u + s.gp[0], 2), s.reg(6, 2, 0), 2); if (s.flags.zf) goto L1d398a;
    s.xmm[0] = _mm_set_ss(f(r(s.memory, 0x46a330u, 4)));
    s.flags.scalar_compare(s.xmm[0], _mm_set_ss(f(r(s.memory, 0x80u + s.gp[0], 4))), false);
    if (!s.flags.cf && !s.flags.zf) goto L1d398a;
    s.xmm[0] = _mm_set_ss(f(r(s.memory, 0x80u + s.gp[0], 4)));
    s.flags.scalar_compare(s.xmm[0], _mm_set_ss(f(r(s.memory, 0x46a234u, 4))), false);
    if (s.flags.cf || s.flags.zf) goto L1d39bb;
    s.set(3, r(s.memory, s.gp[0], 4), 4, 0);
    w(s.memory, s.observe, 0x1d3976u, 0x6cu + s.gp[0], 1, s.flags.logic(r(s.memory, 0x6cu + s.gp[0], 1) | 0x20u, 1));
    s.set(1, s.flags.logic(s.gp[1] | 0x380u, 4), 4, 0);
    s.set(2, s.flags.logic(s.gp[2] & 0xfffffc7fu, 4), 4, 0);
    s.flags.minus(s.gp[3], s.gp[6], 4); goto L1d39a0;
L1d398a:
    w(s.memory, s.observe, 0x1d398au, 0x6cu + s.gp[0], 1, s.flags.logic(r(s.memory, 0x6cu + s.gp[0], 1) & 0xdfu, 1));
    s.push(0x1d398eu, s.gp[7]); s.set(7, r(s.memory, s.gp[0], 4), 4, 0);
    s.set(1, s.flags.logic(s.gp[1] & 0xfffffc7fu, 4), 4, 0);
    s.set(2, s.flags.logic(s.gp[2] | 0x380u, 4), 4, 0);
    s.flags.minus(s.gp[7], s.gp[6], 4); s.set(7, s.pop(), 4, 0);
L1d39a0:
    if (!s.flags.zf) {
        s.flags.minus(r(s.memory, 6u + s.gp[0], 2), s.reg(6, 2, 0), 2);
        if (!s.flags.zf) w(s.memory, s.observe, 0x1d39a8u, 0x12u + s.gp[0], 2, s.reg(1, 2, 0));
    }
    s.flags.minus(r(s.memory, 0x20u + s.gp[0], 4), s.gp[6], 4);
    if (!s.flags.zf) {
        s.flags.minus(r(s.memory, 0x26u + s.gp[0], 2), s.reg(6, 2, 0), 2);
        if (!s.flags.zf) w(s.memory, s.observe, 0x1d39b7u, 0x32u + s.gp[0], 2, s.reg(2, 2, 0));
    }
L1d39bb:
    s.set(6, s.pop(), 4, 0); s.set(3, s.pop(), 4, 0);
    if (s.services.instruction) s.services.instruction(0x1d39bdu);
    s.pop();
}

void ref_11e410(WState &s) {
    s.set(0, r(s.memory, 4u + s.gp[4], 4), 4, 0);
    s.set(1, r(s.memory, 0x4ecbd0u, 4), 4, 0);
    s.set(2, r(s.memory, 0x44u + s.gp[1], 4), 4, 0);
    s.set(0, s.flags.logic(s.gp[0] & 0xffffu, 4), 4, 0);
    s.set(0, s.gp[0] * 3u, 4, 0);
    s.push(0x11e425u, s.gp[6]);
    s.set(6, r(s.memory, 8u + s.gp[2] + s.gp[0] * 4u, 4), 4, 0);
    s.set(1, s.flags.logic(0u, 4), 4, 0);
    s.set(1, r(s.memory, 0xc0u + s.gp[6], 2), 2, 0);
    s.set(0, s.flags.logic(0u, 1), 1, 0);
    s.set(1, s.flags.right(s.gp[1], 0xcu, 4, false), 4, 0);
    s.flags.logic(s.reg(1, 1, 0) & 1u, 1);
    if (!s.flags.zf) {
        s.set(1, r(s.memory, 0xb4u + s.gp[6], 4), 4, 0);
        s.flags.minus(s.gp[1], 0xffffffffu, 4);
        if (!s.flags.zf) std::exit(2);
    }
    s.flags.logic(r(s.memory, 0xc1u + s.gp[6], 1) & 1u, 1);
    if (s.flags.zf) {
        s.set(1, r(s.memory, 0x51df54u, 4), 4, 0);
        s.set(2, r(s.memory, 8u + s.gp[1], 4), 4, 0);
        w(s.memory, s.observe, 0x11e47du, 0xbcu + s.gp[6], 4, s.gp[2]);
        s.set(0, 1u, 1, 0);
    }
    s.set(6, s.pop(), 4, 0);
    if (s.services.instruction) s.services.instruction(0x11e486u);
    s.pop(); s.gp[4] += 4u;
}

void ref_149680(WState &s) {
    s.set(2, r(s.memory, 0x51df44u, 4), 4, 0);
    s.flags.logic(s.reg(2, 1, 0) & 0xfu, 1);
    s.set(1, 0x452e8u, 4, 0);
    w(s.memory, s.observe, 0x14968eu, 0x51df48u, 1, 1u);
    if (!s.flags.zf) {
        s.set(0, s.flags.minus(0u, s.gp[2], 4), 4, 0);
        s.set(0, s.flags.logic(s.gp[0] & 0xfu, 4), 4, 0);
        s.set(2, s.flags.plus(s.gp[2], s.gp[0], 4), 4, 0);
        s.set(1, s.flags.minus(s.gp[1], s.gp[0], 4), 4, 0);
    }
    s.set(0, r(s.memory, 0x48605cu, 4), 4, 0);
    s.push(0x1496a7u, s.gp[6]);
    s.set(0, s.flags.plus(s.gp[0], 0x105410u, 4), 4, 0);
    s.set(6, s.flags.logic(0u, 4), 4, 0);
    s.flags.minus(s.gp[0], s.gp[6], 4);
    if (s.flags.zf) {
        w(s.memory, s.observe, 0x1496e6u, 0x486070u, 4, s.gp[6]);
        s.set(6, s.pop(), 4, 0);
        if (s.services.instruction) s.services.instruction(0x1496edu);
        s.pop(); return;
    }
    w(s.memory, s.observe, 0x1496b3u, 4u + s.gp[0], 4, 1u);
    w(s.memory, s.observe, 0x1496bau, 8u + s.gp[0], 4, s.gp[6]);
    w(s.memory, s.observe, 0x1496bdu, 0xcu + s.gp[0], 4, s.gp[6]);
    w(s.memory, s.observe, 0x1496c0u, 0x10u + s.gp[0], 4, s.gp[6]);
    w(s.memory, s.observe, 0x1496c3u, 0x14u + s.gp[0], 4, 0xffffffffu);
    s.set(1, s.flags.logic(s.gp[1] & 0xffffffcu, 4), 4, 0);
    w(s.memory, s.observe, 0x1496d0u, 0x20u + s.gp[0], 4, s.gp[6]);
    w(s.memory, s.observe, 0x1496d3u, 0x18u + s.gp[0], 4, s.gp[2]);
    w(s.memory, s.observe, 0x1496d6u, 0x1cu + s.gp[0], 4, s.gp[1]);
    w(s.memory, s.observe, 0x1496d9u, s.gp[0], 4, 0x46393cu);
    w(s.memory, s.observe, 0x1496dfu, 0x486070u, 4, s.gp[0]);
    s.set(6, s.pop(), 4, 0);
    if (s.services.instruction) s.services.instruction(0x1496e5u);
    s.pop();
}

void ref_2e5db0(WState &s) {
    s.push(0x2e5db0u, s.gp[5]); s.set(5, s.gp[4], 4, 0);
    s.set(4, s.flags.logic(s.gp[4] & 0xfffffff0u, 4), 4, 0);
    s.push(0x2e5db6u, s.gp[1]); s.push(0x2e5db7u, s.gp[3]);
    s.set(3, r(s.memory, 8u + s.gp[5], 4), 4, 0);
    s.push(0x2e5dbbu, s.gp[6]); s.push(0x2e5dbcu, s.gp[7]);
    s.set(7, r(s.memory, 0xcu + s.gp[5], 4), 4, 0);
    s.set(6, s.gp[1], 4, 0);
    s.set(1, r(s.memory, 0x30u + s.gp[6], 4), 4, 0);
    s.set(0, r(s.memory, s.gp[1], 4), 4, 0);
    s.push(0x2e5dc7u, s.gp[7]); s.push(0x2e5dc8u, s.gp[3]);
    s.push(0x2e5dc9u, 0x2e5dccu);
    // 0x306790
    s.push(0x306790u, s.gp[5]);
    const Word se = s.gp[4];
    s.xmm[0] = v(s.memory, s.gp[1] + 0x10u);
    s.set(0, r(s.memory, se + 0xcu, 4), 4, 0);
    s.set(1, r(s.memory, se + 8u, 4), 4, 0);
    vw(s.memory, s.observe, 0x30679du, s.gp[0], s.xmm[0]);
    s.xmm[1] = v(s.memory, 0x461960u);
    s.xmm[2] = _mm_and_ps(v(s.memory, s.gp[1]), s.xmm[1]);
    s.xmm[0] = _mm_xor_ps(s.xmm[0], s.xmm[2]);
    Word edx = static_cast<Word>(_mm_movemask_ps(s.xmm[0]));
    edx = s.flags.logic(edx & 7u, 4);
    s.set(4, s.flags.logic(se & 0xfffffff0u, 4), 4, 0);
    edx = s.flags.logic(edx | 0x3f000000u, 4);
    s.set(2, edx, 4, 0);
    vw(s.memory, s.observe, 0x3067bfu, s.gp[0], s.xmm[0]);
    w(s.memory, s.observe, 0x3067c2u, s.gp[0] + 0xcu, 4, edx);
    s.set(4, se, 4, 0); s.set(5, s.pop(), 4, 0); s.pop(); s.gp[4] += 8u;
    s.xmm[1] = v(s.memory, 0x10u + s.gp[6]);
    s.xmm[2] = v(s.memory, s.gp[3]);
    s.xmm[0] = _mm_mul_ps(s.xmm[1], s.xmm[2]);
    s.xmm[2] = _mm_shuffle_ps(s.xmm[0], s.xmm[0], 85);
    s.xmm[3] = s.xmm[0];
    s.xmm[2] = _mm_add_ss(s.xmm[2], s.xmm[0]);
    s.xmm[3] = _mm_shuffle_ps(s.xmm[3], s.xmm[0], 170);
    s.set(1, 0xcu + s.gp[4], 4, 0);
    s.xmm[3] = _mm_add_ss(s.xmm[3], s.xmm[2]);
    w(s.memory, s.observe, 0x2e5df3u, s.gp[1], 4, u(_mm_cvtss_f32(s.xmm[3])));
    s.fp.push(ext(f(r(s.memory, 0xcu + s.gp[4], 4))));
    s.fp.comparison(ext(f(r(s.memory, 0x46a0e8u, 4))), 1);
    s.set(0, s.fp.word(), 2, 0);
    s.flags.logic(s.reg(0, 1, 8) & 0x41u, 1);
    if (s.flags.zf) {
        s.xmm[0] = v(s.memory, s.gp[7]);
        s.fp.push(ext(f(r(s.memory, 0xcu + s.gp[7], 4))));
        s.xmm[0] = _mm_add_ps(s.xmm[0], s.xmm[1]);
        vw(s.memory, s.observe, 0x2e5e11u, s.gp[7], s.xmm[0]);
        float sp_f = static_cast<float>(s.fp.st(0));
        w(s.memory, s.observe, 0x2e5e14u, 0xcu + s.gp[7], 4, u(sp_f));
        s.fp.pop();
    }
    s.set(7, s.pop(), 4, 0); s.set(6, s.pop(), 4, 0); s.set(3, s.pop(), 4, 0);
    s.set(4, s.gp[5], 4, 0); s.set(5, s.pop(), 4, 0);
    if (s.services.instruction) s.services.instruction(0x2e5e1du);
    s.pop(); s.gp[4] += 8u;
}

void ref_1dd710(WState &s) {
    s.push(0x1dd710u, s.gp[1]); s.push(0x1dd711u, s.gp[3]); s.push(0x1dd712u, s.gp[5]);
    s.set(5, r(s.memory, 0x20u + s.gp[0], 4), 4, 0);
    s.push(0x1dd716u, s.gp[6]); s.set(6, s.gp[1], 4, 0);
    s.set(1, s.flags.logic(0u, 4), 4, 0);
    s.push(0x1dd71bu, s.gp[7]);
    w(s.memory, s.observe, 0x1dd71cu, 0x10u + s.gp[4], 4, s.gp[1]);
    s.flags.minus(s.gp[5], 0xffffffffu, 4);
    if (!s.flags.zf) std::exit(2);
    s.set(0, s.flags.logic(0u, 4), 4, 0);
    s.flags.minus(s.gp[1], s.gp[0], 4);
    s.set(7, s.pop(), 4, 0); s.set(6, s.pop(), 4, 0); s.set(5, s.pop(), 4, 0);
    s.set(0, s.flags.logic(s.gp[0] | 0xffffffffu, 4), 4, 0);
    s.set(3, s.pop(), 4, 0); s.set(1, s.pop(), 4, 0);
    if (s.services.instruction) s.services.instruction(0x1dd7a2u);
    s.pop(); s.gp[4] += 4u;
}
} // namespace

int main() {
    std::mt19937 rng(0x20261226u);
    int diff = 0, ref_tests = 0;

    // 1. 0x144cb0 (quaternion_transform)
    for (int t = 0; t < 150; ++t) {
        Harness hr, hd; hr.init_services(); hd.init_services();
        float q[4], pos[3];
        for (int i = 0; i < 4; ++i) q[i] = rand_f(rng);
        for (int i = 0; i < 3; ++i) pos[i] = rand_f(rng);
        const Word quat = 0x300100u, dst = 0x300200u, paddr = 0x300300u;
        for (auto *h : {&hr, &hd}) {
            h->mount_page(stack, 0x2000u); h->mount_page(0x46a000u); h->mount_page(0x300000u, 0x2000u);
            h->putf(0x46a0d0u, 1.0f); h->putf(0x46a0d4u, 2.0f);
            for (int i = 0; i < 4; ++i) h->putf(quat + Word(i * 4), q[i]);
            for (int i = 0; i < 3; ++i) h->putf(paddr + Word(i * 4), pos[i]);
        }
        const Word sp = stack + 0x1000u + (Word(rng()) & 0xfcu), site = 0x144000u + Word(t), resume = site + 5u;
        Abi abi = make_abi(rng, sp, t % 8); abi.gp[1] = quat; abi.gp[2] = dst; abi.gp[6] = paddr;
        WState sr(hr.bank, hr.empty_obs, hr.services, Image::TitleUpdate15); sr.load(abi);
        WState sd(hd.bank, hd.empty_obs, hd.services, Image::TitleUpdate15); sd.load(abi);
        sr.push(site, resume); ref_144cb0(sr);
        halo2::native_frame_quaternion_transform::Scope<Harness> sc(hd.owner(), hd.services, hd);
        MockPort p{sd, sd.gp, sd.flags, &hd.pc};
        if (!halo2::native_frame_quaternion_transform::transfer_port(p, site, resume)) return 1;
        assert_eq("0x144cb0", sr.save(), sd.save(), hr.pc, hd.pc, hr, hd, {{stack, 0x2000u}, {dst, 0x40u}});
        ++diff;
    }

    // 2. 0x1d3f90 (anim_graph_lookup)
    for (int t = 0; t < 150; ++t) {
        Harness hr, hd; hr.init_services(); hd.init_services();
        const Word obj = 0x300100u, iter = 0x300200u, graph = 0x301000u;
        const Word arr1 = 0x301200u, arr2 = 0x301400u, entries = 0x301600u;
        const Word tag_idx = Word(t % 5);
        const Word kc = (t % 3 == 0) ? 0x100u : (t % 3 == 1 ? 0x30000d9u : 0x999u);
        const Word k10 = (t % 2 == 0) ? 0x200u : 0x888u;
        const std::int16_t init_idx = static_cast<std::int16_t>((t % 4) - 1);
        const std::int16_t init_phase = static_cast<std::int16_t>(t % 5);
        for (auto *h : {&hr, &hd}) {
            h->mount_page(stack, 0x2000u); h->mount_page(0x4f0000u); h->mount_page(0x300000u, 0x4000u);
            h->put32(0x4f0414u, 0x302000u);
            h->put32(0x302000u + (tag_idx << 4u) + 8u, graph);
            h->put32(obj + 0x68u, 0x55550000u | tag_idx);
            h->put32(obj + 0x70u, kc); h->put32(obj + 0x74u, k10);
            h->put32(graph + 0x34u, 2u); h->put32(graph + 0x38u, arr1);
            h->put32(arr1 + 0u, 0x100u); h->put32(arr1 + 4u, 2u); h->put32(arr1 + 8u, arr2);
            h->put32(arr1 + 0x14u, 0x30000d9u); h->put32(arr1 + 0x18u, 2u); h->put32(arr1 + 0x1cu, arr2);
            h->put32(arr2 + 0u, 0x200u); h->put32(arr2 + 0xcu, 2u); h->put32(arr2 + 0x10u, entries);
            h->put32(arr2 + 0x14u, 0x30000d9u); h->put32(arr2 + 0x20u, 1u); h->put32(arr2 + 0x24u, entries);
            h->put32(entries + 0u, 0xaaaa0001u); h->put32(entries + 4u, 0xbbbb0001u);
            h->put32(entries + 8u, 0xaaaa0002u); h->put32(entries + 12u, 0xbbbb0002u);
            h->put16(iter + 8u, static_cast<std::uint16_t>(init_idx));
            h->put16(iter + 0xau, static_cast<std::uint16_t>(init_phase));
        }
        const Word sp = stack + 0x1000u + (Word(rng()) & 0xfcu), site = 0x1d3000u + Word(t), resume = site + 5u;
        Abi abi = make_abi(rng, sp, t % 8); abi.gp[0] = obj; abi.gp[1] = iter;
        WState sr(hr.bank, hr.empty_obs, hr.services, Image::TitleUpdate15); sr.load(abi);
        WState sd(hd.bank, hd.empty_obs, hd.services, Image::TitleUpdate15); sd.load(abi);
        sr.push(site, resume); ref_1d3f90(sr);
        halo2::native_frame_anim_graph_lookup::Scope<Harness> sc(hd.owner(), hd.services, hd);
        MockPort p{sd, sd.gp, sd.flags, &hd.pc};
        if (!halo2::native_frame_anim_graph_lookup::transfer_port(p, site, resume)) return 1;
        assert_eq("0x1d3f90", sr.save(), sd.save(), hr.pc, hd.pc, hr, hd, {{stack, 0x2000u}, {iter, 0x14u}});
        ++diff;
    }

    // 3. 0x164890 (mp_team_enabled)
    for (int t = 0; t < 150; ++t) {
        Harness hr, hd; hr.init_services(); hd.init_services();
        const Word engine = (t % 5 == 0) ? 0u : 0x301000u;
        const std::uint8_t tg = static_cast<std::uint8_t>((t % 3 == 0) ? 0u : 1u);
        const std::uint16_t mask = static_cast<std::uint16_t>(rng() & 0xffffu);
        const Word team = (t % 7 == 0) ? 0xffffffffu : (t % 7 == 1 ? 8u : Word(t % 8));
        for (auto *h : {&hr, &hd}) {
            h->mount_page(stack, 0x2000u); h->mount_page(0x4f3000u); h->mount_page(0x4f6000u);
            h->mount_page(0x56d000u, 0x2000u); h->mount_page(0x300000u, 0x2000u);
            h->put32(0x4f63b8u, 0x300000u); h->put32(0x300c14u, 2u); h->put16(0x30000cu, mask);
            h->put32(0x56dfa0u + 8u, engine);
            h->put32(0x4f3218u, 0x301400u); h->put8(0x301400u + 0x184u, tg);
        }
        const Word sp = stack + 0x1000u + (Word(rng()) & 0xfcu), site = 0x164000u + Word(t), resume = site + 5u;
        Abi abi = make_abi(rng, sp, t % 8); abi.gp[1] = team;
        WState sr(hr.bank, hr.empty_obs, hr.services, Image::TitleUpdate15); sr.load(abi);
        WState sd(hd.bank, hd.empty_obs, hd.services, Image::TitleUpdate15); sd.load(abi);
        sr.push(site, resume); ref_164890(sr);
        halo2::native_frame_mp_team_enabled::Scope<Harness> sc(hd.owner(), hd.services, hd);
        MockPort p{sd, sd.gp, sd.flags, &hd.pc};
        if (!halo2::native_frame_mp_team_enabled::transfer_port(p, site, resume)) return 1;
        assert_eq("0x164890", sr.save(), sd.save(), hr.pc, hd.pc, hr, hd, {{stack, 0x2000u}});
        ++diff;
    }

    // 4. 0x1a8e50 (datum_iterator_next)
    for (int t = 0; t < 150; ++t) {
        Harness hr, hd; hr.init_services(); hd.init_services();
        const Word iter = 0x300100u, tbl = 0x300200u, arr = 0x300400u, bits = 0x300300u;
        const Word cap = 40u, stride = 0x10u;
        const Word bw0 = static_cast<Word>(rng()), bw1 = static_cast<Word>(rng() & 0xffu);
        const Word start_idx = (t % 5 == 0) ? 0xffffffffu : Word(t % 42);
        std::uint16_t salts[40]; std::uint8_t flags_a[40];
        for (int i = 0; i < 40; ++i) {
            salts[i] = static_cast<std::uint16_t>(1u + (rng() & 0x7fffu));
            flags_a[i] = static_cast<std::uint8_t>((rng() % 3 == 0) ? 2u : 0u);
        }
        for (auto *h : {&hr, &hd}) {
            h->mount_page(stack, 0x2000u); h->mount_page(0x300000u, 0x2000u);
            h->put32(iter + 4u, tbl); h->put32(iter + 0xcu, start_idx);
            h->put32(tbl + 0x20u, 64u); h->put32(tbl + 0x24u, stride);
            h->put32(tbl + 0x38u, cap); h->put32(tbl + 0x44u, arr); h->put32(tbl + 0x48u, bits);
            h->put32(bits + 0u, bw0); h->put32(bits + 4u, bw1);
            for (int i = 0; i < 40; ++i) {
                h->put16(arr + Word(i) * stride, salts[i]);
                h->put8(arr + Word(i) * stride + 2u, flags_a[i]);
            }
        }
        const Word sp = stack + 0x1000u + (Word(rng()) & 0xfcu), site = 0x1a8000u + Word(t), resume = site + 5u;
        Abi abi = make_abi(rng, sp, t % 8); abi.gp[6] = iter;
        WState sr(hr.bank, hr.empty_obs, hr.services, Image::TitleUpdate15); sr.load(abi);
        WState sd(hd.bank, hd.empty_obs, hd.services, Image::TitleUpdate15); sd.load(abi);
        sr.push(site, resume); ref_1a8e50(sr);
        halo2::native_frame_datum_iterator_next::Scope<Harness> sc(hd.owner(), hd.services, hd);
        MockPort p{sd, sd.gp, sd.flags, &hd.pc};
        if (!halo2::native_frame_datum_iterator_next::transfer_port(p, site, resume)) return 1;
        assert_eq("0x1a8e50", sr.save(), sd.save(), hr.pc, hd.pc, hr, hd, {{stack, 0x2000u}, {iter, 0x10u}});
        ++diff;
    }

    // 5. 0x0b7e50 (object_sync_flag)
    for (int t = 0; t < 150; ++t) {
        Harness hr, hd; hr.init_services(); hd.init_services();
        const Word mode = Word(t % 6);
        const Word handle = static_cast<Word>(rng());
        const Word idx = handle & 0x3ffu;
        const std::uint8_t fb = static_cast<std::uint8_t>((t % 2) ? 4u : 0u);
        const Word mask = static_cast<Word>(rng());
        const Word init_val = static_cast<Word>(rng());
        const Word net = 0x300000u, world_ptr = 0x301000u, arr = 0x310000u;
        const Word entry_w = world_ptr + 0x2098u + 0x14u + (idx * 9u) * 4u + 0xcu;
        for (auto *h : {&hr, &hd}) {
            h->mount_page(stack, 0x2000u); h->mount_page(0x4dc000u);
            h->mount_page(0x300000u, 0x14000u);
            h->put32(0x4dc04cu, net); h->put32(net + 4u, world_ptr); h->put32(net + 8u, mode);
            h->put32(world_ptr + 0x20a4u, arr);
            h->put8(arr + 0x44u + idx * 8u, fb);
            h->put32(entry_w, init_val);
        }
        const Word sp = stack + 0x1000u + (Word(rng()) & 0xfcu), site = 0xb7000u + Word(t), resume = site + 5u;
        hr.put32(sp, handle); hr.put32(sp + 4u, mask);
        hd.put32(sp, handle); hd.put32(sp + 4u, mask);
        Abi abi = make_abi(rng, sp, t % 8);
        WState sr(hr.bank, hr.empty_obs, hr.services, Image::TitleUpdate15); sr.load(abi);
        WState sd(hd.bank, hd.empty_obs, hd.services, Image::TitleUpdate15); sd.load(abi);
        sr.push(site, resume); ref_b7e50(sr);
        halo2::native_frame_object_sync_flag::Scope<Harness> sc(hd.owner(), hd.services, hd);
        MockPort p{sd, sd.gp, sd.flags, &hd.pc};
        if (!halo2::native_frame_object_sync_flag::transfer_port(p, site, resume)) return 1;
        assert_eq("0x0b7e50", sr.save(), sd.save(), hr.pc, hd.pc, hr, hd, {{stack, 0x2000u}, {entry_w, 4u}});
        ++diff;
    }

    // 6. 0x0b8760 (anim_state_valid)
    for (int t = 0; t < 150; ++t) {
        Harness hr, hd; hr.init_services(); hd.init_services();
        const Word w0 = (t % 3 == 0) ? 0xffffffffu : static_cast<Word>(rng());
        const std::uint16_t w6 = (t % 3 == 1) ? 0xffffu : static_cast<std::uint16_t>(rng() & 0x7fffu);
        for (auto *h : {&hr, &hd}) {
            h->mount_page(stack, 0x2000u); h->mount_page(0x300000u);
            h->put32(0x300100u, w0); h->put16(0x300106u, w6);
        }
        const Word sp = stack + 0x1000u + (Word(rng()) & 0xfcu), site = 0xb8000u + Word(t), resume = site + 5u;
        Abi abi = make_abi(rng, sp, t % 8); abi.gp[0] = 0x300100u;
        WState sr(hr.bank, hr.empty_obs, hr.services, Image::TitleUpdate15); sr.load(abi);
        WState sd(hd.bank, hd.empty_obs, hd.services, Image::TitleUpdate15); sd.load(abi);
        sr.push(site, resume); ref_b8760(sr);
        halo2::native_frame_anim_state_valid::Scope<Harness> sc(hd.owner(), hd.services, hd);
        MockPort p{sd, sd.gp, sd.flags, &hd.pc};
        if (!halo2::native_frame_anim_state_valid::transfer_port(p, site, resume)) return 1;
        assert_eq("0x0b8760", sr.save(), sd.save(), hr.pc, hd.pc, hr, hd, {{stack, 0x2000u}});
        ++diff;
    }

    // 7. 0x0bce50 (object_try_get_typed)
    for (int t = 0; t < 150; ++t) {
        Harness hr, hd; hr.init_services(); hd.init_services();
        const Word idx = Word(t % 10);
        const std::uint16_t salt = (t % 6 == 0) ? 0u : static_cast<std::uint16_t>(0x100u + t);
        const Word handle = (t % 7 == 0) ? 0xffffffffu
                          : (t % 7 == 1 ? ((Word(salt + 1u) << 16u) | idx)
                          : (t % 7 == 2 ? ((Word(salt) << 16u) | 20u)
                                        : ((Word(salt) << 16u) | idx)));
        const std::uint8_t type_b = static_cast<std::uint8_t>(t % 14);
        const Word mask = (t % 2) ? 0xffffffffu : (1u << ((type_b + 1) % 14));
        const Word obj_ptr = 0x302000u + Word(t) * 4u;
        for (auto *h : {&hr, &hd}) {
            h->mount_page(stack, 0x2000u); h->mount_page(0x4ec000u); h->mount_page(0x300000u, 0x2000u);
            h->put32(0x4ecbd0u, 0x300000u); h->put32(0x300038u, 10u);
            h->put32(0x300024u, 12u); h->put32(0x300044u, 0x300100u);
            h->put16(0x300100u + idx * 12u, salt);
            h->put8(0x300100u + idx * 12u + 3u, type_b);
            h->put32(0x300100u + idx * 12u + 8u, obj_ptr);
        }
        const Word sp = stack + 0x1000u + (Word(rng()) & 0xfcu), site = 0xbce00u + Word(t), resume = site + 5u;
        hr.put32(sp, mask); hd.put32(sp, mask);
        Abi abi = make_abi(rng, sp, t % 8); abi.gp[0] = handle;
        WState sr(hr.bank, hr.empty_obs, hr.services, Image::TitleUpdate15); sr.load(abi);
        WState sd(hd.bank, hd.empty_obs, hd.services, Image::TitleUpdate15); sd.load(abi);
        sr.push(site, resume); ref_bce50(sr);
        halo2::native_frame_object_try_get_typed::Scope<Harness> sc(hd.owner(), hd.services, hd);
        MockPort p{sd, sd.gp, sd.flags, &hd.pc};
        if (!halo2::native_frame_object_try_get_typed::transfer_port(p, site, resume)) return 1;
        assert_eq("0x0bce50", sr.save(), sd.save(), hr.pc, hd.pc, hr, hd, {{stack, 0x2000u}});
        ++diff;
    }

    // 8. 0x10b330 (weapon_damage_source)
    for (int t = 0; t < 150; ++t) {
        Harness hr, hd; hr.init_services(); hd.init_services();
        const Word obj = 0x301000u, out_h = 0x302000u, out_b = 0x302010u;
        const Word now = 500u;
        const Word dmg_time = (t % 3 == 0) ? 400u : 490u; // expired vs fresh (tps=30)
        const std::uint16_t salt = 0x2222u;
        const Word src_h = (t % 4 == 0) ? 0xffffffffu
                         : (t % 4 == 1 ? 0x33330001u
                                       : ((Word(salt) << 16u) | 1u));
        const Word src_obj = (t % 5 == 0) ? 0u : 0x301800u;
        const std::uint8_t flag_177 = static_cast<std::uint8_t>(rng() & 0xffu);
        for (auto *h : {&hr, &hd}) {
            h->mount_page(stack, 0x2000u); h->mount_page(0x4ec000u); h->mount_page(0x51d000u); h->mount_page(0x300000u, 0x3000u);
            h->put32(0x4ecbd0u, 0x300000u); h->put32(0x300038u, 10u);
            h->put32(0x300024u, 12u); h->put32(0x300044u, 0x300100u);
            h->put32(0x300100u + 8u, obj);
            h->put16(0x300100u + 12u, salt); h->put8(0x300100u + 15u, 3u); h->put32(0x300100u + 20u, src_obj);
            h->put32(0x51df54u, 0x300400u); h->put16(0x300402u, 30u); h->put32(0x300408u, now);
            h->put32(obj + 0x24cu, dmg_time); h->put32(obj + 0x194u, src_h); h->put8(obj + 0x177u, flag_177);
        }
        const Word sp = stack + 0x1000u + (Word(rng()) & 0xfcu), site = 0x10b000u + Word(t), resume = site + 5u;
        hr.put32(sp, out_h); hr.put32(sp + 4u, out_b);
        hd.put32(sp, out_h); hd.put32(sp + 4u, out_b);
        Abi abi = make_abi(rng, sp, t % 8); abi.gp[0] = 0x11110000u;
        WState sr(hr.bank, hr.empty_obs, hr.services, Image::TitleUpdate15); sr.load(abi);
        WState sd(hd.bank, hd.empty_obs, hd.services, Image::TitleUpdate15); sd.load(abi);
        sr.push(site, resume); ref_10b330(sr);
        halo2::native_frame_weapon_damage_source::Scope<Harness> sc(hd.owner(), hd.services, hd);
        MockPort p{sd, sd.gp, sd.flags, &hd.pc};
        if (!halo2::native_frame_weapon_damage_source::transfer_port(p, site, resume)) return 1;
        assert_eq("0x10b330", sr.save(), sd.save(), hr.pc, hd.pc, hr, hd, {{stack, 0x2000u}, {out_h, 0x20u}});
        ++diff;
    }

    // 9. 0x1d3930 (anim_channel_flags)
    for (int t = 0; t < 150; ++t) {
        Harness hr, hd; hr.init_services(); hd.init_services();
        const Word ch = 0x300100u;
        const std::uint8_t en = static_cast<std::uint8_t>((t % 4 == 0) ? 0u : 1u);
        const Word w0 = (t % 3 == 0) ? 0xffffffffu : 5u;
        const std::uint16_t w6 = (t % 5 == 0) ? 0xffffu : 2u;
        const Word w20 = (t % 3 == 1) ? 0xffffffffu : 7u;
        const std::uint16_t w26 = (t % 5 == 1) ? 0xffffu : 3u;
        const float w80 = (t % 3 == 0) ? 0.1f : (t % 3 == 1 ? 0.5f : 0.9f);
        const std::uint16_t f12 = static_cast<std::uint16_t>(rng() & 0xffffu);
        const std::uint16_t f32 = static_cast<std::uint16_t>(rng() & 0xffffu);
        const std::uint8_t f6c = static_cast<std::uint8_t>(rng() & 0xffu);
        for (auto *h : {&hr, &hd}) {
            h->mount_page(stack, 0x2000u); h->mount_page(0x47c000u); h->mount_page(0x46a000u); h->mount_page(0x300000u);
            h->put8(0x47c1b4u, en); h->putf(0x46a330u, 0.25f); h->putf(0x46a234u, 0.75f);
            h->put32(ch, w0); h->put16(ch + 6u, w6); h->put16(ch + 0x12u, f12);
            h->put32(ch + 0x20u, w20); h->put16(ch + 0x26u, w26); h->put16(ch + 0x32u, f32);
            h->put8(ch + 0x6cu, f6c); h->putf(ch + 0x80u, w80);
        }
        const Word sp = stack + 0x1000u + (Word(rng()) & 0xfcu), site = 0x1d3000u + Word(t), resume = site + 5u;
        Abi abi = make_abi(rng, sp, t % 8); abi.gp[0] = ch;
        WState sr(hr.bank, hr.empty_obs, hr.services, Image::TitleUpdate15); sr.load(abi);
        WState sd(hd.bank, hd.empty_obs, hd.services, Image::TitleUpdate15); sd.load(abi);
        sr.push(site, resume); ref_1d3930(sr);
        halo2::native_frame_anim_channel_flags::Scope<Harness> sc(hd.owner(), hd.services, hd);
        MockPort p{sd, sd.gp, sd.flags, &hd.pc};
        if (!halo2::native_frame_anim_channel_flags::transfer_port(p, site, resume)) return 1;
        assert_eq("0x1d3930", sr.save(), sd.save(), hr.pc, hd.pc, hr, hd, {{stack, 0x2000u}, {ch, 0x84u}});
        ++diff;
    }

    // 10. 0x11e410 (object_phantom_tick_fast)
    for (int t = 0; t < 150; ++t) {
        Harness hr, hd; hr.init_services(); hd.init_services();
        const Word obj = 0x301000u;
        const std::uint16_t fw = static_cast<std::uint16_t>(((t % 3 == 0) ? 0x1000u : 0x0000u) | ((t % 2) ? 0x0100u : 0u));
        const Word ticks = static_cast<Word>(rng());
        for (auto *h : {&hr, &hd}) {
            h->mount_page(stack, 0x2000u); h->mount_page(0x4ec000u); h->mount_page(0x51d000u); h->mount_page(0x300000u, 0x2000u);
            h->put32(0x4ecbd0u, 0x300000u); h->put32(0x300044u, 0x300100u);
            h->put32(0x300100u + 8u, obj);
            h->put16(obj + 0xc0u, fw); h->put32(obj + 0xb4u, 0xffffffffu); h->put32(obj + 0xbcu, 0x12345678u);
            h->put32(0x51df54u, 0x300400u); h->put32(0x300408u, ticks);
        }
        const Word sp = stack + 0x1000u + (Word(rng()) & 0xfcu), site = 0x11e000u + Word(t), resume = site + 5u;
        hr.put32(sp, 0x00010000u); hd.put32(sp, 0x00010000u);
        Abi abi = make_abi(rng, sp, t % 8);
        WState sr(hr.bank, hr.empty_obs, hr.services, Image::TitleUpdate15); sr.load(abi);
        WState sd(hd.bank, hd.empty_obs, hd.services, Image::TitleUpdate15); sd.load(abi);
        sr.push(site, resume); ref_11e410(sr);
        halo2::native_frame_object_phantom_tick_fast::Scope<Harness> sc(hd.owner(), hd.services, hd);
        MockPort p{sd, sd.gp, sd.flags, &hd.pc};
        if (!halo2::native_frame_object_phantom_tick_fast::transfer_port(p, site, resume)) return 1;
        assert_eq("0x11e410", sr.save(), sd.save(), hr.pc, hd.pc, hr, hd, {{stack, 0x2000u}, {obj + 0xbcu, 8u}});
        ++diff;
    }

    // 11. 0x149680 (scratch_allocator_reset)
    for (int t = 0; t < 150; ++t) {
        Harness hr, hd; hr.init_services(); hd.init_services();
        const Word base = 0x300000u + Word(t % 16);
        const Word base2 = (t % 5 == 0) ? (0u - 0x105410u) : 0x300000u;
        for (auto *h : {&hr, &hd}) {
            h->mount_page(stack, 0x2000u); h->mount_page(0x51d000u); h->mount_page(0x486000u); h->mount_page(0x405000u, 0x2000u);
            h->put32(0x51df44u, base); h->put32(0x48605cu, base2);
        }
        const Word sp = stack + 0x1000u + (Word(rng()) & 0xfcu), site = 0x149000u + Word(t), resume = site + 5u;
        Abi abi = make_abi(rng, sp, t % 8);
        WState sr(hr.bank, hr.empty_obs, hr.services, Image::TitleUpdate15); sr.load(abi);
        WState sd(hd.bank, hd.empty_obs, hd.services, Image::TitleUpdate15); sd.load(abi);
        sr.push(site, resume); ref_149680(sr);
        halo2::native_frame_scratch_allocator_reset::Scope<Harness> sc(hd.owner(), hd.services, hd);
        MockPort p{sd, sd.gp, sd.flags, &hd.pc};
        if (!halo2::native_frame_scratch_allocator_reset::transfer_port(p, site, resume)) return 1;
        assert_eq("0x149680", sr.save(), sd.save(), hr.pc, hd.pc, hr, hd, {{stack, 0x2000u}, {0x51df48u, 1u}, {0x486070u, 4u}, {0x405410u, 0x24u}});
        ++diff;
    }

    // 12. 0x2e5db0 (convex_translate_support + 0x306790)
    for (int t = 0; t < 150; ++t) {
        Harness hr, hd; hr.init_services(); hd.init_services();
        const Word self = 0x300100u, inner = 0x300200u, vtbl = 0x300300u, dir = 0x300400u, out = 0x300500u;
        float tr[4], ext_v[4], dv[4];
        for (int i = 0; i < 4; ++i) { tr[i] = rand_f(rng); ext_v[i] = std::fabs(rand_f(rng)); dv[i] = rand_f(rng); }
        for (auto *h : {&hr, &hd}) {
            h->mount_page(stack, 0x2000u); h->mount_page(0x461000u); h->mount_page(0x46a000u); h->mount_page(0x300000u, 0x2000u);
            h->put32(0x461960u, 0x80000000u); h->put32(0x461964u, 0x80000000u);
            h->put32(0x461968u, 0x80000000u); h->put32(0x46196cu, 0x80000000u);
            h->putf(0x46a0e8u, 0.0f);
            h->put32(self + 0x30u, inner); h->put32(inner, vtbl); h->put32(vtbl + 0x30u, 0x306790u);
            for (int i = 0; i < 4; ++i) {
                h->putf(self + 0x10u + Word(i * 4), tr[i]);
                h->putf(inner + 0x10u + Word(i * 4), ext_v[i]);
                h->putf(dir + Word(i * 4), dv[i]);
            }
        }
        const Word sp = stack + 0x1000u + (Word(rng()) & 0xfcu), site = 0x2e5000u + Word(t), resume = site + 5u;
        hr.put32(sp, dir); hr.put32(sp + 4u, out);
        hd.put32(sp, dir); hd.put32(sp + 4u, out);
        Abi abi = make_abi(rng, sp, t % 8); abi.gp[1] = self;
        WState sr(hr.bank, hr.empty_obs, hr.services, Image::TitleUpdate15); sr.load(abi);
        WState sd(hd.bank, hd.empty_obs, hd.services, Image::TitleUpdate15); sd.load(abi);
        sr.push(site, resume); ref_2e5db0(sr);
        halo2::native_frame_convex_translate_support::Scope<Harness> sc(hd.owner(), hd.services, hd);
        MockPort p{sd, sd.gp, sd.flags, &hd.pc};
        if (!halo2::native_frame_convex_translate_support::transfer_port(p, site, resume)) return 1;
        assert_eq("0x2e5db0", sr.save(), sd.save(), hr.pc, hd.pc, hr, hd, {{stack, 0x2000u}, {out, 0x10u}});
        ++diff;
    }

    // 13. 0x1dd710 (body_constraint_find_fast)
    for (int t = 0; t < 100; ++t) {
        Harness hr, hd; hr.init_services(); hd.init_services();
        const Word body = 0x300100u;
        for (auto *h : {&hr, &hd}) {
            h->mount_page(stack, 0x2000u); h->mount_page(0x300000u);
            h->put32(body + 0x20u, 0xffffffffu);
        }
        const Word sp = stack + 0x1000u + (Word(rng()) & 0xfcu), site = 0x1dd000u + Word(t), resume = site + 5u;
        hr.put32(sp, 0x1234u); hd.put32(sp, 0x1234u);
        Abi abi = make_abi(rng, sp, t % 8); abi.gp[0] = body;
        WState sr(hr.bank, hr.empty_obs, hr.services, Image::TitleUpdate15); sr.load(abi);
        WState sd(hd.bank, hd.empty_obs, hd.services, Image::TitleUpdate15); sd.load(abi);
        sr.push(site, resume); ref_1dd710(sr);
        halo2::native_frame_body_constraint_find_fast::Scope<Harness> sc(hd.owner(), hd.services, hd);
        MockPort p{sd, sd.gp, sd.flags, &hd.pc};
        if (!halo2::native_frame_body_constraint_find_fast::transfer_port(p, site, resume)) return 1;
        assert_eq("0x1dd710", sr.save(), sd.save(), hr.pc, hd.pc, hr, hd, {{stack, 0x2000u}});
        ++diff;
    }

    // Refusal tests (busy / non-box vtable / non-empty list / watching)
    {
        // 0x11e410 busy when bit12 set and b4 != -1
        Harness h; h.init_services();
        h.mount_page(stack, 0x2000u); h.mount_page(0x4ec000u); h.mount_page(0x300000u, 0x2000u);
        h.put32(0x4ecbd0u, 0x300000u); h.put32(0x300044u, 0x300100u); h.put32(0x300108u, 0x301000u);
        h.put16(0x3010c0u, 0x1000u); h.put32(0x3010b4u, 0x00010002u); h.put32(stack + 0x1000u, 0u);
        Abi abi = make_abi(rng, stack + 0x1000u);
        WState s(h.bank, h.empty_obs, h.services, Image::TitleUpdate15); s.load(abi);
        halo2::native_frame_object_phantom_tick_fast::Scope<Harness> sc(h.owner(), h.services, h);
        MockPort p{s, s.gp, s.flags, &h.pc};
        if (halo2::native_frame_object_phantom_tick_fast::transfer_port(p, 0x11e000u, 0x11e005u)) return 1;
        ++ref_tests;
    }
    {
        // 0x2e5db0 busy when inner vtable method != 0x306790
        Harness h; h.init_services();
        h.mount_page(stack, 0x2000u); h.mount_page(0x300000u, 0x2000u);
        h.put32(0x300130u, 0x300200u); h.put32(0x300200u, 0x300300u); h.put32(0x300330u, 0x1f6610u);
        h.put32(stack + 0x1000u, 0x300400u); h.put32(stack + 0x1004u, 0x300500u);
        Abi abi = make_abi(rng, stack + 0x1000u); abi.gp[1] = 0x300100u;
        WState s(h.bank, h.empty_obs, h.services, Image::TitleUpdate15); s.load(abi);
        halo2::native_frame_convex_translate_support::Scope<Harness> sc(h.owner(), h.services, h);
        MockPort p{s, s.gp, s.flags, &h.pc};
        if (halo2::native_frame_convex_translate_support::transfer_port(p, 0x2e5000u, 0x2e5005u)) return 1;
        ++ref_tests;
    }
    {
        // 0x1dd710 busy when list_h != -1
        Harness h; h.init_services();
        h.mount_page(stack, 0x2000u); h.mount_page(0x300000u);
        h.put32(0x300120u, 0x00010000u); h.put32(stack + 0x1000u, 0x1234u);
        Abi abi = make_abi(rng, stack + 0x1000u); abi.gp[0] = 0x300100u;
        WState s(h.bank, h.empty_obs, h.services, Image::TitleUpdate15); s.load(abi);
        halo2::native_frame_body_constraint_find_fast::Scope<Harness> sc(h.owner(), h.services, h);
        MockPort p{s, s.gp, s.flags, &h.pc};
        if (halo2::native_frame_body_constraint_find_fast::transfer_port(p, 0x1dd000u, 0x1dd005u)) return 1;
        ++ref_tests;
    }
    {
        // watching refusal on 0x0b7e50, 0x149680, 0x1a8e50
        Harness h; h.init_services(); h.mount_page(stack, 0x2000u); h.mount_page(0x300000u, 0x2000u);
        h.watching = true;
        Abi abi = make_abi(rng, stack + 0x1000u); abi.gp[6] = 0x300100u;
        WState s(h.bank, h.empty_obs, h.services, Image::TitleUpdate15); s.load(abi);
        halo2::native_frame_object_sync_flag::Scope<Harness> sc1(h.owner(), h.services, h);
        halo2::native_frame_scratch_allocator_reset::Scope<Harness> sc2(h.owner(), h.services, h);
        halo2::native_frame_datum_iterator_next::Scope<Harness> sc3(h.owner(), h.services, h);
        MockPort p{s, s.gp, s.flags, &h.pc};
        if (halo2::native_frame_object_sync_flag::transfer_port(p, 0xb7000u, 0xb7005u)) return 1;
        if (halo2::native_frame_scratch_allocator_reset::transfer_port(p, 0x149000u, 0x149005u)) return 1;
        if (halo2::native_frame_datum_iterator_next::transfer_port(p, 0x1a8000u, 0x1a8005u)) return 1;
        ref_tests += 3;
    }

    std::printf("PASS wave19: %d differential, %d refusal\n", diff, ref_tests);
    return 0;
}
