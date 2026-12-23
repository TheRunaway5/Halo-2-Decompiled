// Differential + refusal + sanitizer test suite for Wave 16 native frame direct transfers:
//   1.  native_frame_unit_seat_aim_fast          (0x0cdcf0, RET 4, unseated / no-seat / bit4 fast paths + busy refusal)
//   2.  native_frame_unit_action_timer_fast      (0x0ea8d0, RET 8, idle / counter<limit fast paths + busy refusal)
//   3.  native_frame_ik_chain_fast               (0x1e1390, RET 16, no-parent / no-grandparent fast paths + busy refusal)
//   4.  native_frame_phantom_force_fast          (0x1da750, RET 8, flags&0x104000==0 fast path + busy refusal)
//   5.  native_frame_contact_point_store         (0x1fa0b0, RET 0, both body==-1 and body>=0 branches)
//   6.  native_frame_receiver_request            (0x047860 + 0x1e2b0, RET 8, edi==0 / alloc / overflow paths)
//   7.  native_frame_unit_weapon_action_fast     (0x0cc1e0, RET 12, action==0 / mismatch / out-of-range / noop-case + busy refusal)
//   8.  native_frame_vehicle_ground_effect_fast  (0x0f8850, RET 4, disabled / no-effect / speed<=eps + busy refusal)
//   9.  native_frame_phantom_overlap_fast        (0x315990, RET 4, count<=0 fast path + busy refusal)
//  10.  native_frame_broadphase_update_fast      (0x31fb60, RET 4, world==0 fast path + busy refusal)
//  11.  native_frame_model_light_cache_fast      (0x03ddc0, RET 4, cache-hit fast path + miss/presented refusal)
//  12.  native_frame_effect_color_blend          (0x178920, RET 4, all 4 branches + transfer_abi)
//  13.  native_frame_effect_system_update_fast   (0x251f70, RET 8, effe/bsdt/other x (loc==-1 / count<=0) + transfer_abi + busy refusal)
//  14.  native_frame_effect_event_parts_fast     (0x17d210, RET 4, count<=0 / all-parts-skipped + transfer_abi + busy refusal)
//  15.  native_frame_mp_player_flags_fast        (0x1617a0, RET 0, mode==4 fast path + busy refusal)
//  16.  native_frame_anim_channel_update_fast    (0x1d39c0 + 0x1d3930, RET 20, idle/skip fast paths + busy refusal)
#include "physics/runtime/native_tu15_frame_unit_seat_aim_fast_scope.hpp"
#include "physics/runtime/native_tu15_frame_unit_action_timer_fast_scope.hpp"
#include "physics/runtime/native_tu15_frame_ik_chain_fast_scope.hpp"
#include "physics/runtime/native_tu15_frame_phantom_force_fast_scope.hpp"
#include "physics/runtime/native_tu15_frame_contact_point_store_scope.hpp"
#include "physics/runtime/native_tu15_frame_receiver_request_scope.hpp"
#include "physics/runtime/native_tu15_frame_unit_weapon_action_fast_scope.hpp"
#include "physics/runtime/native_tu15_frame_vehicle_ground_effect_fast_scope.hpp"
#include "physics/runtime/native_tu15_frame_phantom_overlap_fast_scope.hpp"
#include "physics/runtime/native_tu15_frame_broadphase_update_fast_scope.hpp"
#include "physics/runtime/native_tu15_frame_model_light_cache_fast_scope.hpp"
#include "physics/runtime/native_tu15_frame_effect_color_blend_scope.hpp"
#include "physics/runtime/native_tu15_frame_effect_system_update_fast_scope.hpp"
#include "physics/runtime/native_tu15_frame_effect_event_parts_fast_scope.hpp"
#include "physics/runtime/native_tu15_frame_mp_player_flags_fast_scope.hpp"
#include "physics/runtime/native_tu15_frame_anim_channel_update_fast_scope.hpp"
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

Abi make_abi(std::mt19937 &rng, Word sp) {
    Abi a{};
    for (auto &g : a.gp) g = std::uint32_t(rng());
    a.gp[4] = sp;
    a.eflags = 0x202u | (std::uint32_t(rng()) & 0x8d5u);
    a.fs_base = 0x62300000u;
    a.floating_point = SourcePhysicsFactoryFloatingPoint{0x037fu, 0x1f80u};
    a.x87_status = 0u;
    for (auto &x : a.xmm) {
        std::uint32_t lanes[4]{std::uint32_t(rng()), std::uint32_t(rng()), std::uint32_t(rng()), std::uint32_t(rng())};
        std::memcpy(x.data(), lanes, sizeof(lanes));
    }
    return a;
}

std::vector<std::byte> dump_pages(SourceRuntimeMemory &bank, const std::vector<std::pair<Word, std::size_t>> &ranges) {
    std::vector<std::byte> out;
    for (auto [base, sz] : ranges) {
        std::vector<std::byte> buf(sz);
        bank.read(base, buf);
        out.insert(out.end(), buf.begin(), buf.end());
    }
    return out;
}

void assert_equal_abi(const char *tag, const Abi &ref, const Abi &dir, Word ref_pc, Word dir_pc,
                      const std::vector<std::byte> &ref_mem, const std::vector<std::byte> &dir_mem) {
    if (ref.gp != dir.gp) {
        std::fprintf(stderr, "FAIL %s: GP mismatch\n", tag);
        for (unsigned i = 0; i < 8; ++i)
            if (ref.gp[i] != dir.gp[i])
                std::fprintf(stderr, "  gp[%u]: ref=0x%08x dir=0x%08x\n", i, ref.gp[i], dir.gp[i]);
        std::exit(1);
    }
    if ((ref.eflags & 0x8d5u) != (dir.eflags & 0x8d5u)) {
        std::fprintf(stderr, "FAIL %s: EFLAGS mismatch ref=0x%x dir=0x%x\n", tag, ref.eflags, dir.eflags);
        std::exit(1);
    }
    if (ref.xmm != dir.xmm) {
        std::fprintf(stderr, "FAIL %s: XMM mismatch\n", tag);
        std::exit(1);
    }
    if (ref.x87_depth != dir.x87_depth || ref.x87_status != dir.x87_status) {
        std::fprintf(stderr, "FAIL %s: x87 mismatch depth %u/%u status 0x%x/0x%x\n",
                     tag, ref.x87_depth, dir.x87_depth, ref.x87_status, dir.x87_status);
        std::exit(1);
    }
    if (ref_pc != dir_pc) {
        std::fprintf(stderr, "FAIL %s: cursor mismatch ref=0x%x dir=0x%x\n", tag, ref_pc, dir_pc);
        std::exit(1);
    }
    if (ref_mem != dir_mem) {
        std::fprintf(stderr, "FAIL %s: memory mismatch\n", tag);
        for (std::size_t i = 0; i < ref_mem.size(); ++i)
            if (ref_mem[i] != dir_mem[i]) {
                std::fprintf(stderr, "  first diff at 0x%zx: ref=0x%02x dir=0x%02x\n",
                             i, unsigned(ref_mem[i]), unsigned(dir_mem[i]));
                break;
            }
        std::exit(1);
    }
}

// Reference functions matching TU1.5 generated code verbatim
void ref_cdcf0(WState &s) {
    if (s.services.instruction) s.services.instruction(0xcdcf0u);
    s.set(1, r(s.memory, 0x4ecbd0u, 4), 4, 0);
    s.set(2, r(s.memory, 0x44u + s.gp[1], 4), 4, 0);
    s.set(0, s.flags.logic(s.reg(0, 4, 0) & 0xffffu, 4), 4, 0);
    s.set(4, s.flags.minus(s.reg(4, 4, 0), 0x4cu, 4), 4, 0);
    s.set(0, s.gp[0] + s.gp[0] * 2u, 4, 0);
    s.set(1, r(s.memory, 0x8u + s.gp[2] + s.gp[0] * 4u, 4), 4, 0);
    s.push(0xcdd08u, s.reg(5, 4, 0));
    s.set(5, r(s.memory, 0x54u + s.gp[4], 4), 4, 0);
    s.push(0xcdd0du, s.reg(6, 4, 0));
    s.set(6, r(s.memory, 0x13cu + s.gp[1], 4), 4, 0);
    s.set(0, s.flags.logic(s.reg(0, 1, 0) ^ s.reg(0, 1, 0), 1), 1, 0);
    s.flags.minus(s.reg(6, 4, 0), 0xffffffffu, 4);
    if (s.flags.zf) goto Lcdf1b;
    s.set(6, r(s.memory, 0x1fcu + s.gp[1], 2), 2, 0);
    s.flags.minus(s.reg(6, 2, 0), 0xffffffffu, 2);
    if (s.flags.zf) goto Lcdf1b;
    s.push(0xcdd30u, s.reg(3, 4, 0));
    s.set(3, r(s.memory, 0x14u + s.gp[1], 4), 4, 0);
    s.set(1, s.reg(3, 4, 0), 4, 0);
    s.set(1, s.flags.logic(s.reg(1, 4, 0) & 0xffffu, 4), 4, 0);
    s.set(1, s.gp[1] + s.gp[1] * 2u, 4, 0);
    s.set(2, r(s.memory, 0x8u + s.gp[2] + s.gp[1] * 4u, 4), 4, 0);
    s.set(1, r(s.memory, s.gp[2], 4), 4, 0);
    s.set(2, r(s.memory, 0x4f0414u, 4), 4, 0);
    s.set(1, s.flags.logic(s.reg(1, 4, 0) & 0xffffu, 4), 4, 0);
    s.set(1, s.flags.shift(s.reg(1, 4, 0), 4u, 4), 4, 0);
    s.set(1, r(s.memory, 0x8u + s.gp[1] + s.gp[2], 4), 4, 0);
    s.set(1, r(s.memory, 0x1ccu + s.gp[1], 4), 4, 0);
    s.set(2, sext(s.reg(6, 2, 0), 2), 4, 0);
    s.set(2, s.flags.product(s.reg(2, 4, 0), 0xb0u), 4, 0);
    s.set(2, r(s.memory, s.gp[2] + s.gp[1], 4), 4, 0);
    s.set(2, s.flags.right(s.reg(2, 4, 0), 4u, 4, false), 4, 0);
    s.flags.logic(s.reg(2, 1, 0) & 1u, 1);
    if (!s.flags.zf) goto Lcdf1a;
    std::exit(2);
Lcdf1a: s.set(3, s.pop(), 4, 0);
Lcdf1b: s.set(6, s.pop(), 4, 0);
    s.set(5, s.pop(), 4, 0);
    s.set(4, s.flags.plus(s.reg(4, 4, 0), 0x4cu, 4), 4, 0);
    if (s.services.instruction) s.services.instruction(0xcdf20u);
    s.pop(); s.gp[4] += 4u;
}

void ref_ea8d0(WState &s) {
    s.set(1, r(s.memory, 0x4ecbd0u, 4), 4, 0);
    s.set(2, r(s.memory, 0x44u + s.gp[1], 4), 4, 0);
    s.push(0xea8d9u, s.reg(3, 4, 0));
    s.push(0xea8dau, s.reg(5, 4, 0));
    s.set(5, r(s.memory, 0xcu + s.gp[4], 4), 4, 0);
    s.set(0, s.reg(5, 4, 0), 4, 0);
    s.set(0, s.flags.logic(s.reg(0, 4, 0) & 0xffffu, 4), 4, 0);
    s.set(0, s.gp[0] * 3u, 4, 0);
    s.set(0, r(s.memory, 0x8u + s.gp[2] + s.gp[0] * 4u, 4), 4, 0);
    s.push(0xea8edu, s.reg(6, 4, 0));
    s.set(6, sext(r(s.memory, 0x346u + s.gp[0], 2), 2), 4, 0);
    s.set(6, s.flags.plus(s.reg(6, 4, 0), s.reg(0, 4, 0), 4), 4, 0);
    s.set(0, r(s.memory, 0xeu + s.gp[6], 1), 1, 0);
    s.set(0, s.flags.increment(s.reg(0, 1, 0), 1, false), 1, 0);
    w(s.memory, s.observe, 0xea8fcu, 0xeu + s.gp[6], 1, s.reg(0, 1, 0));
    s.set(1, s.reg(0, 1, 0), 1, 0);
    s.set(0, sext(r(s.memory, 0xcu + s.gp[6], 1), 1), 4, 0);
    s.set(0, s.flags.increment(s.reg(0, 4, 0), 4, true), 4, 0);
    s.set(3, 1u, 1, 0);
    if (s.flags.zf) { s.flags.minus(s.reg(1, 1, 0), 2u, 1); if (s.flags.sf != s.flags.of) goto Lea95f; std::exit(2); }
    s.set(0, s.flags.increment(s.reg(0, 4, 0), 4, true), 4, 0);
    if (s.flags.zf) { s.flags.minus(s.reg(1, 1, 0), r(s.memory, 0xfu + s.gp[6], 1), 1); if (s.flags.sf != s.flags.of) goto Lea95f; std::exit(2); }
    s.set(0, s.flags.increment(s.reg(0, 4, 0), 4, true), 4, 0);
    if (!s.flags.zf) goto Lea95f;
    std::exit(2);
Lea95f:
    s.set(6, s.pop(), 4, 0);
    s.set(5, s.pop(), 4, 0);
    s.set(0, s.reg(3, 1, 0), 1, 0);
    s.set(3, s.pop(), 4, 0);
    if (s.services.instruction) s.services.instruction(0xea964u);
    s.pop(); s.gp[4] += 8u;
}

void ref_1e1390(WState &s) {
    s.set(1, r(s.memory, 0x4f0414u, 4), 4, 0);
    s.set(0, s.flags.logic(s.reg(0, 4, 0) & 0xffffu, 4), 4, 0);
    s.set(4, s.flags.minus(s.reg(4, 4, 0), 0xa4u, 4), 4, 0);
    s.set(0, s.flags.shift(s.reg(0, 4, 0), 4u, 4), 4, 0);
    s.push(0x1e13a4u, s.reg(5, 4, 0));
    s.set(5, r(s.memory, 0x8u + s.gp[0] + s.gp[1], 4), 4, 0);
    s.set(0, r(s.memory, 0x4cu + s.gp[5], 4), 4, 0);
    s.set(2, s.gp[6] * 3u, 4, 0);
    s.set(2, s.flags.shift(s.reg(2, 4, 0), 5u, 4), 4, 0);
    s.set(1, r(s.memory, 4u + s.gp[2] + s.gp[0], 2), 2, 0);
    s.flags.minus(s.reg(1, 2, 0), 0xffffffffu, 2);
    if (s.flags.zf) goto L1e14e4;
    s.set(1, sext(s.reg(1, 2, 0), 2), 4, 0);
    w(s.memory, s.observe, 0x1e13c4u, 4u + s.gp[4], 4, s.reg(1, 4, 0));
    s.set(1, s.gp[1] * 3u, 4, 0);
    s.set(1, s.flags.shift(s.reg(1, 4, 0), 5u, 4), 4, 0);
    s.set(0, sext(r(s.memory, 4u + s.gp[1] + s.gp[0], 2), 2), 4, 0);
    s.flags.minus(s.reg(0, 2, 0), 0xffffu, 2);
    w(s.memory, s.observe, 0x1e13d7u, 8u + s.gp[4], 4, s.reg(0, 4, 0));
    if (s.flags.zf) goto L1e14e4;
    std::exit(2);
L1e14e4:
    s.set(5, s.pop(), 4, 0);
    s.set(4, s.flags.plus(s.reg(4, 4, 0), 0xa4u, 4), 4, 0);
    if (s.services.instruction) s.services.instruction(0x1e14ebu);
    s.pop(); s.gp[4] += 16u;
}

void ref_1da750(WState &s) {
    s.set(1, r(s.memory, 4u + s.gp[4], 4), 4, 0);
    s.set(0, r(s.memory, 4u + s.gp[1], 4), 4, 0);
    s.set(4, s.flags.minus(s.reg(4, 4, 0), 0x1d4u, 4), 4, 0);
    s.flags.logic(s.reg(0, 4, 0) & 0x104000u, 4);
    if (!s.flags.zf) std::exit(2);
    s.set(4, s.flags.plus(s.reg(4, 4, 0), 0x1d4u, 4), 4, 0);
    if (s.services.instruction) s.services.instruction(0x1db7f0u);
    s.pop(); s.gp[4] += 8u;
}

void ref_1fa0b0(WState &s) {
    s.push(0x1fa0b0u, s.reg(3, 4, 0));
    s.push(0x1fa0b1u, s.reg(7, 4, 0));
    s.set(7, r(s.memory, 0x52be5cu, 4), 4, 0);
    s.set(3, r(s.memory, 0x44u + s.gp[7], 4), 4, 0);
    s.set(0, s.flags.logic(s.reg(0, 4, 0) & 0xffffu, 4), 4, 0);
    s.set(0, s.gp[0] * 5u, 4, 0);
    s.set(0, s.flags.shift(s.reg(0, 4, 0), 5u, 4), 4, 0);
    s.set(0, s.flags.plus(s.reg(0, 4, 0), s.reg(3, 4, 0), 4), 4, 0);
    s.flags.minus(s.reg(2, 4, 0), 0xffffffffu, 4);
    s.set(3, r(s.memory, s.gp[1], 4), 4, 0);
    s.set(7, 0x64u + s.gp[6], 4, 0);
    w(s.memory, s.observe, 0x1fa0d0u, s.gp[7], 4, s.reg(3, 4, 0));
    s.set(3, r(s.memory, 4u + s.gp[1], 4), 4, 0);
    w(s.memory, s.observe, 0x1fa0d5u, 4u + s.gp[7], 4, s.reg(3, 4, 0));
    s.set(1, r(s.memory, 8u + s.gp[1], 4), 4, 0);
    w(s.memory, s.observe, 0x1fa0dbu, 8u + s.gp[7], 4, s.reg(1, 4, 0));
    s.set(7, s.pop(), 4, 0);
    s.set(3, s.pop(), 4, 0);
    if (s.flags.zf) {
        s.set(1, r(s.memory, 0x55d728u, 2), 2, 0);
        w(s.memory, s.observe, 0x1fa0fcu, 0x60u + s.gp[6], 2, s.reg(1, 2, 0));
        if (s.services.instruction) s.services.instruction(0x1fa100u);
        s.pop(); return;
    }
    s.set(0, r(s.memory, 0x88u + s.gp[0], 4), 4, 0);
    s.set(2, s.gp[2] * 9u, 4, 0);
    s.set(0, r(s.memory, 0x12u + s.gp[0] + s.gp[2] * 8u, 2), 2, 0);
    w(s.memory, s.observe, 0x1fa0f0u, 0x60u + s.gp[6], 2, s.reg(0, 2, 0));
    if (s.services.instruction) s.services.instruction(0x1fa0f4u);
    s.pop();
}

void ref_1e2b0(WState &s) {
    s.set(1, r(s.memory, 0x4c2aa0u, 4), 4, 0);
    s.set(2, s.flags.logic(s.reg(2, 4, 0) ^ s.reg(2, 4, 0), 4), 4, 0);
    s.set(0, s.flags.logic(s.reg(0, 4, 0) ^ s.reg(0, 4, 0), 4), 4, 0);
    s.flags.minus(s.reg(1, 4, 0), 0x400u, 4);
    if (s.flags.sf == s.flags.of) {
        s.flags.minus(r(s.memory, 0x4c2ab1u, 1), s.reg(2, 1, 0), 1);
        if (!s.flags.zf) w(s.memory, s.observe, 0x1e2e2u, 0x4c2ab1u, 1, s.reg(2, 1, 0));
        s.pop(); return;
    }
    s.set(0, s.reg(1, 4, 0), 4, 0);
    s.set(0, s.flags.product(s.reg(0, 4, 0), 0x70u), 4, 0);
    s.set(0, s.flags.plus(s.reg(0, 4, 0), r(s.memory, 0x4c2aa8u, 4), 4), 4, 0);
    s.set(1, s.flags.increment(s.reg(1, 4, 0), 4, false), 4, 0);
    w(s.memory, s.observe, 0x1e2ceu, s.gp[0], 4, s.reg(2, 4, 0));
    w(s.memory, s.observe, 0x1e2d0u, 0x4c2aa0u, 4, s.reg(1, 4, 0));
    w(s.memory, s.observe, 0x1e2d6u, 0xcu + s.gp[0], 1, s.reg(2, 1, 0));
    s.pop();
}

void ref_47860(WState &s) {
    s.flags.logic(s.reg(7, 4, 0) & s.reg(7, 4, 0), 4);
    if (s.flags.zf) { if (s.services.instruction) s.services.instruction(0x47917u); s.pop(); s.gp[4] += 8u; return; }
    s.push(0x47868u, 0x4786du); ref_1e2b0(s);
    s.flags.logic(s.reg(0, 4, 0) & s.reg(0, 4, 0), 4);
    if (s.flags.zf) {
        s.set(0, r(s.memory, 0x56e198u, 1), 1, 0);
        s.flags.logic(s.reg(0, 1, 0), 1);
        if (s.flags.zf) w(s.memory, s.observe, 0x47910u, 0x56e198u, 1, 1u);
        if (s.services.instruction) s.services.instruction(0x47917u);
        s.pop(); s.gp[4] += 8u; return;
    }
    s.xmm[0] = _mm_sub_ss(_mm_set_ss(f(r(s.memory, s.gp[6], 4))), _mm_set_ss(f(r(s.memory, 0x491e38u, 4))));
    s.xmm[1] = _mm_sub_ss(_mm_set_ss(f(r(s.memory, 4u + s.gp[6], 4))), _mm_set_ss(f(r(s.memory, 0x491e3cu, 4))));
    s.xmm[2] = _mm_sub_ss(_mm_set_ss(f(r(s.memory, 8u + s.gp[6], 4))), _mm_set_ss(f(r(s.memory, 0x491e40u, 4))));
    w(s.memory, s.observe, 0x4789bu, s.gp[0], 4, 3u);
    s.xmm[3] = _mm_mul_ss(_mm_set_ss(f(r(s.memory, 0x491e4cu, 4))), s.xmm[2]);
    s.xmm[2] = _mm_mul_ss(_mm_set_ss(f(r(s.memory, 0x491e48u, 4))), s.xmm[1]);
    s.xmm[1] = _mm_mul_ss(_mm_set_ss(f(r(s.memory, 0x491e44u, 4))), s.xmm[0]);
    s.xmm[0] = _mm_xor_ps(s.xmm[0], s.xmm[0]);
    w(s.memory, s.observe, 0x478c8u, 0x20u + s.gp[0], 4, 0x48e30u);
    s.xmm[3] = _mm_add_ss(s.xmm[3], s.xmm[2]);
    s.xmm[3] = _mm_add_ss(s.xmm[3], s.xmm[1]);
    s.xmm[0] = _mm_sub_ss(s.xmm[0], s.xmm[3]);
    w(s.memory, s.observe, 0x478dbu, 4u + s.gp[0], 4, u(_mm_cvtss_f32(s.xmm[0])));
    s.set(2, r(s.memory, s.gp[6], 4), 4, 0);
    s.set(1, 0x64u + s.gp[0], 4, 0);
    w(s.memory, s.observe, 0x478e5u, s.gp[1], 4, s.reg(2, 4, 0));
    s.set(2, r(s.memory, 4u + s.gp[6], 4), 4, 0);
    w(s.memory, s.observe, 0x478eau, 4u + s.gp[1], 4, s.reg(2, 4, 0));
    s.set(2, r(s.memory, 8u + s.gp[6], 4), 4, 0);
    w(s.memory, s.observe, 0x478f0u, 8u + s.gp[1], 4, s.reg(2, 4, 0));
    s.set(1, r(s.memory, 4u + s.gp[4], 4), 4, 0);
    s.set(2, r(s.memory, 8u + s.gp[4], 4), 4, 0);
    w(s.memory, s.observe, 0x478fbu, 0x24u + s.gp[0], 4, s.reg(1, 4, 0));
    w(s.memory, s.observe, 0x478feu, 0x28u + s.gp[0], 4, s.reg(2, 4, 0));
    w(s.memory, s.observe, 0x47901u, 0x2cu + s.gp[0], 4, s.reg(7, 4, 0));
    if (s.services.instruction) s.services.instruction(0x47904u);
    s.pop(); s.gp[4] += 8u;
}

void ref_cc1e0(WState &s) {
    s.set(0, r(s.memory, 0xcu + s.gp[4], 4), 4, 0);
    s.flags.logic(s.reg(0, 4, 0), 4);
    s.push(0xcc1e6u, s.reg(5, 4, 0));
    s.set(5, r(s.memory, 0xcu + s.gp[4], 4), 4, 0);
    if (s.flags.zf) goto Lcc305;
    s.set(0, r(s.memory, 8u + s.gp[4], 4), 4, 0);
    s.push(0xcc1f5u, s.reg(6, 4, 0));
    s.set(0, s.flags.logic(s.reg(0, 4, 0) & 0xffffu, 4), 4, 0);
    s.set(6, s.gp[0] * 3u, 4, 0);
    s.push(0xcc1feu, s.reg(7, 4, 0));
    s.set(7, r(s.memory, 0x4ecbd0u, 4), 4, 0);
    s.set(0, r(s.memory, 0x44u + s.gp[7], 4), 4, 0);
    s.set(6, s.flags.shift(s.reg(6, 4, 0), 2u, 4), 4, 0);
    s.set(1, r(s.memory, 8u + s.gp[0] + s.gp[6], 4), 4, 0);
    s.set(2, sext(r(s.memory, 0x212u + s.gp[1], 1), 1), 2, 0);
    s.set(0, s.flags.logic(s.reg(0, 4, 0) | 0xffffffffu, 4), 4, 0);
    s.flags.minus(s.reg(2, 2, 0), 0xffffffffu, 2);
    if (!s.flags.zf) { s.set(2, sext(s.reg(2, 2, 0), 2), 4, 0); s.set(0, r(s.memory, 0x218u + s.gp[1] + s.gp[2] * 4u, 4), 4, 0); }
    s.flags.minus(s.reg(5, 4, 0), s.reg(0, 4, 0), 4);
    s.set(0, r(s.memory, 0x44u + s.gp[7], 4), 4, 0);
    s.set(0, r(s.memory, 8u + s.gp[0] + s.gp[6], 4), 4, 0);
    s.set(1, sext(r(s.memory, 0x213u + s.gp[0], 1), 1), 2, 0);
    s.push(0xcc23bu, s.reg(3, 4, 0));
    s.set(3, s.flags.zf, 1, 0);
    s.set(2, s.flags.logic(s.reg(2, 4, 0) | 0xffffffffu, 4), 4, 0);
    s.flags.minus(s.reg(1, 2, 0), 0xffffffffu, 2);
    if (!s.flags.zf) { s.set(1, sext(s.reg(1, 2, 0), 2), 4, 0); s.set(2, r(s.memory, 0x218u + s.gp[0] + s.gp[1] * 4u, 4), 4, 0); }
    s.flags.minus(s.reg(5, 4, 0), s.reg(2, 4, 0), 4);
    s.set(0, s.flags.zf, 1, 0);
    s.flags.logic(s.reg(3, 1, 0), 1);
    s.set(3, s.pop(), 4, 0);
    if (!s.flags.zf) {
        s.set(0, r(s.memory, 0x18u + s.gp[4], 4), 4, 0);
        s.set(0, s.flags.increment(s.reg(0, 4, 0), 4, true), 4, 0);
        s.flags.minus(s.reg(0, 4, 0), 7u, 4);
        if (!s.flags.cf && !s.flags.zf) goto Lcc303;
        if (r(s.memory, 0xcc30cu + s.gp[0] * 4u, 4) == 0xcc303u) goto Lcc303;
        std::exit(2);
    }
    s.flags.logic(s.reg(0, 1, 0), 1);
    if (s.flags.zf) goto Lcc303;
    s.set(0, r(s.memory, 0x18u + s.gp[4], 4), 4, 0);
    s.set(0, s.flags.increment(s.reg(0, 4, 0), 4, true), 4, 0);
    s.flags.minus(s.reg(0, 4, 0), 7u, 4);
    if (!s.flags.cf && !s.flags.zf) goto Lcc303;
    if (r(s.memory, 0xcc32cu + s.gp[0] * 4u, 4) == 0xcc303u) goto Lcc303;
    std::exit(2);
Lcc303: s.set(7, s.pop(), 4, 0); s.set(6, s.pop(), 4, 0);
Lcc305: s.set(5, s.pop(), 4, 0);
    if (s.services.instruction) s.services.instruction(0xcc306u);
    s.pop(); s.gp[4] += 12u;
}

void ref_f8850(WState &s) {
    s.push(0xf8850u, s.reg(5, 4, 0));
    s.set(5, s.reg(4, 4, 0), 4, 0);
    s.set(4, s.flags.logic(s.reg(4, 4, 0) & 0xfffffff8u, 4), 4, 0);
    s.set(4, s.flags.minus(s.reg(4, 4, 0), 0x8ccu, 4), 4, 0);
    s.set(0, r(s.memory, 0x51daeeu, 1), 1, 0);
    s.flags.logic(s.reg(0, 1, 0), 1);
    s.push(0xf8863u, s.reg(3, 4, 0));
    s.push(0xf8864u, s.reg(6, 4, 0));
    s.push(0xf8865u, s.reg(7, 4, 0));
    if (s.flags.zf) goto Lf8bc0;
    s.set(2, r(s.memory, 8u + s.gp[5], 4), 4, 0);
    s.set(1, r(s.memory, 0x4ecbd0u, 4), 4, 0);
    s.set(1, r(s.memory, 0x44u + s.gp[1], 4), 4, 0);
    s.set(6, r(s.memory, 0x4f0414u, 4), 4, 0);
    s.set(0, s.flags.logic(s.reg(2, 4, 0) & 0xffffu, 4), 4, 0);
    s.set(0, r(s.memory, 8u + s.gp[1] + s.gp[0] * 12u, 4), 4, 0);
    s.set(1, s.flags.shift(s.flags.logic(r(s.memory, s.gp[0], 4) & 0xffffu, 4), 4u, 4), 4, 0);
    s.set(1, r(s.memory, 8u + s.gp[1] + s.gp[6], 4), 4, 0);
    s.set(7, r(s.memory, 0x2a0u + s.gp[1], 4), 4, 0);
    s.set(6, s.flags.logic(s.reg(6, 4, 0) | 0xffffffffu, 4), 4, 0);
    s.flags.minus(s.reg(7, 4, 0), s.reg(6, 4, 0), 4);
    w(s.memory, s.observe, 0xf88a6u, 0x34u + s.gp[4], 4, s.reg(0, 4, 0));
    w(s.memory, s.observe, 0xf88aau, 0x30u + s.gp[4], 4, s.reg(1, 4, 0));
    if (s.flags.zf) goto Lf8bc0;
    s.xmm[0] = _mm_set_ss(f(r(s.memory, 0x25cu + s.gp[0], 4)));
    s.flags.scalar_compare(s.xmm[0], _mm_set_ss(f(r(s.memory, 0x46a0e8u, 4))), false);
    if (s.flags.cf || s.flags.zf) goto Lf8bc0;
    std::exit(2);
Lf8bc0:
    s.set(7, s.pop(), 4, 0); s.set(6, s.pop(), 4, 0); s.set(3, s.pop(), 4, 0);
    s.set(4, s.reg(5, 4, 0), 4, 0);
    s.set(5, s.pop(), 4, 0);
    if (s.services.instruction) s.services.instruction(0xf8bc6u);
    s.pop(); s.gp[4] += 4u;
}

void ref_315990(WState &s) {
    s.push(0x315990u, s.reg(1, 4, 0));
    s.push(0x315991u, s.reg(3, 4, 0));
    s.push(0x315992u, s.reg(5, 4, 0));
    s.push(0x315993u, s.reg(7, 4, 0));
    s.set(7, s.reg(1, 4, 0), 4, 0);
    s.set(0, r(s.memory, 8u + s.gp[7], 4), 4, 0);
    s.set(5, r(s.memory, 0xccu + s.gp[0], 4), 4, 0);
    s.set(3, r(s.memory, 0xc4u + s.gp[7], 4), 4, 0);
    s.set(3, s.flags.increment(s.reg(3, 4, 0), 4, true), 4, 0);
    s.set(1, r(s.memory, s.gp[5], 4), 4, 0);
    w(s.memory, s.observe, 0x3159a9u, 0xcu + s.gp[4], 4, s.reg(1, 4, 0));
    if (!s.flags.sf) std::exit(2);
    s.set(7, s.pop(), 4, 0); s.set(5, s.pop(), 4, 0); s.set(3, s.pop(), 4, 0); s.set(1, s.pop(), 4, 0);
    if (s.services.instruction) s.services.instruction(0x3159eeu);
    s.pop(); s.gp[4] += 4u;
}

void ref_31fb60(WState &s) {
    s.set(0, r(s.memory, s.fs_base, 4), 4, 0);
    s.push(0x31fb66u, 0xffffffffu);
    s.push(0x31fb68u, 0x37fd30u);
    s.push(0x31fb6du, s.reg(0, 4, 0));
    w(s.memory, s.observe, 0x31fb6eu, s.fs_base, 4, s.reg(4, 4, 0));
    s.set(4, s.flags.minus(s.reg(4, 4, 0), 0x2cu, 4), 4, 0);
    s.push(0x31fb78u, s.reg(6, 4, 0));
    s.set(6, s.reg(1, 4, 0), 4, 0);
    s.set(0, r(s.memory, 8u + s.gp[6], 4), 4, 0);
    s.flags.logic(s.reg(0, 4, 0), 4);
    if (!s.flags.zf) std::exit(2);
    s.set(1, r(s.memory, 0x30u + s.gp[4], 4), 4, 0);
    s.set(6, s.pop(), 4, 0);
    w(s.memory, s.observe, 0x31fc81u, s.fs_base, 4, s.reg(1, 4, 0));
    s.set(4, s.flags.plus(s.reg(4, 4, 0), 0x38u, 4), 4, 0);
    if (s.services.instruction) s.services.instruction(0x31fc8bu);
    s.pop(); s.gp[4] += 4u;
}

void ref_3ddc0(WState &s) {
    s.set(4, s.flags.minus(s.reg(4, 4, 0), 0xcu, 4), 4, 0);
    s.push(0x3ddc3u, s.reg(3, 4, 0));
    s.set(3, r(s.memory, 0x14u + s.gp[4], 4), 4, 0);
    s.push(0x3ddc8u, s.reg(5, 4, 0));
    s.set(0, s.flags.logic(s.reg(3, 4, 0) & 0xffffu, 4), 4, 0);
    s.set(5, s.gp[0] * 3u, 4, 0);
    s.set(0, r(s.memory, 0x4ecbd0u, 4), 4, 0);
    s.set(1, r(s.memory, 0x44u + s.gp[0], 4), 4, 0);
    s.set(5, s.flags.shift(s.reg(5, 4, 0), 2u, 4), 4, 0);
    s.set(0, r(s.memory, 8u + s.gp[1] + s.gp[5], 4), 4, 0);
    w(s.memory, s.observe, 0x3dde2u, 0x10u + s.gp[4], 4, s.reg(0, 4, 0));
    s.set(0, r(s.memory, 0xccu + s.gp[0], 4), 4, 0);
    s.push(0x3ddecu, s.reg(6, 4, 0));
    s.set(1, s.flags.logic(s.reg(1, 1, 0) ^ s.reg(1, 1, 0), 1), 1, 0);
    s.flags.minus(s.reg(0, 4, 0), 0xffffffffu, 4);
    s.push(0x3ddf2u, s.reg(7, 4, 0));
    s.set(7, r(s.memory, 0x515f14u, 4), 4, 0);
    if (s.flags.zf) std::exit(2);
    s.set(6, r(s.memory, 0x44u + s.gp[7], 4), 4, 0);
    s.set(2, s.flags.shift(s.flags.logic(s.reg(0, 4, 0) & 0xffffu, 4), 8u, 4), 4, 0);
    s.flags.minus(r(s.memory, 4u + s.gp[2] + s.gp[6], 4), s.reg(3, 4, 0), 4);
    if (!s.flags.zf) std::exit(2);
    w(s.memory, s.observe, 0x3de0fu, 0x10u + s.gp[4], 4, s.reg(0, 4, 0));
    s.set(6, r(s.memory, 0x10u + s.gp[4], 4), 4, 0);
    s.set(2, r(s.memory, 0x44u + s.gp[7], 4), 4, 0);
    s.set(6, s.flags.plus(s.flags.shift(s.flags.logic(s.reg(6, 4, 0) & 0xffffu, 4), 8u, 4), s.reg(2, 4, 0), 4), 4, 0);
    s.flags.logic(s.reg(1, 1, 0), 1);
    s.set(0, r(s.memory, 0x10u + s.gp[4], 4), 4, 0);
    s.set(7, s.pop(), 4, 0); s.set(6, s.pop(), 4, 0); s.set(5, s.pop(), 4, 0); s.set(3, s.pop(), 4, 0);
    s.set(4, s.flags.plus(s.reg(4, 4, 0), 0xcu, 4), 4, 0);
    if (s.services.instruction) s.services.instruction(0x3dfb7u);
    s.pop(); s.gp[4] += 4u;
}

std::uint32_t native_single_spill(long double x, std::uint16_t &status) {
    std::uint32_t result{};
    std::uint16_t actual{};
    asm volatile("fldt %2\n\tfstps %0\n\tfnstsw %1" : "=m"(result), "=m"(actual) : "m"(x) : "st");
    status = static_cast<std::uint16_t>((status & ~0x200u) | (actual & 0x200u));
    return result;
}
using halo2::physics_contact_runtime_detail::integer_spill;

void ref_1346c0(WState &s) {
    s.push(0x1346c0u, s.reg(1, 4, 0));
    s.set(2, s.flags.logic(s.flags.right(s.reg(1, 4, 0), 0x10u, 4, false) & 0xffu, 4), 4, 0);
    s.flags.logic(s.reg(2, 4, 0), 4);
    w(s.memory, s.observe, 0x1346ceu, s.gp[4], 4, s.reg(2, 4, 0));
    s.fp.push(static_cast<long double>(si(r(s.memory, s.gp[4], 4)))); s.fp.status &= ~0x200u;
    if (s.flags.sf != s.flags.of) s.fp.st(0) = add(s.fp.st(0), ext(f(r(s.memory, 0x46a0c8u, 4))));
    s.fp.st(0) = mul(s.fp.st(0), ext(f(r(s.memory, 0x46a0c4u, 4))));
    s.set(2, s.flags.logic(s.flags.right(s.reg(1, 4, 0), 8u, 4, false) & 0xffu, 4), 4, 0);
    s.flags.logic(s.reg(2, 4, 0), 4);
    w(s.memory, s.observe, 0x1346efu, s.gp[0], 4, native_single_spill(s.fp.st(0), s.fp.status)); s.fp.pop();
    w(s.memory, s.observe, 0x1346f1u, s.gp[4], 4, s.reg(2, 4, 0));
    s.fp.push(static_cast<long double>(si(r(s.memory, s.gp[4], 4)))); s.fp.status &= ~0x200u;
    if (s.flags.sf != s.flags.of) s.fp.st(0) = add(s.fp.st(0), ext(f(r(s.memory, 0x46a0c8u, 4))));
    s.fp.st(0) = mul(s.fp.st(0), ext(f(r(s.memory, 0x46a0c4u, 4))));
    s.set(1, s.flags.logic(s.reg(1, 4, 0) & 0xffu, 4), 4, 0);
    s.flags.logic(s.reg(1, 4, 0), 4);
    w(s.memory, s.observe, 0x13470du, s.gp[4], 4, s.reg(1, 4, 0));
    w(s.memory, s.observe, 0x134710u, 4u + s.gp[0], 4, native_single_spill(s.fp.st(0), s.fp.status)); s.fp.pop();
    s.fp.push(static_cast<long double>(si(r(s.memory, s.gp[4], 4)))); s.fp.status &= ~0x200u;
    if (s.flags.sf != s.flags.of) s.fp.st(0) = add(s.fp.st(0), ext(f(r(s.memory, 0x46a0c8u, 4))));
    s.fp.st(0) = mul(s.fp.st(0), ext(f(r(s.memory, 0x46a0c4u, 4))));
    w(s.memory, s.observe, 0x134724u, 8u + s.gp[0], 4, native_single_spill(s.fp.st(0), s.fp.status)); s.fp.pop();
    s.set(1, s.pop(), 4, 0);
    s.pop();
}

void ref_1349e0(WState &s) {
    s.set(4, s.flags.minus(s.reg(4, 4, 0), 8u, 4), 4, 0);
    s.xmm[0] = _mm_set_ss(f(r(s.memory, 0x46a148u, 4)));
    w(s.memory, s.observe, 0x1349ebu, 4u + s.gp[4], 4, u(_mm_cvtss_f32(s.xmm[0])));
    w(s.memory, s.observe, 0x1349f1u, s.gp[4], 4, 0u);
    s.set(2, r(s.memory, 0xcu + s.gp[4], 4), 4, 0);
    s.fp.push(ext(f(r(s.memory, s.gp[2], 4)))); s.fp.status &= ~0x200u;
    s.fp.push(ext(f(r(s.memory, 4u + s.gp[2], 4)))); s.fp.status &= ~0x200u;
    s.fp.push(ext(f(r(s.memory, 8u + s.gp[2], 4)))); s.fp.status &= ~0x200u;
    s.fp.push(ext(f(r(s.memory, 4u + s.gp[4], 4)))); s.fp.status &= ~0x200u;
    s.fp.st(3) = mul(s.fp.st(3), s.fp.st(0));
    s.fp.st(2) = mul(s.fp.st(2), s.fp.st(0));
    s.fp.st(1) = mul(s.fp.st(1), s.fp.st(0)); s.fp.pop();
    w(s.memory, s.observe, 0x134a0eu, s.gp[4], 4, integer_spill(s.fp.st(0), s.fp.status)); s.fp.pop();
    w(s.memory, s.observe, 0x134a11u, s.gp[4], 4, s.flags.logic(r(s.memory, s.gp[4], 4) & 0xffu, 4));
    s.set(2, r(s.memory, s.gp[4], 4), 4, 0);
    w(s.memory, s.observe, 0x134a1bu, s.gp[4], 4, integer_spill(s.fp.st(0), s.fp.status)); s.fp.pop();
    w(s.memory, s.observe, 0x134a1eu, s.gp[4], 4, s.flags.logic(r(s.memory, s.gp[4], 4) & 0xffu, 4));
    w(s.memory, s.observe, 0x134a25u, s.gp[4], 4, s.flags.shift(r(s.memory, s.gp[4], 4), 8u, 4));
    s.set(2, s.flags.logic(s.reg(2, 4, 0) | r(s.memory, s.gp[4], 4), 4), 4, 0);
    w(s.memory, s.observe, 0x134a2cu, s.gp[4], 4, integer_spill(s.fp.st(0), s.fp.status)); s.fp.pop();
    w(s.memory, s.observe, 0x134a2fu, s.gp[4], 4, s.flags.logic(r(s.memory, s.gp[4], 4) & 0xffu, 4));
    w(s.memory, s.observe, 0x134a36u, s.gp[4], 4, s.flags.shift(r(s.memory, s.gp[4], 4), 0x10u, 4));
    s.set(2, s.flags.logic(s.reg(2, 4, 0) | r(s.memory, s.gp[4], 4), 4), 4, 0);
    w(s.memory, s.observe, 0x134a3du, s.gp[4], 4, s.reg(2, 4, 0));
    s.set(0, r(s.memory, s.gp[4], 4), 4, 0);
    s.set(4, s.flags.plus(s.reg(4, 4, 0), 8u, 4), 4, 0);
    s.pop();
}

void ref_178920(WState &s) {
    s.set(2, r(s.memory, 4u + s.gp[4], 1), 1, 0);
    s.set(4, s.flags.minus(s.reg(4, 4, 0), 0x18u, 4), 4, 0);
    s.flags.logic(s.reg(2, 1, 0), 1);
    if (!s.flags.zf) {
        s.flags.logic(s.reg(0, 1, 0), 1);
        if (s.flags.zf) {
            w(s.memory, s.observe, 0x1789e3u, 0x50u + s.gp[6], 4, s.reg(1, 4, 0));
            s.set(4, s.flags.plus(s.reg(4, 4, 0), 0x18u, 4), 4, 0);
            if (s.services.instruction) s.services.instruction(0x1789e9u);
            s.pop(); s.gp[4] += 4u; return;
        }
        s.set(0, s.gp[4], 4, 0); s.push(0x17898au, 0x17898fu); ref_1346c0(s);
        s.set(0, 0xcu + s.gp[4], 4, 0); s.set(1, s.reg(7, 4, 0), 4, 0); s.push(0x178995u, 0x17899au); ref_1346c0(s);
        for (Word k = 0; k < 3u; ++k) {
            s.xmm[0] = _mm_mul_ss(_mm_set_ss(f(r(s.memory, k * 4u + s.gp[4], 4))), _mm_set_ss(f(r(s.memory, 0xcu + k * 4u + s.gp[4], 4))));
            if (k < 2u) w(s.memory, s.observe, 0x1789a5u, k * 4u + s.gp[4], 4, u(_mm_cvtss_f32(s.xmm[0])));
        }
        s.set(0, s.gp[4], 4, 0); s.push(0x1789cbu, s.reg(0, 4, 0));
        w(s.memory, s.observe, 0x1789ccu, 0xcu + s.gp[4], 4, u(_mm_cvtss_f32(s.xmm[0])));
        s.push(0x1789d2u, 0x1789d7u); ref_1349e0(s);
        s.set(4, s.flags.plus(s.reg(4, 4, 0), 4u, 4), 4, 0);
        w(s.memory, s.observe, 0x1789dau, 0x50u + s.gp[6], 4, s.reg(0, 4, 0));
        s.set(4, s.flags.plus(s.reg(4, 4, 0), 0x18u, 4), 4, 0);
        if (s.services.instruction) s.services.instruction(0x1789e0u);
        s.pop(); s.gp[4] += 4u; return;
    }
    s.flags.logic(s.reg(0, 1, 0), 1);
    if (!s.flags.zf) {
        s.set(0, s.gp[4], 4, 0); s.set(1, s.reg(7, 4, 0), 4, 0); s.push(0x178934u, 0x178939u); ref_1346c0(s);
        s.xmm[0] = _mm_set_ss(f(r(s.memory, 0x46a0ccu, 4)));
        s.xmm[1] = _mm_mul_ss(_mm_set_ss(f(r(s.memory, s.gp[4], 4))), s.xmm[0]);
        w(s.memory, s.observe, 0x17894au, s.gp[4], 4, u(_mm_cvtss_f32(s.xmm[1])));
        s.xmm[1] = _mm_mul_ss(_mm_set_ss(f(r(s.memory, 4u + s.gp[4], 4))), s.xmm[0]);
        w(s.memory, s.observe, 0x178959u, 4u + s.gp[4], 4, u(_mm_cvtss_f32(s.xmm[1])));
        s.xmm[1] = _mm_mul_ss(_mm_set_ss(f(r(s.memory, 8u + s.gp[4], 4))), s.xmm[0]);
        s.set(1, s.reg(0, 4, 0), 4, 0); s.push(0x17896bu, s.reg(1, 4, 0));
        w(s.memory, s.observe, 0x17896cu, 0xcu + s.gp[4], 4, u(_mm_cvtss_f32(s.xmm[1])));
        s.push(0x178972u, 0x178977u); ref_1349e0(s);
        s.set(4, s.flags.plus(s.reg(4, 4, 0), 4u, 4), 4, 0);
        w(s.memory, s.observe, 0x17897au, 0x50u + s.gp[6], 4, s.reg(0, 4, 0));
    }
    s.set(4, s.flags.plus(s.reg(4, 4, 0), 0x18u, 4), 4, 0);
    if (s.services.instruction) s.services.instruction(0x178980u);
    s.pop(); s.gp[4] += 4u;
}

void ref_178070(WState &s) {
    s.set(2, r(s.memory, 0x4f0414u, 4), 4, 0);
    s.push(0x178076u, s.reg(6, 4, 0));
    s.set(6, s.reg(1, 4, 0), 4, 0);
    s.set(0, r(s.memory, 0x10u + s.gp[6], 4), 4, 0);
    s.set(1, s.flags.shift(sext(s.reg(0, 2, 0), 2), 4u, 4), 4, 0);
    s.set(1, r(s.memory, s.gp[1] + s.gp[2], 4), 4, 0);
    if (s.gp[1] == 0x65666665u) {
        s.set(1, s.flags.product(r(s.memory, 0x14u + s.gp[6], 4), 0x38u), 4, 0);
        s.set(0, r(s.memory, 8u + s.flags.shift(s.flags.logic(s.reg(0, 4, 0) & 0xffffu, 4), 4u, 4) + s.gp[2], 4), 4, 0);
        s.set(2, r(s.memory, 0x18u + s.gp[0], 4), 4, 0);
        s.set(0, r(s.memory, 0xeu + s.gp[6], 2), 4, 0);
        s.set(6, r(s.memory, 0x34u + s.gp[2] + s.gp[1], 4), 4, 0);
        s.set(0, s.flags.plus(s.flags.product(s.reg(0, 4, 0), 0x38u), s.reg(6, 4, 0), 4), 4, 0);
    } else if (s.gp[1] == 0x62736474u) {
        s.set(2, r(s.memory, 8u + s.flags.shift(s.flags.logic(s.reg(0, 4, 0) & 0xffffu, 4), 4u, 4) + s.gp[2], 4), 4, 0);
        s.set(0, r(s.memory, 0xeu + s.gp[6], 2), 4, 0);
        s.set(1, r(s.memory, 0x18u + s.gp[2], 4), 4, 0);
        s.set(0, s.flags.plus(s.flags.product(s.reg(0, 4, 0), 0x38u), s.reg(1, 4, 0), 4), 4, 0);
    } else {
        s.set(0, s.flags.logic(0u, 4), 4, 0);
    }
    s.set(6, s.pop(), 4, 0);
    s.pop();
}

void ref_251f70(WState &s) {
    s.push(0x251f70u, s.reg(3, 4, 0));
    s.push(0x251f71u, s.reg(5, 4, 0));
    s.push(0x251f72u, s.reg(6, 4, 0));
    s.push(0x251f73u, s.reg(7, 4, 0));
    s.set(7, s.reg(0, 4, 0), 4, 0);
    s.set(6, r(s.memory, 4u + s.gp[7], 4), 4, 0);
    s.push(0x251f79u, 0x251f7eu); ref_178070(s);
    s.set(5, s.reg(0, 4, 0), 4, 0);
    s.set(0, r(s.memory, 0x18u + s.gp[4], 1), 1, 0);
    s.set(3, s.flags.logic(0u, 4), 4, 0);
    s.flags.minus(s.reg(6, 4, 0), 0xffffffffu, 4);
    w(s.memory, s.observe, 0x251f89u, 2u + s.gp[7], 1, s.reg(0, 1, 0));
    if (!s.flags.zf) {
        s.set(7, s.flags.logic(0u, 4), 4, 0);
        s.flags.minus(s.reg(3, 4, 0), r(s.memory, 0x30u + s.gp[5], 4), 4);
        if (s.flags.sf != s.flags.of) std::exit(2);
    }
    s.set(7, s.pop(), 4, 0); s.set(6, s.pop(), 4, 0); s.set(5, s.pop(), 4, 0); s.set(3, s.pop(), 4, 0);
    if (s.services.instruction) s.services.instruction(0x251fcau);
    s.pop(); s.gp[4] += 8u;
}

void ref_17d210(WState &s) {
    s.set(4, s.flags.minus(s.reg(4, 4, 0), 0x7cu, 4), 4, 0);
    s.set(1, r(s.memory, 0x4f0414u, 4), 4, 0);
    s.push(0x17d219u, s.reg(3, 4, 0));
    s.push(0x17d21au, s.reg(5, 4, 0));
    s.push(0x17d21bu, s.reg(7, 4, 0));
    s.set(7, r(s.memory, 0x8cu + s.gp[4], 4), 4, 0);
    s.set(3, s.flags.product(sext(r(s.memory, 0x5cu + s.gp[7], 2), 2), 0x38u), 4, 0);
    s.set(0, s.flags.shift(s.flags.logic(r(s.memory, 4u + s.gp[7], 4) & 0xffffu, 4), 4u, 4), 4, 0);
    s.set(2, r(s.memory, 8u + s.gp[0] + s.gp[1], 4), 4, 0);
    s.set(1, r(s.memory, 0x18u + s.gp[2], 4), 4, 0);
    s.set(0, r(s.memory, 0x18u + s.gp[3] + s.gp[1], 4), 4, 0);
    s.set(3, s.flags.plus(s.reg(3, 4, 0), s.reg(1, 4, 0), 4), 4, 0);
    s.set(5, s.flags.logic(0u, 4), 4, 0);
    s.flags.minus(s.reg(0, 4, 0), s.reg(5, 4, 0), 4);
    w(s.memory, s.observe, 0x17d246u, 0x24u + s.gp[4], 4, s.reg(2, 4, 0));
    w(s.memory, s.observe, 0x17d24au, 0x2cu + s.gp[4], 4, s.reg(3, 4, 0));
    w(s.memory, s.observe, 0x17d24eu, 0x20u + s.gp[4], 4, s.reg(5, 4, 0));
    if (s.flags.zf || (s.flags.sf != s.flags.of)) goto L17d70d;
    s.push(0x17d258u, s.reg(6, 4, 0));
    for (;;) {
        s.set(6, r(s.memory, 0x1cu + s.gp[3], 4), 4, 0);
        s.set(5, s.flags.product(s.reg(5, 4, 0), 0x38u), 4, 0);
        s.set(0, r(s.memory, 4u + s.gp[5] + s.gp[6], 2), 2, 0);
        s.set(5, s.flags.plus(s.reg(5, 4, 0), s.reg(6, 4, 0), 4), 4, 0);
        s.flags.logic(s.reg(0, 2, 0), 2);
        if (s.flags.sf != s.flags.of) goto next_part;
        s.set(6, r(s.memory, 0xcu + s.gp[2], 4), 4, 0);
        s.set(1, sext(s.reg(0, 2, 0), 2), 4, 0);
        s.flags.minus(s.reg(1, 4, 0), s.reg(6, 4, 0), 4);
        if (s.flags.sf == s.flags.of) goto next_part;
        s.flags.minus(r(s.memory, 0x10u + s.gp[5], 4), 0xffffffffu, 4);
        if (s.flags.zf) goto next_part;
        s.flags.minus(s.reg(0, 2, 0), 0xffffu, 2);
        if (s.flags.zf) goto next_part;
        s.set(2, s.flags.logic(s.flags.right(r(s.memory, 2u + s.gp[7], 1), 5u, 1, false) & 1u, 1), 1, 0);
        s.set(0, r(s.memory, 2u + s.gp[5], 2), 2, 0);
        w(s.memory, s.observe, 0x17d2a5u, 0x13u + s.gp[4], 1, s.reg(2, 1, 0));
        if (s.flags.zf) s.flags.minus(s.reg(0, 2, 0), 2u, 2);
        else s.flags.minus(s.reg(0, 2, 0), 1u, 2);
        s.set(0, !s.flags.zf, 1, 0);
        s.flags.logic(s.reg(0, 1, 0), 1);
        if (!s.flags.zf) std::exit(2);
    next_part:
        s.set(0, s.flags.increment(r(s.memory, 0x24u + s.gp[4], 4), 4, false), 4, 0);
        s.set(5, sext(s.reg(0, 2, 0), 2), 4, 0);
        w(s.memory, s.observe, 0x17d6ffu, 0x24u + s.gp[4], 4, s.reg(0, 4, 0));
        s.flags.minus(s.reg(5, 4, 0), r(s.memory, 0x18u + s.gp[3], 4), 4);
        if (s.flags.sf == s.flags.of) break;
        s.set(2, r(s.memory, 0x28u + s.gp[4], 4), 4, 0);
    }
    s.set(6, s.pop(), 4, 0);
L17d70d:
    s.set(7, s.pop(), 4, 0); s.set(5, s.pop(), 4, 0); s.set(3, s.pop(), 4, 0);
    s.set(4, s.flags.plus(s.reg(4, 4, 0), 0x7cu, 4), 4, 0);
    if (s.services.instruction) s.services.instruction(0x17d713u);
    s.pop(); s.gp[4] += 4u;
}

void ref_1617a0(WState &s) {
    s.set(0, r(s.memory, 0x4f3218u, 4), 4, 0);
    s.set(1, r(s.memory, 0xcu + s.gp[0], 1), 1, 0);
    s.set(4, s.flags.minus(s.reg(4, 4, 0), 0x10u, 4), 4, 0);
    s.flags.minus(s.reg(1, 1, 0), 4u, 1);
    if (!s.flags.zf) std::exit(2);
    s.set(4, s.flags.plus(s.reg(4, 4, 0), 0x10u, 4), 4, 0);
    if (s.services.instruction) s.services.instruction(0x1618a7u);
    s.pop();
}

void ref_1d3930(WState &s) {
    s.set(1, r(s.memory, 0x12u + s.gp[0], 2), 4, 0);
    s.set(2, r(s.memory, 0x32u + s.gp[0], 2), 4, 0);
    s.push(0x1d3938u, s.reg(3, 4, 0));
    s.set(3, r(s.memory, 0x47c1b4u, 1), 1, 0);
    s.push(0x1d393fu, s.reg(6, 4, 0));
    s.set(6, s.flags.logic(s.reg(6, 4, 0) | 0xffffffffu, 4), 4, 0);
    w(s.memory, s.observe, 0x1d398au, 0x6cu + s.gp[0], 1, s.flags.logic(r(s.memory, 0x6cu + s.gp[0], 1) & 0xdfu, 1));
    s.push(0x1d398eu, s.reg(7, 4, 0));
    s.set(7, r(s.memory, s.gp[0], 4), 4, 0);
    s.set(1, s.flags.logic(s.reg(1, 4, 0) & 0xfffffc7fu, 4), 4, 0);
    s.set(2, s.flags.logic(s.reg(2, 4, 0) | 0x380u, 4), 4, 0);
    s.flags.minus(s.reg(7, 4, 0), s.reg(6, 4, 0), 4);
    s.set(7, s.pop(), 4, 0);
    if (!s.flags.zf) {
        s.flags.minus(r(s.memory, 6u + s.gp[0], 2), s.reg(6, 2, 0), 2);
        if (!s.flags.zf) w(s.memory, s.observe, 0x1d39a8u, 0x12u + s.gp[0], 2, s.reg(1, 2, 0));
    }
    s.flags.minus(r(s.memory, 0x20u + s.gp[0], 4), s.reg(6, 4, 0), 4);
    if (!s.flags.zf) {
        s.flags.minus(r(s.memory, 0x26u + s.gp[0], 2), s.reg(6, 2, 0), 2);
        if (!s.flags.zf) w(s.memory, s.observe, 0x1d39b7u, 0x32u + s.gp[0], 2, s.reg(2, 2, 0));
    }
    s.set(6, s.pop(), 4, 0); s.set(3, s.pop(), 4, 0); s.pop();
}

void ref_1d39c0(WState &s) {
    s.push(0x1d39c0u, s.reg(1, 4, 0));
    s.push(0x1d39c1u, s.reg(3, 4, 0));
    s.push(0x1d39c2u, s.reg(5, 4, 0));
    s.push(0x1d39c3u, s.reg(7, 4, 0));
    s.set(5, s.flags.logic(0u, 4), 4, 0);
    w(s.memory, s.observe, 0x1d39c6u, 0xeu + s.gp[4], 1, 1u);
    s.set(7, s.reg(6, 4, 0), 4, 0);
    s.set(3, s.flags.logic(0xffffffffu, 4), 4, 0);
    for (;;) {
        s.flags.minus(s.reg(5, 4, 0), 3u, 4);
        if (s.flags.sf == s.flags.of) break;
        s.flags.minus(r(s.memory, s.gp[7], 4), s.reg(3, 4, 0), 4);
        if (!s.flags.zf) {
            s.flags.minus(r(s.memory, 6u + s.gp[7], 2), s.reg(3, 2, 0), 2);
            if (!s.flags.zf) {
                s.set(1, r(s.memory, 0x68u + s.gp[6], 4), 4, 0);
                s.set(0, s.flags.logic(0u, 1), 1, 0);
                s.flags.minus(s.reg(1, 4, 0), s.reg(3, 4, 0), 4);
                if (!s.flags.zf) {
                    s.flags.logic(r(s.memory, 0x6cu + s.gp[6], 1) & 1u, 1);
                    if (s.flags.zf) std::exit(2);
                    s.set(0, 1u, 1, 0);
                }
                w(s.memory, s.observe, 0x1d3a02u, 0xeu + s.gp[4], 1, s.flags.logic(r(s.memory, 0xeu + s.gp[4], 1) & s.reg(0, 1, 0), 1));
            }
        }
        s.set(0, r(s.memory, 0xeu + s.gp[4], 1), 1, 0);
        s.set(5, s.flags.increment(s.reg(5, 4, 0), 4, false), 4, 0);
        s.set(7, s.flags.plus(s.reg(7, 4, 0), 0x20u, 4), 4, 0);
        s.flags.logic(s.reg(0, 1, 0), 1);
        if (s.flags.zf) break;
    }
    s.xmm[1] = _mm_xor_ps(s.xmm[1], s.xmm[1]);
    s.set(0, s.reg(6, 4, 0), 4, 0);
    s.push(0x1d3ae0u, 0x1d3ae5u); ref_1d3930(s);
    s.set(0, r(s.memory, 0x47c1b4u, 1), 1, 0);
    s.flags.logic(s.reg(0, 1, 0), 1);
    if (!s.flags.zf) {
        s.set(0, r(s.memory, 0x20u + s.gp[6], 4), 4, 0);
        s.flags.minus(s.reg(0, 4, 0), s.reg(3, 4, 0), 4);
        if (!s.flags.zf) {
            s.flags.minus(r(s.memory, 0x26u + s.gp[6], 2), s.reg(3, 2, 0), 2);
            if (!s.flags.zf) std::exit(2);
        }
    }
    s.set(0, r(s.memory, 0xeu + s.gp[4], 1), 1, 0);
    s.set(7, s.pop(), 4, 0); s.set(5, s.pop(), 4, 0); s.set(3, s.pop(), 4, 0); s.set(1, s.pop(), 4, 0);
    if (s.services.instruction) s.services.instruction(0x1d3bc1u);
    s.pop(); s.gp[4] += 20u;
}

} // namespace

int main() {
    std::mt19937 rng(0x20261223u);
    int diff = 0, ref_tests = 0;

    // 1. 0x0cdcf0 (unit_seat_aim_fast)
    for (int t = 0; t < 150; ++t) {
        Harness hr, hd; hr.init_services(); hd.init_services();
        for (auto *h : {&hr, &hd}) {
            h->mount_page(stack, 0x2000u); h->mount_page(0x4ec000u); h->mount_page(0x4f0000u);
            h->mount_page(0x300000u, 0x4000u); h->mount_page(0x310000u, 0x2000u); h->mount_page(0x320000u, 0x2000u);
            h->put32(0x4ecbd0u, 0x300000u); h->put32(0x300044u, 0x300100u);
            h->put32(0x4f0414u, 0x320000u);
        }
        const Word idx = rng() & 0x3fu, pidx = (idx + 1u) & 0x3fu;
        const Word obj = 0x310100u, pobj = 0x310800u, ptag = 0x320400u, seats = 0x320800u;
        const int mode = t % 3;
        const Word sflags = 0x10u | (Word(rng()) & 0xffffffefu);
        for (auto *h : {&hr, &hd}) {
            h->put32(0x300100u + idx * 12u + 8u, obj);
            h->put32(0x300100u + pidx * 12u + 8u, pobj);
            h->put32(obj + 0x13cu, mode == 0 ? 0xffffffffu : 0x00010000u | pidx);
            h->put16(obj + 0x1fcu, mode == 1 ? 0xffffu : 2u);
            h->put32(obj + 0x14u, 0x00020000u | pidx);
            h->put32(pobj, 0x00010003u);
            h->put32(0x320000u + (3u << 4u) + 8u, ptag);
            h->put32(ptag + 0x1ccu, seats);
            h->put32(seats + 2u * 0xb0u, sflags); // bit 4 set!
        }
        const Word sp = stack + 0x1000u + (Word(rng()) & 0xfcu);
        const Word site = 0x245100u + Word(t), resume = site + 5u;
        Abi abi = make_abi(rng, sp); abi.gp[0] = (Word(rng()) & 0xffff0000u) | idx;
        hr.put32(sp, 0x310f00u); hd.put32(sp, 0x310f00u);
        hr.execution_depth = hd.execution_depth = (t % 2) + 1; hr.pc = hd.pc = site;
        WState sr(hr.bank, hr.empty_obs, hr.services, Image::TitleUpdate15); sr.load(abi); sr.push(site, resume); ref_cdcf0(sr);
        halo2::native_frame_unit_seat_aim_fast::Scope<Harness> sc(hd.owner(), hd.services, hd);
        WState sd(hd.bank, hd.empty_obs, hd.services, Image::TitleUpdate15); sd.load(abi);
        MockPort p{sd, sd.gp, sd.flags, &hd.pc, nullptr};
        if (!halo2::native_frame_unit_seat_aim_fast::transfer_port(p, site, resume)) { std::fprintf(stderr, "FAIL 0xcdcf0 declined\n"); return 1; }
        assert_equal_abi("0x0cdcf0", sr.save(), sd.save(), hr.pc, hd.pc,
                         dump_pages(hr.bank, {{stack, 0x2000u}}), dump_pages(hd.bank, {{stack, 0x2000u}}));
        ++diff;
    }

    // 2. 0x0ea8d0 (unit_action_timer_fast)
    for (int t = 0; t < 150; ++t) {
        Harness hr, hd; hr.init_services(); hd.init_services();
        for (auto *h : {&hr, &hd}) {
            h->mount_page(stack, 0x2000u); h->mount_page(0x4ec000u); h->mount_page(0x300000u, 0x2000u); h->mount_page(0x310000u, 0x2000u);
            h->put32(0x4ecbd0u, 0x300000u); h->put32(0x300044u, 0x300100u);
        }
        const Word idx = rng() & 0x3fu, obj = 0x310200u;
        const std::int16_t off16 = (t % 2) ? 0x400 : -0x80;
        const Word blk = obj + Word(std::int32_t(off16));
        const int mode = t % 4;
        std::uint8_t st = (mode == 0) ? 0u : (mode == 1 ? 1u : (mode == 2 ? 2u : 4u));
        std::uint8_t cnt = (mode == 1) ? 0u : (mode == 2 ? 3u : std::uint8_t(rng()));
        std::uint8_t lim = 10u;
        for (auto *h : {&hr, &hd}) {
            h->put32(0x300100u + idx * 12u + 8u, obj);
            h->put16(obj + 0x346u, std::uint16_t(off16));
            h->put8(blk + 0xcu, st); h->put8(blk + 0xeu, cnt); h->put8(blk + 0xfu, lim);
        }
        const Word sp = stack + 0x1000u + (Word(rng()) & 0xfcu), site = 0x100000u + Word(t), resume = site + 5u;
        Abi abi = make_abi(rng, sp);
        hr.put32(sp, 0x00010000u | idx); hd.put32(sp, 0x00010000u | idx);
        hr.execution_depth = hd.execution_depth = (t % 2) + 1; hr.pc = hd.pc = site;
        WState sr(hr.bank, hr.empty_obs, hr.services, Image::TitleUpdate15); sr.load(abi); sr.push(site, resume); ref_ea8d0(sr);
        halo2::native_frame_unit_action_timer_fast::Scope<Harness> sc(hd.owner(), hd.services, hd);
        WState sd(hd.bank, hd.empty_obs, hd.services, Image::TitleUpdate15); sd.load(abi);
        MockPort p{sd, sd.gp, sd.flags, &hd.pc, nullptr};
        if (!halo2::native_frame_unit_action_timer_fast::transfer_port(p, site, resume)) { std::fprintf(stderr, "FAIL 0xea8d0 declined\n"); return 1; }
        assert_equal_abi("0x0ea8d0", sr.save(), sd.save(), hr.pc, hd.pc,
                         dump_pages(hr.bank, {{stack, 0x2000u}, {0x310000u, 0x2000u}}),
                         dump_pages(hd.bank, {{stack, 0x2000u}, {0x310000u, 0x2000u}}));
        ++diff;
    }

    // 3. 0x1e1390 (ik_chain_fast)
    for (int t = 0; t < 150; ++t) {
        Harness hr, hd; hr.init_services(); hd.init_services();
        for (auto *h : {&hr, &hd}) {
            h->mount_page(stack, 0x2000u); h->mount_page(0x4f0000u); h->mount_page(0x300000u, 0x4000u);
            h->put32(0x4f0414u, 0x300000u);
            h->put32(0x300000u + (5u << 4u) + 8u, 0x301000u);
            h->put32(0x30104cu, 0x302000u);
        }
        const Word node = rng() % 8u;
        const std::uint16_t par = (t % 2 == 0) ? 0xffffu : std::uint16_t((node + 1u) % 8u);
        for (auto *h : {&hr, &hd}) {
            h->put16(0x302000u + node * 0x60u + 4u, par);
            if (par != 0xffffu) h->put16(0x302000u + par * 0x60u + 4u, 0xffffu);
        }
        const Word sp = stack + 0x1000u + (Word(rng()) & 0xfcu), site = 0x110000u + Word(t), resume = site + 5u;
        Abi abi = make_abi(rng, sp); abi.gp[0] = 0x00010005u; abi.gp[6] = node;
        hr.execution_depth = hd.execution_depth = (t % 2) + 1; hr.pc = hd.pc = site;
        WState sr(hr.bank, hr.empty_obs, hr.services, Image::TitleUpdate15); sr.load(abi); sr.push(site, resume); ref_1e1390(sr);
        halo2::native_frame_ik_chain_fast::Scope<Harness> sc(hd.owner(), hd.services, hd);
        WState sd(hd.bank, hd.empty_obs, hd.services, Image::TitleUpdate15); sd.load(abi);
        MockPort p{sd, sd.gp, sd.flags, &hd.pc, nullptr};
        if (!halo2::native_frame_ik_chain_fast::transfer_port(p, site, resume)) { std::fprintf(stderr, "FAIL 0x1e1390 declined\n"); return 1; }
        assert_equal_abi("0x1e1390", sr.save(), sd.save(), hr.pc, hd.pc,
                         dump_pages(hr.bank, {{stack, 0x2000u}}), dump_pages(hd.bank, {{stack, 0x2000u}}));
        ++diff;
    }

    // 4. 0x1da750 (phantom_force_fast)
    for (int t = 0; t < 100; ++t) {
        Harness hr, hd; hr.init_services(); hd.init_services();
        for (auto *h : {&hr, &hd}) { h->mount_page(stack, 0x2000u); h->mount_page(0x300000u); }
        const Word comp = 0x300100u;
        const Word flg = Word(rng()) & ~0x104000u;
        for (auto *h : {&hr, &hd}) h->put32(comp + 4u, flg);
        const Word sp = stack + 0x1000u + (Word(rng()) & 0xfcu), site = 0x120000u + Word(t), resume = site + 5u;
        hr.put32(sp, comp); hd.put32(sp, comp);
        Abi abi = make_abi(rng, sp);
        hr.execution_depth = hd.execution_depth = (t % 2) + 1; hr.pc = hd.pc = site;
        WState sr(hr.bank, hr.empty_obs, hr.services, Image::TitleUpdate15); sr.load(abi); sr.push(site, resume); ref_1da750(sr);
        halo2::native_frame_phantom_force_fast::Scope<Harness> sc(hd.owner(), hd.services, hd);
        WState sd(hd.bank, hd.empty_obs, hd.services, Image::TitleUpdate15); sd.load(abi);
        MockPort p{sd, sd.gp, sd.flags, &hd.pc, nullptr};
        if (!halo2::native_frame_phantom_force_fast::transfer_port(p, site, resume)) { std::fprintf(stderr, "FAIL 0x1da750 declined\n"); return 1; }
        assert_equal_abi("0x1da750", sr.save(), sd.save(), hr.pc, hd.pc,
                         dump_pages(hr.bank, {{stack, 0x2000u}}), dump_pages(hd.bank, {{stack, 0x2000u}}));
        ++diff;
    }

    // 5. 0x1fa0b0 (contact_point_store)
    for (int t = 0; t < 150; ++t) {
        Harness hr, hd; hr.init_services(); hd.init_services();
        const std::uint16_t dmat = std::uint16_t(rng());
        for (auto *h : {&hr, &hd}) {
            h->mount_page(stack, 0x2000u); h->mount_page(0x52b000u); h->mount_page(0x55d000u);
            h->mount_page(0x300000u, 0x4000u); h->mount_page(0x310000u, 0x2000u);
            h->put32(0x52be5cu, 0x300000u); h->put32(0x300044u, 0x300100u);
            h->put16(0x55d728u, dmat);
        }
        const Word cidx = rng() & 0xfu, bidx = (t % 2) ? 0xffffffffu : (rng() & 7u);
        const Word comp = 0x300100u + cidx * 0xa0u, barr = 0x302000u, vec = 0x310100u, out = 0x310400u;
        const Word v0 = rng(), v1 = rng(), v2 = rng();
        const std::uint16_t mat = std::uint16_t(rng());
        for (auto *h : {&hr, &hd}) {
            h->put32(comp + 0x88u, barr);
            if (bidx != 0xffffffffu) h->put16(barr + bidx * 72u + 0x12u, mat);
            h->put32(vec, v0); h->put32(vec + 4u, v1); h->put32(vec + 8u, v2);
        }
        const Word sp = stack + 0x1000u + (Word(rng()) & 0xfcu), site = 0x130000u + Word(t), resume = site + 5u;
        Abi abi = make_abi(rng, sp); abi.gp[0] = 0x00020000u | cidx; abi.gp[1] = vec; abi.gp[2] = bidx; abi.gp[6] = out;
        hr.execution_depth = hd.execution_depth = (t % 2) + 1; hr.pc = hd.pc = site;
        WState sr(hr.bank, hr.empty_obs, hr.services, Image::TitleUpdate15); sr.load(abi); sr.push(site, resume); ref_1fa0b0(sr);
        halo2::native_frame_contact_point_store::Scope<Harness> sc(hd.owner(), hd.services, hd);
        WState sd(hd.bank, hd.empty_obs, hd.services, Image::TitleUpdate15); sd.load(abi);
        MockPort p{sd, sd.gp, sd.flags, &hd.pc, nullptr};
        if (!halo2::native_frame_contact_point_store::transfer_port(p, site, resume)) { std::fprintf(stderr, "FAIL 0x1fa0b0 declined\n"); return 1; }
        assert_equal_abi("0x1fa0b0", sr.save(), sd.save(), hr.pc, hd.pc,
                         dump_pages(hr.bank, {{stack, 0x2000u}, {0x310000u, 0x2000u}}),
                         dump_pages(hd.bank, {{stack, 0x2000u}, {0x310000u, 0x2000u}}));
        ++diff;
    }

    // 6. 0x047860 (receiver_request)
    for (int t = 0; t < 150; ++t) {
        Harness hr, hd; hr.init_services(); hd.init_services();
        for (auto *h : {&hr, &hd}) {
            h->mount_page(stack, 0x2000u); h->mount_page(0x4c2000u); h->mount_page(0x491000u);
            h->mount_page(0x56e000u); h->mount_page(0x300000u, 0x4000u); h->mount_page(0x310000u);
        }
        const int mode = t % 3;
        const Word cnt = (mode == 2) ? 0x400u : (rng() % 20u);
        const Word edi = (mode == 0) ? 0u : (1u + (rng() & 0xffu));
        std::uniform_real_distribution<float> fd(-10.0f, 10.0f);
        float p0 = fd(rng), p1 = fd(rng), p2 = fd(rng), c0 = fd(rng), c1 = fd(rng), c2 = fd(rng), f0 = fd(rng), f1 = fd(rng), f2 = fd(rng);
        for (auto *h : {&hr, &hd}) {
            h->put32(0x4c2aa0u, cnt); h->put32(0x4c2aa8u, 0x300000u); h->put8(0x4c2ab1u, std::uint8_t(t & 1));
            h->put8(0x56e198u, std::uint8_t((t >> 1) & 1));
            h->putf(0x310100u, p0); h->putf(0x310104u, p1); h->putf(0x310108u, p2);
            h->putf(0x491e38u, c0); h->putf(0x491e3cu, c1); h->putf(0x491e40u, c2);
            h->putf(0x491e44u, f0); h->putf(0x491e48u, f1); h->putf(0x491e4cu, f2);
        }
        const Word sp = stack + 0x1000u + (Word(rng()) & 0xfcu), site = 0x140000u + Word(t), resume = site + 5u;
        const Word a0 = rng(), a1 = rng();
        hr.put32(sp, a0); hr.put32(sp + 4u, a1); hd.put32(sp, a0); hd.put32(sp + 4u, a1);
        Abi abi = make_abi(rng, sp); abi.gp[6] = 0x310100u; abi.gp[7] = edi;
        hr.execution_depth = hd.execution_depth = (t % 2) + 1; hr.pc = hd.pc = site;
        WState sr(hr.bank, hr.empty_obs, hr.services, Image::TitleUpdate15); sr.load(abi); sr.push(site, resume); ref_47860(sr);
        halo2::native_frame_receiver_request::Scope<Harness> sc(hd.owner(), hd.services, hd);
        WState sd(hd.bank, hd.empty_obs, hd.services, Image::TitleUpdate15); sd.load(abi);
        MockPort p{sd, sd.gp, sd.flags, &hd.pc, nullptr};
        if (!halo2::native_frame_receiver_request::transfer_port(p, site, resume)) { std::fprintf(stderr, "FAIL 0x47860 declined\n"); return 1; }
        assert_equal_abi("0x047860", sr.save(), sd.save(), hr.pc, hd.pc,
                         dump_pages(hr.bank, {{stack, 0x2000u}, {0x300000u, 0x4000u}, {0x4c2000u, 0x1000u}, {0x56e000u, 0x1000u}}),
                         dump_pages(hd.bank, {{stack, 0x2000u}, {0x300000u, 0x4000u}, {0x4c2000u, 0x1000u}, {0x56e000u, 0x1000u}}));
        ++diff;
    }

    // 7. 0x0cc1e0 (unit_weapon_action_fast)
    for (int t = 0; t < 150; ++t) {
        Harness hr, hd; hr.init_services(); hd.init_services();
        for (auto *h : {&hr, &hd}) {
            h->mount_page(stack, 0x2000u); h->mount_page(0x4ec000u); h->mount_page(0x0cc000u);
            h->mount_page(0x300000u, 0x2000u); h->mount_page(0x310000u);
            h->put32(0x4ecbd0u, 0x300000u); h->put32(0x300044u, 0x300100u);
            for (Word k = 0; k < 8u; ++k) { h->put32(0xcc30cu + k * 4u, 0xcc303u); h->put32(0xcc32cu + k * 4u, 0xcc303u); }
        }
        const Word idx = rng() & 0x3fu, obj = 0x310100u;
        const int mode = t % 4;
        const Word action = (mode == 0) ? 0u : (mode == 2 ? 12u : 1u + (rng() & 7u));
        const Word weap = (mode == 1) ? 0x12345678u : 0xaaaabbbbu;
        for (auto *h : {&hr, &hd}) {
            h->put32(0x300100u + idx * 12u + 8u, obj);
            h->put8(obj + 0x212u, mode == 3 ? 0xffu : 0u);
            h->put8(obj + 0x213u, mode == 3 ? 1u : 0xffu);
            h->put32(obj + 0x218u, mode == 1 ? 0x99999999u : weap);
            h->put32(obj + 0x21cu, weap);
        }
        const Word sp = stack + 0x1000u + (Word(rng()) & 0xfcu), site = 0x150000u + Word(t), resume = site + 5u;
        for (auto *h : {&hr, &hd}) { h->put32(sp, 0x00010000u | idx); h->put32(sp + 4u, weap); h->put32(sp + 8u, action); }
        Abi abi = make_abi(rng, sp);
        hr.execution_depth = hd.execution_depth = (t % 2) + 1; hr.pc = hd.pc = site;
        WState sr(hr.bank, hr.empty_obs, hr.services, Image::TitleUpdate15); sr.load(abi); sr.push(site, resume); ref_cc1e0(sr);
        halo2::native_frame_unit_weapon_action_fast::Scope<Harness> sc(hd.owner(), hd.services, hd);
        WState sd(hd.bank, hd.empty_obs, hd.services, Image::TitleUpdate15); sd.load(abi);
        MockPort p{sd, sd.gp, sd.flags, &hd.pc, nullptr};
        if (!halo2::native_frame_unit_weapon_action_fast::transfer_port(p, site, resume)) { std::fprintf(stderr, "FAIL 0xcc1e0 declined\n"); return 1; }
        assert_equal_abi("0x0cc1e0", sr.save(), sd.save(), hr.pc, hd.pc,
                         dump_pages(hr.bank, {{stack, 0x2000u}}), dump_pages(hd.bank, {{stack, 0x2000u}}));
        ++diff;
    }

    // 8. 0x0f8850 (vehicle_ground_effect_fast)
    for (int t = 0; t < 150; ++t) {
        Harness hr, hd; hr.init_services(); hd.init_services();
        for (auto *h : {&hr, &hd}) {
            h->mount_page(stack, 0x2000u); h->mount_page(0x51d000u); h->mount_page(0x4ec000u);
            h->mount_page(0x4f0000u); h->mount_page(0x46a000u); h->mount_page(0x300000u, 0x4000u);
            h->put32(0x4ecbd0u, 0x300000u); h->put32(0x300044u, 0x300100u);
            h->put32(0x4f0414u, 0x301000u); h->putf(0x46a0e8u, 0.0001f);
        }
        const int mode = t % 3;
        const Word idx = rng() & 0x3fu, obj = 0x302000u, tdef = 0x303000u;
        for (auto *h : {&hr, &hd}) {
            h->put8(0x51daeeu, mode == 0 ? 0u : 1u);
            h->put32(0x300100u + idx * 12u + 8u, obj);
            h->put32(obj, 0x00010004u);
            h->put32(0x301000u + (4u << 4u) + 8u, tdef);
            h->put32(tdef + 0x2a0u, mode == 1 ? 0xffffffffu : 0x00010009u);
            h->putf(obj + 0x25cu, -0.5f);
        }
        const Word sp = stack + 0x1000u + (Word(rng()) & 0xfcu), site = 0x160000u + Word(t), resume = site + 5u;
        hr.put32(sp, 0x00010000u | idx); hd.put32(sp, 0x00010000u | idx);
        Abi abi = make_abi(rng, sp);
        hr.execution_depth = hd.execution_depth = (t % 2) + 1; hr.pc = hd.pc = site;
        WState sr(hr.bank, hr.empty_obs, hr.services, Image::TitleUpdate15); sr.load(abi); sr.push(site, resume); ref_f8850(sr);
        halo2::native_frame_vehicle_ground_effect_fast::Scope<Harness> sc(hd.owner(), hd.services, hd);
        WState sd(hd.bank, hd.empty_obs, hd.services, Image::TitleUpdate15); sd.load(abi);
        MockPort p{sd, sd.gp, sd.flags, &hd.pc, nullptr};
        if (!halo2::native_frame_vehicle_ground_effect_fast::transfer_port(p, site, resume)) { std::fprintf(stderr, "FAIL 0xf8850 declined\n"); return 1; }
        assert_equal_abi("0x0f8850", sr.save(), sd.save(), hr.pc, hd.pc,
                         dump_pages(hr.bank, {{stack, 0x2000u}}), dump_pages(hd.bank, {{stack, 0x2000u}}));
        ++diff;
    }

    // 9. 0x315990 (phantom_overlap_fast)
    for (int t = 0; t < 100; ++t) {
        Harness hr, hd; hr.init_services(); hd.init_services();
        for (auto *h : {&hr, &hd}) {
            h->mount_page(stack, 0x2000u); h->mount_page(0x300000u, 0x2000u);
            h->put32(0x300108u, 0x300400u); h->put32(0x3004ccu, 0x300800u);
            h->put32(0x300800u, 0xdeadbeefu ^ Word(t)); h->put32(0x3001c4u, 0u);
        }
        const Word sp = stack + 0x1000u + (Word(rng()) & 0xfcu), site = 0x170000u + Word(t), resume = site + 5u;
        Abi abi = make_abi(rng, sp); abi.gp[1] = 0x300100u;
        hr.execution_depth = hd.execution_depth = (t % 2) + 1; hr.pc = hd.pc = site;
        WState sr(hr.bank, hr.empty_obs, hr.services, Image::TitleUpdate15); sr.load(abi); sr.push(site, resume); ref_315990(sr);
        halo2::native_frame_phantom_overlap_fast::Scope<Harness> sc(hd.owner(), hd.services, hd);
        WState sd(hd.bank, hd.empty_obs, hd.services, Image::TitleUpdate15); sd.load(abi);
        MockPort p{sd, sd.gp, sd.flags, &hd.pc, nullptr};
        if (!halo2::native_frame_phantom_overlap_fast::transfer_port(p, site, resume)) { std::fprintf(stderr, "FAIL 0x315990 declined\n"); return 1; }
        assert_equal_abi("0x315990", sr.save(), sd.save(), hr.pc, hd.pc,
                         dump_pages(hr.bank, {{stack, 0x2000u}}), dump_pages(hd.bank, {{stack, 0x2000u}}));
        ++diff;
    }

    // 10. 0x31fb60 (broadphase_update_fast)
    for (int t = 0; t < 100; ++t) {
        Harness hr, hd; hr.init_services(); hd.init_services();
        for (auto *h : {&hr, &hd}) {
            h->mount_page(stack, 0x2000u); h->mount_page(0x62300000u); h->mount_page(0x300000u);
            h->put32(0x62300000u, 0x12345678u + Word(t)); h->put32(0x300108u, 0u);
        }
        const Word sp = stack + 0x1000u + (Word(rng()) & 0xfcu), site = 0x180000u + Word(t), resume = site + 5u;
        Abi abi = make_abi(rng, sp); abi.gp[1] = 0x300100u;
        hr.execution_depth = hd.execution_depth = (t % 2) + 1; hr.pc = hd.pc = site;
        WState sr(hr.bank, hr.empty_obs, hr.services, Image::TitleUpdate15); sr.load(abi); sr.push(site, resume); ref_31fb60(sr);
        halo2::native_frame_broadphase_update_fast::Scope<Harness> sc(hd.owner(), hd.services, hd);
        WState sd(hd.bank, hd.empty_obs, hd.services, Image::TitleUpdate15); sd.load(abi);
        MockPort p{sd, sd.gp, sd.flags, &hd.pc, nullptr};
        if (!halo2::native_frame_broadphase_update_fast::transfer_port(p, site, resume)) { std::fprintf(stderr, "FAIL 0x31fb60 declined\n"); return 1; }
        assert_equal_abi("0x31fb60", sr.save(), sd.save(), hr.pc, hd.pc,
                         dump_pages(hr.bank, {{stack, 0x2000u}, {0x62300000u, 0x1000u}}),
                         dump_pages(hd.bank, {{stack, 0x2000u}, {0x62300000u, 0x1000u}}));
        ++diff;
    }

    // 11. 0x03ddc0 (model_light_cache_fast)
    for (int t = 0; t < 150; ++t) {
        Harness hr, hd; hr.init_services(); hd.init_services();
        for (auto *h : {&hr, &hd}) {
            h->mount_page(stack, 0x2000u); h->mount_page(0x4ec000u); h->mount_page(0x515000u);
            h->mount_page(0x300000u, 0x4000u); h->mount_page(0x310000u, 0x4000u);
            h->put32(0x4ecbd0u, 0x300000u); h->put32(0x300044u, 0x300100u);
            h->put32(0x515f14u, 0x300080u); h->put32(0x3000c4u, 0x310000u);
        }
        const Word idx = rng() & 0x3fu, handle = (Word(rng()) & 0xffff0000u) | idx;
        const Word obj = 0x302000u, slot = rng() & 0x1fu, chandle = (Word(rng()) & 0xffff0000u) | slot;
        for (auto *h : {&hr, &hd}) {
            h->put32(0x300100u + idx * 12u + 8u, obj);
            h->put32(obj + 0xccu, chandle);
            h->put32(0x310000u + (slot << 8u) + 4u, handle);
        }
        const Word sp = stack + 0x1000u + (Word(rng()) & 0xfcu), site = 0x190000u + Word(t), resume = site + 5u;
        hr.put32(sp, handle); hd.put32(sp, handle);
        Abi abi = make_abi(rng, sp);
        hr.execution_depth = hd.execution_depth = (t % 2) + 1; hr.pc = hd.pc = site;
        WState sr(hr.bank, hr.empty_obs, hr.services, Image::TitleUpdate15); sr.load(abi); sr.push(site, resume); ref_3ddc0(sr);
        halo2::native_frame_model_light_cache_fast::Scope<Harness> sc(hd.owner(), hd.services, hd);
        WState sd(hd.bank, hd.empty_obs, hd.services, Image::TitleUpdate15); sd.load(abi);
        MockPort p{sd, sd.gp, sd.flags, &hd.pc, nullptr};
        if (!halo2::native_frame_model_light_cache_fast::transfer_port(p, site, resume)) { std::fprintf(stderr, "FAIL 0x3ddc0 declined\n"); return 1; }
        assert_equal_abi("0x03ddc0", sr.save(), sd.save(), hr.pc, hd.pc,
                         dump_pages(hr.bank, {{stack, 0x2000u}}), dump_pages(hd.bank, {{stack, 0x2000u}}));
        ++diff;
    }

    // 12. 0x178920 (effect_color_blend — all 4 branches, both transfer_port and transfer_abi!)
    for (int t = 0; t < 200; ++t) {
        Harness hr, hd; hr.init_services(); hd.init_services();
        for (auto *h : {&hr, &hd}) {
            h->mount_page(stack, 0x2000u); h->mount_page(0x46a000u); h->mount_page(0x300000u);
            h->putf(0x46a0c4u, 1.0f / 255.0f); h->putf(0x46a0c8u, 4294967296.0f);
            h->putf(0x46a0ccu, 0.5f); h->putf(0x46a148u, 255.0f);
        }
        const Word sp = stack + 0x1000u + (Word(rng()) & 0xfcu), site = 0x179f74u, resume = site + 5u;
        const std::uint8_t has_base = std::uint8_t(t & 1);
        const std::uint8_t blend_on = std::uint8_t((t >> 1) & 1);
        hr.put8(sp, has_base); hd.put8(sp, has_base);
        Abi abi = make_abi(rng, sp);
        abi.gp[0] = (abi.gp[0] & 0xffffff00u) | blend_on;
        abi.gp[1] = Word(rng()) & 0x00ffffffu;
        abi.gp[6] = 0x300100u;
        abi.gp[7] = Word(rng()) & 0x00ffffffu;
        hr.execution_depth = hd.execution_depth = (t % 2) + 1; hr.pc = hd.pc = site;
        WState sr(hr.bank, hr.empty_obs, hr.services, Image::TitleUpdate15); sr.load(abi); sr.push(site, resume); ref_178920(sr);
        halo2::native_frame_effect_color_blend::Scope<Harness> sc(hd.owner(), hd.services, hd);
        Abi dir_abi = abi;
        if (t % 2 == 0) {
            WState sd(hd.bank, hd.empty_obs, hd.services, Image::TitleUpdate15); sd.load(abi);
            MockPort p{sd, sd.gp, sd.flags, &hd.pc, nullptr};
            if (!halo2::native_frame_effect_color_blend::transfer_port(p, site, resume)) { std::fprintf(stderr, "FAIL 0x178920 port declined\n"); return 1; }
            dir_abi = sd.save();
        } else {
            dir_abi.gp[4] -= 4u; hd.put32(dir_abi.gp[4], resume);
            if (!halo2::native_frame_effect_color_blend::transfer_abi(hd.bank, dir_abi, hd.empty_obs, hd.services, site, resume)) {
                std::fprintf(stderr, "FAIL 0x178920 abi declined\n"); return 1;
            }
        }
        assert_equal_abi("0x178920", sr.save(), dir_abi, hr.pc, hd.pc,
                         dump_pages(hr.bank, {{stack, 0x2000u}, {0x300000u, 0x1000u}}),
                         dump_pages(hd.bank, {{stack, 0x2000u}, {0x300000u, 0x1000u}}));
        ++diff;
    }

    // 13. 0x251f70 (effect_system_update_fast — both transfer_port and transfer_abi)
    for (int t = 0; t < 150; ++t) {
        Harness hr, hd; hr.init_services(); hd.init_services();
        for (auto *h : {&hr, &hd}) {
            h->mount_page(stack, 0x2000u); h->mount_page(0x4f0000u); h->mount_page(0x300000u, 0x4000u);
            h->put32(0x4f0414u, 0x300000u);
        }
        const Word sys = 0x301000u, refp = 0x301200u, tdef = 0x301400u, evs = 0x301600u, parts = 0x302000u;
        const int kind = t % 3;
        const Word fourcc = (kind == 0) ? 0x65666665u : (kind == 1 ? 0x62736474u : 0x11223344u);
        const Word first_loc = (t % 2 == 0 || kind == 2) ? 0xffffffffu : 0x00010002u;
        const std::uint8_t flag_b = std::uint8_t(rng());
        for (auto *h : {&hr, &hd}) {
            h->put32(sys + 4u, first_loc);
            h->put32(refp + 0x10u, 0x00010002u);
            h->put32(refp + 0x14u, 1u);
            h->put16(refp + 0xeu, 2u);
            h->put32(0x300000u + (2u << 4u), fourcc);
            h->put32(0x300000u + (2u << 4u) + 8u, tdef);
            h->put32(tdef + 0x18u, kind == 0 ? evs : parts);
            h->put32(evs + 0x38u + 0x34u, parts);
            h->put32(parts + 2u * 0x38u + 0x30u, 0u); // count <= 0
        }
        const Word sp = stack + 0x1000u + (Word(rng()) & 0xfcu), site = 0x179fe1u, resume = site + 5u;
        for (auto *h : {&hr, &hd}) { h->put32(sp, 0x11223344u); h->put8(sp + 4u, flag_b); }
        Abi abi = make_abi(rng, sp); abi.gp[0] = sys; abi.gp[1] = refp;
        hr.execution_depth = hd.execution_depth = (t % 2) + 1; hr.pc = hd.pc = site;
        WState sr(hr.bank, hr.empty_obs, hr.services, Image::TitleUpdate15); sr.load(abi); sr.push(site, resume); ref_251f70(sr);
        halo2::native_frame_effect_system_update_fast::Scope<Harness> sc(hd.owner(), hd.services, hd);
        Abi dir_abi = abi;
        if (t % 2 == 0) {
            WState sd(hd.bank, hd.empty_obs, hd.services, Image::TitleUpdate15); sd.load(abi);
            MockPort p{sd, sd.gp, sd.flags, &hd.pc, nullptr};
            if (!halo2::native_frame_effect_system_update_fast::transfer_port(p, site, resume)) { std::fprintf(stderr, "FAIL 0x251f70 port declined\n"); return 1; }
            dir_abi = sd.save();
        } else {
            dir_abi.gp[4] -= 4u; hd.put32(dir_abi.gp[4], resume);
            if (!halo2::native_frame_effect_system_update_fast::transfer_abi(hd.bank, dir_abi, hd.empty_obs, hd.services, site, resume)) {
                std::fprintf(stderr, "FAIL 0x251f70 abi declined\n"); return 1;
            }
        }
        assert_equal_abi("0x251f70", sr.save(), dir_abi, hr.pc, hd.pc,
                         dump_pages(hr.bank, {{stack, 0x2000u}, {0x300000u, 0x4000u}}),
                         dump_pages(hd.bank, {{stack, 0x2000u}, {0x300000u, 0x4000u}}));
        ++diff;
    }

    // 14. 0x17d210 (effect_event_parts_fast — both transfer_port and transfer_abi)
    for (int t = 0; t < 150; ++t) {
        Harness hr, hd; hr.init_services(); hd.init_services();
        for (auto *h : {&hr, &hd}) {
            h->mount_page(stack, 0x2000u); h->mount_page(0x4f0000u); h->mount_page(0x300000u, 0x4000u);
            h->put32(0x4f0414u, 0x300000u);
        }
        const Word eff = 0x301000u, tdef = 0x301200u, evs = 0x301400u, parts = 0x302000u;
        const int cnt = (t % 3 == 0) ? 0 : (1 + (t % 4));
        const std::uint8_t f2 = (t % 2) ? 0x20u : 0x00u;
        for (auto *h : {&hr, &hd}) {
            h->put8(eff + 2u, f2);
            h->put32(eff + 4u, 0x00010003u);
            h->put16(eff + 0x5cu, 1u);
            h->put32(0x300000u + (3u << 4u) + 8u, tdef);
            h->put32(tdef + 0xcu, 4u);
            h->put32(tdef + 0x18u, evs);
            h->put32(evs + 0x38u + 0x18u, Word(cnt));
            h->put32(evs + 0x38u + 0x1cu, parts);
            for (int i = 0; i < cnt; ++i) {
                const Word pt = parts + Word(i) * 0x38u;
                const int skip_kind = (t + i) % 4;
                if (skip_kind == 0) { h->put16(pt + 4u, 0xffffu); }
                else if (skip_kind == 1) { h->put16(pt + 4u, 5u); }
                else if (skip_kind == 2) { h->put16(pt + 4u, 1u); h->put32(pt + 0x10u, 0xffffffffu); }
                else { h->put16(pt + 4u, 2u); h->put32(pt + 0x10u, 0x00010001u); h->put16(pt + 2u, (f2 & 0x20u) ? 1u : 2u); }
            }
        }
        const Word sp = stack + 0x1000u + (Word(rng()) & 0xfcu), site = 0x17c2d6u, resume = site + 5u;
        hr.put32(sp, eff); hd.put32(sp, eff);
        Abi abi = make_abi(rng, sp);
        hr.execution_depth = hd.execution_depth = (t % 2) + 1; hr.pc = hd.pc = site;
        WState sr(hr.bank, hr.empty_obs, hr.services, Image::TitleUpdate15); sr.load(abi); sr.push(site, resume); ref_17d210(sr);
        halo2::native_frame_effect_event_parts_fast::Scope<Harness> sc(hd.owner(), hd.services, hd);
        Abi dir_abi = abi;
        if (t % 2 == 0) {
            WState sd(hd.bank, hd.empty_obs, hd.services, Image::TitleUpdate15); sd.load(abi);
            MockPort p{sd, sd.gp, sd.flags, &hd.pc, nullptr};
            if (!halo2::native_frame_effect_event_parts_fast::transfer_port(p, site, resume)) { std::fprintf(stderr, "FAIL 0x17d210 port declined\n"); return 1; }
            dir_abi = sd.save();
        } else {
            dir_abi.gp[4] -= 4u; hd.put32(dir_abi.gp[4], resume);
            if (!halo2::native_frame_effect_event_parts_fast::transfer_abi(hd.bank, dir_abi, hd.empty_obs, hd.services, site, resume)) {
                std::fprintf(stderr, "FAIL 0x17d210 abi declined\n"); return 1;
            }
        }
        assert_equal_abi("0x17d210", sr.save(), dir_abi, hr.pc, hd.pc,
                         dump_pages(hr.bank, {{stack, 0x2000u}}), dump_pages(hd.bank, {{stack, 0x2000u}}));
        ++diff;
    }

    // 15. 0x1617a0 (mp_player_flags_fast)
    for (int t = 0; t < 100; ++t) {
        Harness hr, hd; hr.init_services(); hd.init_services();
        for (auto *h : {&hr, &hd}) {
            h->mount_page(stack, 0x2000u); h->mount_page(0x4f3000u); h->mount_page(0x300000u);
            h->put32(0x4f3218u, 0x300100u); h->put8(0x30010cu, 4u);
        }
        const Word sp = stack + 0x1000u + (Word(rng()) & 0xfcu), site = 0x15ebffu, resume = site + 5u;
        Abi abi = make_abi(rng, sp);
        hr.execution_depth = hd.execution_depth = (t % 2) + 1; hr.pc = hd.pc = site;
        WState sr(hr.bank, hr.empty_obs, hr.services, Image::TitleUpdate15); sr.load(abi); sr.push(site, resume); ref_1617a0(sr);
        halo2::native_frame_mp_player_flags_fast::Scope<Harness> sc(hd.owner(), hd.services, hd);
        WState sd(hd.bank, hd.empty_obs, hd.services, Image::TitleUpdate15); sd.load(abi);
        MockPort p{sd, sd.gp, sd.flags, &hd.pc, nullptr};
        if (!halo2::native_frame_mp_player_flags_fast::transfer_port(p, site, resume)) { std::fprintf(stderr, "FAIL 0x1617a0 declined\n"); return 1; }
        assert_equal_abi("0x1617a0", sr.save(), sd.save(), hr.pc, hd.pc,
                         dump_pages(hr.bank, {{stack, 0x2000u}}), dump_pages(hd.bank, {{stack, 0x2000u}}));
        ++diff;
    }

    // 16. 0x1d39c0 (anim_channel_update_fast)
    for (int t = 0; t < 150; ++t) {
        Harness hr, hd; hr.init_services(); hd.init_services();
        for (auto *h : {&hr, &hd}) {
            h->mount_page(stack, 0x2000u); h->mount_page(0x47c000u); h->mount_page(0x300000u);
        }
        const Word obj = 0x300200u;
        const std::uint8_t g47 = (t % 3 == 0) ? 0u : 1u;
        const Word h68 = (t % 4 == 0) ? 0xffffffffu : 0x00010002u;
        const std::uint8_t f6c = 0x21u | (std::uint8_t(rng()) & 0xfeu);
        const std::uint16_t w12 = std::uint16_t(rng()), w32 = std::uint16_t(rng());
        for (auto *h : {&hr, &hd}) {
            h->put8(0x47c1b4u, g47);
            h->put32(obj + 0x68u, h68);
            h->put8(obj + 0x6cu, f6c);
            h->put16(obj + 0x12u, w12);
            h->put16(obj + 0x32u, w32);
            h->put32(obj + 0x00u, (t % 2) ? 0x00010001u : 0xffffffffu);
            h->put16(obj + 0x06u, (t % 2) ? 1u : 0xffffu);
            h->put32(obj + 0x20u, g47 ? 0xffffffffu : 0x00010002u);
            h->put16(obj + 0x26u, g47 ? 0xffffu : 2u);
            h->put32(obj + 0x40u, 0xffffffffu);
            h->put16(obj + 0x46u, 0xffffu);
            h->put8(obj + 0x51u, 0u);
        }
        const Word sp = stack + 0x1000u + (Word(rng()) & 0xfcu), site = 0x1d4000u + Word(t), resume = site + 5u;
        Abi abi = make_abi(rng, sp); abi.gp[6] = obj;
        hr.execution_depth = hd.execution_depth = (t % 2) + 1; hr.pc = hd.pc = site;
        WState sr(hr.bank, hr.empty_obs, hr.services, Image::TitleUpdate15); sr.load(abi); sr.push(site, resume); ref_1d39c0(sr);
        halo2::native_frame_anim_channel_update_fast::Scope<Harness> sc(hd.owner(), hd.services, hd);
        WState sd(hd.bank, hd.empty_obs, hd.services, Image::TitleUpdate15); sd.load(abi);
        MockPort p{sd, sd.gp, sd.flags, &hd.pc, nullptr};
        if (!halo2::native_frame_anim_channel_update_fast::transfer_port(p, site, resume)) { std::fprintf(stderr, "FAIL 0x1d39c0 declined\n"); return 1; }
        assert_equal_abi("0x1d39c0", sr.save(), sd.save(), hr.pc, hd.pc,
                         dump_pages(hr.bank, {{stack, 0x2000u}, {0x300000u, 0x1000u}}),
                         dump_pages(hd.bank, {{stack, 0x2000u}, {0x300000u, 0x1000u}}));
        ++diff;
    }

    // Refusal tests (verify zero mutation on declined calls)
    // R1: 0x0ea8d0 state == 3 busy refusal
    {
        Harness h; h.init_services();
        h.mount_page(stack, 0x2000u); h.mount_page(0x4ec000u); h.mount_page(0x300000u, 0x2000u); h.mount_page(0x310000u, 0x2000u);
        h.put32(0x4ecbd0u, 0x300000u); h.put32(0x300044u, 0x300100u);
        h.put32(0x300108u, 0x310200u); h.put16(0x310546u, 0x100u);
        h.put8(0x31030cu, 3u); h.put8(0x31030eu, 5u);
        const Word sp = stack + 0x1000u; h.put32(sp, 0u);
        Abi abi = make_abi(rng, sp); h.pc = 0x200000u;
        const auto mem0 = dump_pages(h.bank, {{stack, 0x2000u}, {0x310000u, 0x2000u}});
        halo2::native_frame_unit_action_timer_fast::Scope<Harness> sc(h.owner(), h.services, h);
        WState s(h.bank, h.empty_obs, h.services, Image::TitleUpdate15); s.load(abi);
        MockPort p{s, s.gp, s.flags, &h.pc, nullptr};
        if (halo2::native_frame_unit_action_timer_fast::transfer_port(p, 0x200000u, 0x200005u)) { std::fprintf(stderr, "FAIL R1\n"); return 1; }
        assert_equal_abi("R1", abi, s.save(), 0x200000u, h.pc, mem0, dump_pages(h.bank, {{stack, 0x2000u}, {0x310000u, 0x2000u}}));
        ++ref_tests;
    }
    // R2: 0x1da750 active phantom flags refusal
    {
        Harness h; h.init_services(); h.mount_page(stack, 0x2000u); h.mount_page(0x300000u);
        h.put32(0x300104u, 0x00100000u); h.put32(stack + 0x1000u, 0x300100u);
        Abi abi = make_abi(rng, stack + 0x1000u); h.pc = 0x200010u;
        const auto mem0 = dump_pages(h.bank, {{stack, 0x2000u}});
        halo2::native_frame_phantom_force_fast::Scope<Harness> sc(h.owner(), h.services, h);
        WState s(h.bank, h.empty_obs, h.services, Image::TitleUpdate15); s.load(abi);
        MockPort p{s, s.gp, s.flags, &h.pc, nullptr};
        if (halo2::native_frame_phantom_force_fast::transfer_port(p, 0x200010u, 0x200015u)) { std::fprintf(stderr, "FAIL R2\n"); return 1; }
        assert_equal_abi("R2", abi, s.save(), 0x200010u, h.pc, mem0, dump_pages(h.bank, {{stack, 0x2000u}}));
        ++ref_tests;
    }
    // R3: 0x315990 count > 0 refusal
    {
        Harness h; h.init_services(); h.mount_page(stack, 0x2000u); h.mount_page(0x300000u, 0x2000u);
        h.put32(0x300108u, 0x300400u); h.put32(0x3004ccu, 0x300800u); h.put32(0x3001c4u, 2u);
        Abi abi = make_abi(rng, stack + 0x1000u); abi.gp[1] = 0x300100u; h.pc = 0x200020u;
        const auto mem0 = dump_pages(h.bank, {{stack, 0x2000u}});
        halo2::native_frame_phantom_overlap_fast::Scope<Harness> sc(h.owner(), h.services, h);
        WState s(h.bank, h.empty_obs, h.services, Image::TitleUpdate15); s.load(abi);
        MockPort p{s, s.gp, s.flags, &h.pc, nullptr};
        if (halo2::native_frame_phantom_overlap_fast::transfer_port(p, 0x200020u, 0x200025u)) { std::fprintf(stderr, "FAIL R3\n"); return 1; }
        assert_equal_abi("R3", abi, s.save(), 0x200020u, h.pc, mem0, dump_pages(h.bank, {{stack, 0x2000u}}));
        ++ref_tests;
    }
    // R4: 0x31fb60 non-null world refusal
    {
        Harness h; h.init_services(); h.mount_page(stack, 0x2000u); h.mount_page(0x62300000u); h.mount_page(0x300000u);
        h.put32(0x300108u, 0x300800u);
        Abi abi = make_abi(rng, stack + 0x1000u); abi.gp[1] = 0x300100u; h.pc = 0x200030u;
        const auto mem0 = dump_pages(h.bank, {{stack, 0x2000u}, {0x62300000u, 0x1000u}});
        halo2::native_frame_broadphase_update_fast::Scope<Harness> sc(h.owner(), h.services, h);
        WState s(h.bank, h.empty_obs, h.services, Image::TitleUpdate15); s.load(abi);
        MockPort p{s, s.gp, s.flags, &h.pc, nullptr};
        if (halo2::native_frame_broadphase_update_fast::transfer_port(p, 0x200030u, 0x200035u)) { std::fprintf(stderr, "FAIL R4\n"); return 1; }
        assert_equal_abi("R4", abi, s.save(), 0x200030u, h.pc, mem0, dump_pages(h.bank, {{stack, 0x2000u}, {0x62300000u, 0x1000u}}));
        ++ref_tests;
    }
    // R5: 0x17d210 active part busy refusal (via transfer_abi)
    {
        Harness h; h.init_services(); h.mount_page(stack, 0x2000u); h.mount_page(0x4f0000u); h.mount_page(0x300000u, 0x4000u);
        h.put32(0x4f0414u, 0x300000u); h.put32(0x301004u, 0x00010003u); h.put16(0x30105cu, 0u);
        h.put32(0x300038u, 0x301200u); h.put32(0x30120cu, 4u); h.put32(0x301218u, 0x301400u);
        h.put32(0x301418u, 1u); h.put32(0x30141cu, 0x302000u);
        h.put16(0x302004u, 1u); h.put32(0x302010u, 0x00010001u); h.put16(0x302002u, 0u); // active!
        const Word sp = stack + 0x1000u; h.put32(sp, 0x301000u); h.put32(sp - 4u, 0x17c2dbu);
        Abi abi = make_abi(rng, sp - 4u); h.pc = 0x17c2d6u;
        const auto mem0 = dump_pages(h.bank, {{stack, 0x2000u}});
        halo2::native_frame_effect_event_parts_fast::Scope<Harness> sc(h.owner(), h.services, h);
        Abi copy = abi;
        if (halo2::native_frame_effect_event_parts_fast::transfer_abi(h.bank, copy, h.empty_obs, h.services, 0x17c2d6u, 0x17c2dbu)) {
            std::fprintf(stderr, "FAIL R5\n"); return 1;
        }
        assert_equal_abi("R5", abi, copy, 0x17c2d6u, h.pc, mem0, dump_pages(h.bank, {{stack, 0x2000u}}));
        ++ref_tests;
    }
    // R6: watching==true refusal
    {
        Harness h; h.init_services(); h.mount_page(stack, 0x2000u); h.mount_page(0x4f3000u); h.mount_page(0x300000u);
        h.put32(0x4f3218u, 0x300100u); h.put8(0x30010cu, 4u); h.watching = true;
        Abi abi = make_abi(rng, stack + 0x1000u); h.pc = 0x15ebffu;
        const auto mem0 = dump_pages(h.bank, {{stack, 0x2000u}});
        halo2::native_frame_mp_player_flags_fast::Scope<Harness> sc(h.owner(), h.services, h);
        WState s(h.bank, h.empty_obs, h.services, Image::TitleUpdate15); s.load(abi);
        MockPort p{s, s.gp, s.flags, &h.pc, nullptr};
        if (halo2::native_frame_mp_player_flags_fast::transfer_port(p, 0x15ebffu, 0x15ec04u)) { std::fprintf(stderr, "FAIL R6\n"); return 1; }
        assert_equal_abi("R6", abi, s.save(), 0x15ebffu, h.pc, mem0, dump_pages(h.bank, {{stack, 0x2000u}}));
        ++ref_tests;
    }

    std::printf("PASS wave16: %d differential, %d refusal\n", diff, ref_tests);
    return 0;
}
