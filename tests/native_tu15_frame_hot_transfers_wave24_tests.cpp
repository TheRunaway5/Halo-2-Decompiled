// Differential + refusal + sanitizer test suite for Wave 24 native frame direct transfers:
//   1.  native_frame_crt_ftol2                        (0x32cc0c, RET 0, site != 0x2a357d)
//   2.  native_frame_object_placement_data_init       (0x0b9960, RET 12)
//   3.  native_frame_object_sync_flag_by_handle       (0x0b1c30, RET 4)
//   4.  native_frame_vector3_normalize_with_fallback  (0x122b60, RET 0)
//   5.  native_frame_body_linear_velocity_get         (0x1d8c80, RET 0)
//   6.  native_frame_body_angular_velocity_get        (0x1d8d80, RET 0)
//   7.  native_frame_unit_ai_active_flag_get          (0x0e04b0, RET 0)
//   8.  native_frame_havok_property_find_2002         (0x1d75b0, RET 0)
//   9.  native_frame_strrchr_crt                      (0x32c0a0, RET 0)
//   10. native_frame_object_is_vehicle_tag            (0x213e40, RET 0)
//   11. native_frame_tls_havok_slot_set               (0x2dbc56, RET 4)
//   12. native_frame_player_spawn_ready_check         (0x160570, RET 0)
//   13. native_frame_anim_slot_triple_reset           (0x1d3350, RET 0)
//   14. native_frame_anim_channel_has_valid_state     (0x0b87b0, RET 0)
#include "gameplay/native_tu15_x87_helpers.hpp"
#include "physics/runtime/native_tu15_frame_crt_ftol2_scope.hpp"
#include "physics/runtime/native_tu15_frame_object_placement_data_init_scope.hpp"
#include "physics/runtime/native_tu15_frame_object_sync_flag_by_handle_scope.hpp"
#include "physics/runtime/native_tu15_frame_vector3_normalize_with_fallback_scope.hpp"
#include "physics/runtime/native_tu15_frame_body_linear_velocity_get_scope.hpp"
#include "physics/runtime/native_tu15_frame_body_angular_velocity_get_scope.hpp"
#include "physics/runtime/native_tu15_frame_unit_ai_active_flag_get_scope.hpp"
#include "physics/runtime/native_tu15_frame_havok_property_find_2002_scope.hpp"
#include "physics/runtime/native_tu15_frame_strrchr_crt_scope.hpp"
#include "physics/runtime/native_tu15_frame_object_is_vehicle_tag_scope.hpp"
#include "physics/runtime/native_tu15_frame_tls_havok_slot_set_scope.hpp"
#include "physics/runtime/native_tu15_frame_player_spawn_ready_check_scope.hpp"
#include "physics/runtime/native_tu15_frame_anim_slot_triple_reset_scope.hpp"
#include "physics/runtime/native_tu15_frame_anim_channel_has_valid_state_scope.hpp"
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
    void mount(Word base, std::size_t size, std::uint8_t fill = 0u) {
        std::vector<std::byte> buf(size, std::byte(fill));
        bank.mount(base, buf, Access::ReadWrite, "test");
    }
    void write32(Word addr, Word v) {
        std::array<std::byte, 4> b{};
        std::memcpy(b.data(), &v, 4u);
        bank.write(addr, b);
    }
    void write16(Word addr, std::uint16_t v) {
        std::array<std::byte, 2> b{};
        std::memcpy(b.data(), &v, 2u);
        bank.write(addr, b);
    }
    void write8(Word addr, std::uint8_t v) {
        std::array<std::byte, 1> b{std::byte(v)};
        bank.write(addr, b);
    }
    void writef(Word addr, float v) { write32(addr, std::bit_cast<Word>(v)); }
    std::vector<std::byte> read_bytes(Word addr, std::size_t n) const {
        std::vector<std::byte> out(n);
        bank.read(addr, out);
        return out;
    }
    WState make_state(const Abi &abi) {
        WState s{bank, empty_obs, services, Image::TitleUpdate15};
        s.load(abi);
        return s;
    }
};

struct Port {
    WState &s;
    std::array<Word, 8> gp;
    decltype(WState::flags) flags;
    Word *cursor;
    bool trace{false};
};

Port make_port(WState &s, Harness &h) {
    return Port{s, s.gp, s.flags, &h.pc, h.trace};
}

constexpr Word kFlagsMask = 0x8d5u;
constexpr Word kSite = 0x123450u;
constexpr Word kResume = 0x123455u;

bool abis_equal(const Abi &a, const Abi &b, const char *label, int iter) {
    if (a.gp != b.gp) {
        std::fprintf(stderr, "FAIL %s iter=%d GP mismatch:\n", label, iter);
        for (int i = 0; i < 8; ++i)
            if (a.gp[i] != b.gp[i])
                std::fprintf(stderr, "  gp[%d]: ref=0x%08x dir=0x%08x\n", i, a.gp[i], b.gp[i]);
        return false;
    }
    if ((a.eflags & kFlagsMask) != (b.eflags & kFlagsMask)) {
        std::fprintf(stderr, "FAIL %s iter=%d EFLAGS mismatch: ref=0x%x dir=0x%x\n",
                     label, iter, a.eflags & kFlagsMask, b.eflags & kFlagsMask);
        return false;
    }
    if (std::memcmp(a.xmm.data(), b.xmm.data(), sizeof(a.xmm)) != 0) {
        std::fprintf(stderr, "FAIL %s iter=%d XMM mismatch\n", label, iter);
        return false;
    }
    if (a.x87_depth != b.x87_depth || a.x87_status != b.x87_status) {
        std::fprintf(stderr, "FAIL %s iter=%d x87 meta mismatch: ref=(d=%u,st=0x%x) dir=(d=%u,st=0x%x)\n",
                     label, iter, a.x87_depth, a.x87_status, b.x87_depth, b.x87_status);
        return false;
    }
    for (unsigned i = 0; i < a.x87_depth; ++i) {
        if (std::memcmp(&a.x87[i], &b.x87[i], 10u) != 0) {
            std::fprintf(stderr, "FAIL %s iter=%d x87[%u] mismatch\n", label, iter, i);
            return false;
        }
    }
    return true;
}

bool bytes_equal(const std::vector<std::byte> &a, const std::vector<std::byte> &b,
                 const char *label, const char *region, int iter) {
    if (a != b) {
        std::fprintf(stderr, "FAIL %s iter=%d memory mismatch in %s\n", label, iter, region);
        return false;
    }
    return true;
}

Abi make_random_abi(std::mt19937 &rng, Word sp) {
    Abi a{};
    for (int i = 0; i < 8; ++i) a.gp[i] = rng();
    a.gp[4] = sp;
    a.eflags = (rng() & kFlagsMask) | 0x202u;
    a.floating_point = halo2::SourcePhysicsFactoryFloatingPoint{0x27fu, 0x1f80u};
    for (int i = 0; i < 8; ++i)
        for (int j = 0; j < 4; ++j) a.xmm[i][j] = rng();
    return a;
}

// ---------------------------------------------------------------------------
// Reference implementations matching generated TU1.5 bodies bit-for-bit
// ---------------------------------------------------------------------------

void ref_32cc0c(WState &s) {
    s.push(kSite, kResume);
    s.push(0x32cc0cu, s.reg(5, 4, 0));
    s.set(5, s.reg(4, 4, 0), 4, 0);
    s.set(4, s.flags.minus(s.reg(4, 4, 0), 0x20u, 4), 4, 0);
    s.set(4, s.flags.logic(s.reg(4, 4, 0) & 0xfffffff0u, 4), 4, 0);
    s.fp.push(s.fp.st(0)); s.fp.status &= ~0x200u;
    w(s.memory, s.observe, 0x32cc17u, 0x18u + s.gp[4], 4, halo2::native_tu15_x87::single_spill(s.fp.st(0), s.fp.status));
    {
        const auto q = halo2::native_frame_crt_ftol2::integer_spill64_hw(s.fp.st(0), s.fp.status);
        w(s.memory, s.observe, 0x32cc1bu, 0x10u + s.gp[4], 4, Word(q & 0xffffffffu));
        w(s.memory, s.observe, 0x32cc1bu, 0x14u + s.gp[4], 4, Word(q >> 32));
        s.fp.pop();
    }
    {
        std::array<std::byte, 8> qb{}; s.memory.read(0x10u + s.gp[4], qb);
        std::int64_t qi{}; std::memcpy(&qi, qb.data(), 8u);
        s.fp.push(static_cast<long double>(qi)); s.fp.status &= ~0x200u;
    }
    s.set(2, r(s.memory, 0x18u + s.gp[4], 4), 4, 0);
    s.set(0, r(s.memory, 0x10u + s.gp[4], 4), 4, 0);
    s.flags.logic(s.reg(0, 4, 0), 4);
    if (s.flags.zf) {
        s.set(2, r(s.memory, 0x14u + s.gp[4], 4), 4, 0);
        s.flags.logic(s.reg(2, 4, 0) & 0x7fffffffu, 4);
        if (s.flags.zf) {
            w(s.memory, s.observe, 0x32cc77u, 0x18u + s.gp[4], 4, halo2::native_tu15_x87::single_spill(s.fp.st(0), s.fp.status));
            s.fp.pop();
            w(s.memory, s.observe, 0x32cc7bu, 0x18u + s.gp[4], 4, halo2::native_tu15_x87::single_spill(s.fp.st(0), s.fp.status));
            s.fp.pop();
            goto done;
        }
    }
    s.fp.st(1) = sub(s.fp.st(1), s.fp.st(0)); s.fp.pop();
    s.flags.logic(s.reg(2, 4, 0), 4);
    if (s.flags.sf) {
        w(s.memory, s.observe, 0x32cc35u, s.gp[4], 4, halo2::native_tu15_x87::single_spill(s.fp.st(0), s.fp.status));
        s.fp.pop();
        s.set(1, r(s.memory, s.gp[4], 4), 4, 0);
        s.set(1, s.flags.logic(s.reg(1, 4, 0) ^ 0x80000000u, 4), 4, 0);
        s.set(1, s.flags.plus(s.reg(1, 4, 0), 0x7fffffffu, 4), 4, 0);
        auto adc0 = [&](unsigned reg) {
            const Word a = s.reg(reg, 4, 0);
            const std::uint64_t full = std::uint64_t(a) + unsigned(s.flags.cf);
            const Word x = Word(full);
            s.flags.cf = full > 0xffffffffull;
            s.flags.of = ((~a & (a ^ x)) & 0x80000000u) != 0;
            s.flags.af = ((a ^ x) & 16u) != 0;
            s.flags.result(x, 4);
            s.set(reg, x, 4, 0);
        };
        adc0(0);
        s.set(2, r(s.memory, 0x14u + s.gp[4], 4), 4, 0);
        adc0(2);
    } else {
        w(s.memory, s.observe, 0x32cc53u, s.gp[4], 4, halo2::native_tu15_x87::single_spill(s.fp.st(0), s.fp.status));
        s.fp.pop();
        s.set(1, r(s.memory, s.gp[4], 4), 4, 0);
        s.set(1, s.flags.plus(s.reg(1, 4, 0), 0x7fffffffu, 4), 4, 0);
        s.set(0, s.flags.borrow(s.reg(0, 4, 0), 0u, 4), 4, 0);
        s.set(2, r(s.memory, 0x14u + s.gp[4], 4), 4, 0);
        s.set(2, s.flags.borrow(s.reg(2, 4, 0), 0u, 4), 4, 0);
    }
done:
    s.gp[4] = s.gp[5]; s.gp[5] = s.pop();
    if (s.services.instruction) s.services.instruction(0x32cc80u);
    s.pop();
}

void ref_0b9960(WState &s) {
    s.push(kSite, kResume);
    s.set(2, r(s.memory, 0x474d08u, 4), 4, 0);
    s.push(0xb9966u, s.reg(3, 4, 0));
    s.set(0, s.flags.logic(0u, 4), 4, 0);
    s.xmm[0] = _mm_set_ss(f(r(s.memory, 0x46a0d0u, 4)));
    s.push(0xb9971u, s.reg(5, 4, 0));
    s.set(5, r(s.memory, 0x10u + s.gp[4], 4), 4, 0);
    s.push(0xb9976u, s.reg(7, 4, 0));
    s.set(1, 0x31u, 4, 0);
    s.set(7, s.reg(6, 4, 0), 4, 0);
    while (s.gp[1]) { w(s.memory, s.observe, 0xb997eu, s.gp[7], 4, s.gp[0]); s.gp[7] += 4u; --s.gp[1]; }
    s.set(0, r(s.memory, 0x10u + s.gp[4], 4), 4, 0);
    w(s.memory, s.observe, 0xb9984u, s.gp[6], 4, s.reg(0, 4, 0));
    s.set(7, s.flags.logic(0u, 4), 4, 0);
    w(s.memory, s.observe, 0xb9988u, 0xcu + s.gp[6], 4, s.reg(7, 4, 0));
    w(s.memory, s.observe, 0xb998bu, 0x18u + s.gp[6], 4, s.reg(7, 4, 0));
    s.set(0, r(s.memory, s.gp[2], 4), 4, 0);
    s.set(1, 0x28u + s.gp[6], 4, 0);
    w(s.memory, s.observe, 0xb9993u, s.gp[1], 4, s.reg(0, 4, 0));
    s.set(0, r(s.memory, 0x4u + s.gp[2], 4), 4, 0);
    w(s.memory, s.observe, 0xb9998u, 0x4u + s.gp[1], 4, s.reg(0, 4, 0));
    s.set(2, r(s.memory, 0x8u + s.gp[2], 4), 4, 0);
    w(s.memory, s.observe, 0xb999eu, 0x8u + s.gp[1], 4, s.reg(2, 4, 0));
    s.set(1, r(s.memory, 0x474d10u, 4), 4, 0);
    s.set(2, r(s.memory, s.gp[1], 4), 4, 0);
    s.set(0, 0x34u + s.gp[6], 4, 0);
    w(s.memory, s.observe, 0xb99acu, s.gp[0], 4, s.reg(2, 4, 0));
    s.set(2, r(s.memory, 0x4u + s.gp[1], 4), 4, 0);
    w(s.memory, s.observe, 0xb99b1u, 0x4u + s.gp[0], 4, s.reg(2, 4, 0));
    s.set(1, r(s.memory, 0x8u + s.gp[1], 4), 4, 0);
    w(s.memory, s.observe, 0xb99b7u, 0x8u + s.gp[0], 4, s.reg(1, 4, 0));
    s.set(3, s.flags.logic(s.reg(3, 4, 0) | 0xffffffffu, 4), 4, 0);
    w(s.memory, s.observe, 0xb99bdu, 0x58u + s.gp[6], 4, u(_mm_cvtss_f32(s.xmm[0])));
    w(s.memory, s.observe, 0xb99c2u, 0x74u + s.gp[6], 4, s.reg(7, 4, 0));
    w(s.memory, s.observe, 0xb99c5u, 0xb4u + s.gp[6], 2, s.reg(3, 2, 0));
    s.push(0xb99ccu, s.reg(3, 4, 0));
    s.set(0, s.reg(5, 4, 0), 4, 0);
    w(s.memory, s.observe, 0xb99cfu, 0x14u + s.gp[6], 1, 0u);
    s.push(0xb99d3u, 0xb99d8u);
    // 0xbcdf0
    s.push(0xbcdf0u, s.reg(6, 4, 0)); s.push(0xbcdf1u, s.reg(7, 4, 0));
    s.set(6, s.reg(0, 4, 0), 4, 0); s.set(7, s.flags.logic(0u, 4), 4, 0);
    s.flags.minus(s.reg(6, 4, 0), 0xffffffffu, 4);
    if (!s.flags.zf) {
        s.set(2, r(s.memory, 0x4ecbd0u, 4), 4, 0);
        s.set(0, r(s.memory, 0x38u + s.gp[2], 4), 4, 0);
        s.set(1, s.reg(6, 4, 0), 4, 0);
        s.set(1, s.flags.logic(s.reg(1, 4, 0) & 0xffffu, 4), 4, 0);
        s.flags.minus(s.reg(1, 4, 0), s.reg(0, 4, 0), 4);
        if (s.flags.sf != s.flags.of) {
            s.set(0, r(s.memory, 0x24u + s.gp[2], 4), 4, 0);
            s.set(0, s.flags.product(s.reg(0, 4, 0), s.reg(1, 4, 0)), 4, 0);
            s.set(0, s.flags.plus(s.reg(0, 4, 0), r(s.memory, 0x44u + s.gp[2], 4), 4), 4, 0);
            s.set(1, r(s.memory, s.gp[0], 2), 2, 0);
            s.flags.logic(s.reg(1, 2, 0), 2);
            if (!s.flags.zf) {
                s.set(1, Word(std::int32_t(std::int16_t(s.reg(1, 2, 0)))), 4, 0);
                s.set(6, s.flags.right(s.reg(6, 4, 0), 16u, 4, true), 4, 0);
                s.flags.minus(s.reg(1, 4, 0), s.reg(6, 4, 0), 4);
                if (s.flags.zf) s.set(7, s.reg(0, 4, 0), 4, 0);
            }
        }
    }
    s.set(0, s.flags.logic(0u, 4), 4, 0);
    s.flags.logic(s.reg(7, 4, 0), 4);
    if (!s.flags.zf) {
        s.set(1, r(s.memory, 0x3u + s.gp[7], 1), 1, 0);
        s.set(2, 1u, 4, 0);
        s.set(2, s.flags.shift(s.reg(2, 4, 0), s.reg(1, 1, 0), 4), 4, 0);
        s.flags.logic(r(s.memory, 0xcu + s.gp[4], 4) & s.reg(2, 4, 0), 4);
        if (!s.flags.zf) s.set(0, r(s.memory, 0x8u + s.gp[7], 4), 4, 0);
    }
    s.set(7, s.pop(), 4, 0); s.set(6, s.pop(), 4, 0); s.pop(); s.gp[4] += 4u;
    s.flags.minus(s.reg(0, 4, 0), s.reg(7, 4, 0), 4);
    w(s.memory, s.observe, 0xb99dau, 0x64u + s.gp[6], 4, s.reg(3, 4, 0));
    w(s.memory, s.observe, 0xb99ddu, 0x5cu + s.gp[6], 4, s.reg(3, 4, 0));
    if (!s.flags.zf) {
        s.set(1, r(s.memory, 0x18u + s.gp[6], 4), 4, 0);
        w(s.memory, s.observe, 0xb99e5u, 0x60u + s.gp[6], 4, s.reg(5, 4, 0));
        s.set(2, r(s.memory, 0xc0u + s.gp[0], 1), 1, 0);
        s.set(2, s.flags.right(s.reg(2, 1, 0), 2u, 1, false), 1, 0);
        s.flags.logic(s.reg(2, 1, 0) & 1u, 1);
        if (!s.flags.zf) s.set(1, s.flags.logic(s.reg(1, 4, 0) | 0x20u, 4), 4, 0);
        else s.set(1, s.flags.logic(s.reg(1, 4, 0) & 0xffffffdfu, 4), 4, 0);
        w(s.memory, s.observe, 0xb99feu, 0x18u + s.gp[6], 4, s.reg(1, 4, 0));
        s.set(1, r(s.memory, 0xaau + s.gp[0], 1), 1, 0);
        s.set(2, 1u, 4, 0);
        s.set(2, s.flags.shift(s.reg(2, 4, 0), s.reg(1, 1, 0), 4), 4, 0);
        s.flags.logic(s.reg(2, 1, 0) & 3u, 1);
        if (!s.flags.zf) {
            s.set(1, r(s.memory, 0x13cu + s.gp[0], 4), 4, 0);
            w(s.memory, s.observe, 0xb9a19u, 0x5cu + s.gp[6], 4, s.reg(1, 4, 0));
            s.set(2, Word(std::int32_t(std::int16_t(r(s.memory, 0x138u + s.gp[0], 2)))), 4, 0);
            w(s.memory, s.observe, 0xb9a23u, 0x64u + s.gp[6], 4, s.reg(2, 4, 0));
        }
    } else {
        w(s.memory, s.observe, 0xb9a28u, 0x60u + s.gp[6], 4, s.reg(3, 4, 0));
    }
    s.set(0, r(s.memory, 0x18u + s.gp[4], 4), 4, 0);
    s.flags.logic(s.reg(0, 4, 0), 4);
    if (!s.flags.zf) {
        s.set(2, r(s.memory, s.gp[0], 4), 4, 0);
        s.set(1, 0x68u + s.gp[6], 4, 0);
        w(s.memory, s.observe, 0xb9a38u, s.gp[1], 4, s.reg(2, 4, 0));
        s.set(2, r(s.memory, 0x4u + s.gp[0], 4), 4, 0);
        w(s.memory, s.observe, 0xb9a3du, 0x4u + s.gp[1], 4, s.reg(2, 4, 0));
        s.set(0, r(s.memory, 0x8u + s.gp[0], 4), 4, 0);
        w(s.memory, s.observe, 0xb9a43u, 0x8u + s.gp[1], 4, s.reg(0, 4, 0));
    } else {
        w(s.memory, s.observe, 0xb9a48u, 0x6cu + s.gp[6], 4, s.reg(3, 4, 0));
        w(s.memory, s.observe, 0xb9a4bu, 0x68u + s.gp[6], 4, s.reg(3, 4, 0));
        w(s.memory, s.observe, 0xb9a4eu, 0x70u + s.gp[6], 2, s.reg(3, 2, 0));
    }
    s.set(7, s.pop(), 4, 0);
    w(s.memory, s.observe, 0xb9a53u, 0xau + s.gp[6], 1, s.reg(3, 1, 0));
    w(s.memory, s.observe, 0xb9a56u, 0xbu + s.gp[6], 1, s.reg(3, 1, 0));
    w(s.memory, s.observe, 0xb9a59u, 0x8u + s.gp[6], 2, s.reg(3, 2, 0));
    w(s.memory, s.observe, 0xb9a5du, 0x4u + s.gp[6], 4, s.reg(3, 4, 0));
    s.set(5, s.pop(), 4, 0);
    w(s.memory, s.observe, 0xb9a61u, 0x10u + s.gp[6], 4, s.reg(3, 4, 0));
    w(s.memory, s.observe, 0xb9a64u, 0xb8u + s.gp[6], 1, 0u);
    s.set(3, s.pop(), 4, 0);
    if (s.services.instruction) s.services.instruction(0xb9a6cu);
    s.pop(); s.gp[4] += 12u;
}

void ref_0b1c30(WState &s) {
    s.push(kSite, kResume);
    s.set(1, r(s.memory, 0x4ecbd0u, 4), 4, 0);
    s.set(2, r(s.memory, 0x44u + s.gp[1], 4), 4, 0);
    s.set(0, s.flags.logic(s.reg(0, 4, 0) & 0xffffu, 4), 4, 0);
    s.set(0, s.gp[0] + s.gp[0] * 2u, 4, 0);
    s.set(0, r(s.memory, 0x8u + s.gp[2] + s.gp[0] * 4u, 4), 4, 0);
    s.set(0, r(s.memory, 0xd4u + s.gp[0], 4), 4, 0);
    s.flags.minus(s.reg(0, 4, 0), 0xffffffffu, 4);
    if (!s.flags.zf) {
        s.set(1, r(s.memory, 0x4u + s.gp[4], 4), 4, 0);
        s.push(0xb1c54u, s.reg(1, 4, 0));
        s.push(0xb1c55u, s.reg(0, 4, 0));
        s.push(0xb1c56u, 0xb1c5bu);
        s.gp[1] = r(s.memory, 0x4dc04cu, 4);
        s.gp[0] = r(s.memory, s.gp[1] + 8u, 4);
        s.flags.minus(s.gp[0], 4u, 4);
        bool cont = s.flags.zf;
        if (!cont) { s.flags.minus(s.gp[0], 5u, 4); cont = s.flags.zf; }
        if (cont) {
            s.flags.minus(s.gp[0], 3u, 4);
            if (!s.flags.zf) {
                s.flags.minus(s.gp[0], 5u, 4);
                if (!s.flags.zf) {
                    s.gp[0] = r(s.memory, s.gp[1] + 4u, 4);
                    s.gp[1] = r(s.memory, s.gp[4] + 4u, 4);
                    s.gp[2] = r(s.memory, s.gp[0] + 0x20a4u, 4);
                    s.gp[0] = s.flags.plus(s.gp[0], 0x2098u, 4);
                    s.gp[1] = s.flags.logic(s.gp[1] & 0x3ffu, 4);
                    s.flags.logic(r(s.memory, s.gp[2] + 0x44u + s.gp[1] * 8u, 1) & 4u, 1);
                    if (!s.flags.zf) {
                        s.gp[2] = r(s.memory, s.gp[4] + 8u, 4);
                        s.gp[1] = s.gp[1] + s.gp[1] * 8u;
                        s.gp[0] = 0x14u + s.gp[0] + s.gp[1] * 4u;
                        w(s.memory, s.observe, 0xb7e97u, s.gp[0] + 0xcu, 4,
                          s.flags.logic(r(s.memory, s.gp[0] + 0xcu, 4) | s.gp[2], 4));
                    }
                }
            }
        }
        s.pop(); s.gp[4] += 8u;
    }
    if (s.services.instruction) s.services.instruction(0xb1c5bu);
    s.pop(); s.gp[4] += 4u;
}

void ref_122b60(WState &s) {
    s.push(kSite, kResume);
    s.push(0x122b60u, s.reg(1, 4, 0));
    s.fp.push(ext(f(r(s.memory, 0x8u + s.gp[0], 4))));
    s.fp.push(ext(f(r(s.memory, 0x4u + s.gp[0], 4))));
    s.fp.push(ext(f(r(s.memory, s.gp[0], 4))));
    s.fp.push(s.fp.st(0));
    s.fp.st(0) = mul(s.fp.st(0), s.fp.st(1));
    s.fp.push(s.fp.st(2));
    s.fp.st(0) = mul(s.fp.st(0), s.fp.st(3));
    s.fp.st(1) = add(s.fp.st(1), s.fp.st(0)); s.fp.pop();
    s.fp.push(s.fp.st(3));
    s.fp.st(0) = mul(s.fp.st(0), s.fp.st(4));
    s.fp.st(1) = add(s.fp.st(1), s.fp.st(0)); s.fp.pop();
    s.fp.st(0) = halo2::native_tu15_x87::root(s.fp.st(0));
    s.fp.st(3) = s.fp.st(0); s.fp.pop(); s.fp.pop(); s.fp.pop();
    w(s.memory, s.observe, 0x122b81u, s.gp[4], 4, u(spill(s.fp.st(0))));
    s.fp.st(0) = std::fabs(s.fp.st(0));
    s.fp.push(ext(f(r(s.memory, 0x46a0ecu, 4))));
    s.compare_and_pop(s.fp.st(1)); s.fp.pop();
    if (s.flags.cf || s.flags.zf) {
        s.xmm[1] = _mm_set_ss(f(r(s.memory, 0x46a0d0u, 4)));
        s.xmm[0] = _mm_set_ss(f(r(s.memory, s.gp[4], 4)));
        s.xmm[2] = _mm_set_ss(f(r(s.memory, s.gp[0], 4)));
        s.xmm[1] = _mm_div_ss(s.xmm[1], s.xmm[0]);
        s.xmm[2] = _mm_mul_ss(s.xmm[2], s.xmm[1]);
        w(s.memory, s.observe, 0x122babu, s.gp[0], 4, u(_mm_cvtss_f32(s.xmm[2])));
        s.xmm[2] = s.xmm[1];
        s.xmm[2] = _mm_mul_ss(s.xmm[2], _mm_set_ss(f(r(s.memory, 0x4u + s.gp[0], 4))));
        s.xmm[1] = _mm_mul_ss(s.xmm[1], _mm_set_ss(f(r(s.memory, 0x8u + s.gp[0], 4))));
        w(s.memory, s.observe, 0x122bbcu, 0x4u + s.gp[0], 4, u(_mm_cvtss_f32(s.xmm[2])));
        w(s.memory, s.observe, 0x122bc1u, 0x8u + s.gp[0], 4, u(_mm_cvtss_f32(s.xmm[1])));
        s.set(1, s.pop(), 4, 0);
        if (s.services.instruction) s.services.instruction(0x122bc7u);
        s.pop(); return;
    }
    s.set(2, r(s.memory, s.gp[1], 4), 4, 0);
    s.xmm[0] = _mm_xor_ps(s.xmm[0], s.xmm[0]);
    w(s.memory, s.observe, 0x122bcdu, s.gp[0], 4, s.reg(2, 4, 0));
    s.set(2, r(s.memory, 0x4u + s.gp[1], 4), 4, 0);
    w(s.memory, s.observe, 0x122bd2u, 0x4u + s.gp[0], 4, s.reg(2, 4, 0));
    s.set(1, r(s.memory, 0x8u + s.gp[1], 4), 4, 0);
    w(s.memory, s.observe, 0x122bd8u, 0x8u + s.gp[0], 4, s.reg(1, 4, 0));
    s.set(1, s.pop(), 4, 0);
    if (s.services.instruction) s.services.instruction(0x122bdcu);
    s.pop();
}

void ref_1d8c80(WState &s) {
    s.push(kSite, kResume);
    s.set(2, r(s.memory, 0x70u + s.gp[2], 4), 4, 0);
    s.set(0, s.gp[0] + s.gp[0] * 2u, 4, 0);
    s.set(0, s.flags.shift(s.reg(0, 4, 0), 5u, 4), 4, 0);
    s.set(0, r(s.memory, 0x40u + s.gp[0] + s.gp[2], 4), 4, 0);
    s.set(2, r(s.memory, 0x40u + s.gp[0], 1), 1, 0);
    s.flags.logic(s.reg(2, 1, 0), 1);
    if (s.flags.zf) {
        s.set(0, r(s.memory, 0x3cu + s.gp[0], 4), 4, 0);
        s.xmm[0] = _mm_set_ss(f(r(s.memory, 0x48u + s.gp[0], 4)));
        s.xmm[1] = _mm_set_ss(f(r(s.memory, 0x44u + s.gp[0], 4)));
        s.set(0, s.flags.plus(s.reg(0, 4, 0), 0x40u, 4), 4, 0);
        s.set(0, r(s.memory, s.gp[0], 4), 4, 0);
        w(s.memory, s.observe, 0x1d8ca6u, s.gp[1], 4, s.reg(0, 4, 0));
        w(s.memory, s.observe, 0x1d8ca8u, 0x4u + s.gp[1], 4, u(_mm_cvtss_f32(s.xmm[1])));
        w(s.memory, s.observe, 0x1d8cadu, 0x8u + s.gp[1], 4, u(_mm_cvtss_f32(s.xmm[0])));
        if (s.services.instruction) s.services.instruction(0x1d8cb2u);
        s.pop(); return;
    }
    s.set(2, r(s.memory, 0x474d04u, 4), 4, 0);
    s.set(0, r(s.memory, s.gp[2], 4), 4, 0);
    w(s.memory, s.observe, 0x1d8cbbu, s.gp[1], 4, s.reg(0, 4, 0));
    s.set(0, r(s.memory, 0x4u + s.gp[2], 4), 4, 0);
    w(s.memory, s.observe, 0x1d8cc0u, 0x4u + s.gp[1], 4, s.reg(0, 4, 0));
    s.set(2, r(s.memory, 0x8u + s.gp[2], 4), 4, 0);
    w(s.memory, s.observe, 0x1d8cc6u, 0x8u + s.gp[1], 4, s.reg(2, 4, 0));
    if (s.services.instruction) s.services.instruction(0x1d8cc9u);
    s.pop();
}

void ref_1d8d80(WState &s) {
    s.push(kSite, kResume);
    s.set(2, r(s.memory, 0x70u + s.gp[2], 4), 4, 0);
    s.set(0, s.gp[0] + s.gp[0] * 2u, 4, 0);
    s.set(0, s.flags.shift(s.reg(0, 4, 0), 5u, 4), 4, 0);
    s.set(0, r(s.memory, 0x40u + s.gp[0] + s.gp[2], 4), 4, 0);
    s.set(2, r(s.memory, 0x40u + s.gp[0], 1), 1, 0);
    s.flags.logic(s.reg(2, 1, 0), 1);
    if (s.flags.zf) {
        s.set(0, r(s.memory, 0x3cu + s.gp[0], 4), 4, 0);
        s.xmm[0] = _mm_set_ss(f(r(s.memory, 0x58u + s.gp[0], 4)));
        s.xmm[1] = _mm_set_ss(f(r(s.memory, 0x54u + s.gp[0], 4)));
        s.set(0, s.flags.plus(s.reg(0, 4, 0), 0x50u, 4), 4, 0);
        s.set(0, r(s.memory, s.gp[0], 4), 4, 0);
        w(s.memory, s.observe, 0x1d8da6u, s.gp[1], 4, s.reg(0, 4, 0));
        w(s.memory, s.observe, 0x1d8da8u, 0x4u + s.gp[1], 4, u(_mm_cvtss_f32(s.xmm[1])));
        w(s.memory, s.observe, 0x1d8dadu, 0x8u + s.gp[1], 4, u(_mm_cvtss_f32(s.xmm[0])));
        if (s.services.instruction) s.services.instruction(0x1d8db2u);
        s.pop(); return;
    }
    s.set(2, r(s.memory, 0x474d04u, 4), 4, 0);
    s.set(0, r(s.memory, s.gp[2], 4), 4, 0);
    w(s.memory, s.observe, 0x1d8dbbu, s.gp[1], 4, s.reg(0, 4, 0));
    s.set(0, r(s.memory, 0x4u + s.gp[2], 4), 4, 0);
    w(s.memory, s.observe, 0x1d8dc0u, 0x4u + s.gp[1], 4, s.reg(0, 4, 0));
    s.set(2, r(s.memory, 0x8u + s.gp[2], 4), 4, 0);
    w(s.memory, s.observe, 0x1d8dc6u, 0x8u + s.gp[1], 4, s.reg(2, 4, 0));
    if (s.services.instruction) s.services.instruction(0x1d8dc9u);
    s.pop();
}

void ref_0e04b0(WState &s) {
    s.push(kSite, kResume);
    s.set(1, r(s.memory, 0x4ecbd0u, 4), 4, 0);
    s.set(2, r(s.memory, 0x44u + s.gp[1], 4), 4, 0);
    s.set(0, s.flags.logic(s.reg(0, 4, 0) & 0xffffu, 4), 4, 0);
    s.set(0, s.gp[0] + s.gp[0] * 2u, 4, 0);
    s.set(1, r(s.memory, 0x8u + s.gp[2] + s.gp[0] * 4u, 4), 4, 0);
    s.set(2, r(s.memory, 0x35cu + s.gp[1], 4), 4, 0);
    s.set(0, s.flags.logic(0u, 1), 1, 0);
    s.flags.minus(s.reg(2, 4, 0), 0xffffffffu, 4);
    if (s.flags.zf) {
        s.set(2, r(s.memory, 0x354u + s.gp[1], 4), 4, 0);
        s.flags.minus(s.reg(2, 4, 0), 0xffffffffu, 4);
        if (!s.flags.zf) {
            s.flags.minus(r(s.memory, 0x360u + s.gp[1], 4), 0xffffffffu, 4);
            if (s.flags.zf) {
                s.set(0, r(s.memory, 0x4ecc10u, 4), 4, 0);
                s.set(1, r(s.memory, 0x2cu + s.gp[0], 4), 4, 0);
                s.set(0, r(s.memory, 0x4u + s.gp[1] + s.gp[2] * 8u, 1), 1, 0);
                s.set(0, s.flags.logic(s.reg(0, 1, 0) & 1u, 1), 1, 0);
            }
        }
    }
    if (s.services.instruction) s.services.instruction(0xe04f4u);
    s.pop();
}

void ref_1d75b0(WState &s) {
    s.push(kSite, kResume);
    s.set(2, r(s.memory, 0x34u + s.gp[1], 4), 4, 0);
    s.push(0x1d75b3u, s.reg(6, 4, 0));
    s.set(0, s.flags.logic(0u, 4), 4, 0);
    s.flags.logic(s.reg(2, 4, 0), 4);
    if (!s.flags.zf && (s.flags.sf == s.flags.of)) {
        s.set(6, r(s.memory, 0x30u + s.gp[1], 4), 4, 0);
        s.set(1, s.reg(6, 4, 0), 4, 0);
        do {
            s.flags.minus(r(s.memory, s.gp[1], 4), 0x2002u, 4);
            if (s.flags.zf) {
                s.set(0, r(s.memory, 0x4u + s.gp[6] + s.gp[0] * 8u, 4), 4, 0);
                s.set(6, s.pop(), 4, 0);
                if (s.services.instruction) s.services.instruction(0x1d75d9u);
                s.pop(); return;
            }
            s.set(0, s.flags.increment(s.reg(0, 4, 0), 4, false), 4, 0);
            s.set(1, s.flags.plus(s.reg(1, 4, 0), 8u, 4), 4, 0);
            s.flags.minus(s.reg(0, 4, 0), s.reg(2, 4, 0), 4);
        } while (s.flags.sf != s.flags.of);
    }
    s.set(0, s.flags.logic(0u, 4), 4, 0);
    s.set(6, s.pop(), 4, 0);
    if (s.services.instruction) s.services.instruction(0x1d75d3u);
    s.pop();
}

void ref_32c0a0(WState &s) {
    s.push(kSite, kResume);
    s.push(0x32c0a0u, s.reg(5, 4, 0));
    s.set(5, s.reg(4, 4, 0), 4, 0);
    s.push(0x32c0a3u, s.reg(7, 4, 0));
    s.set(7, r(s.memory, 0x8u + s.gp[5], 4), 4, 0);
    s.set(0, s.flags.logic(0u, 4), 4, 0);
    s.set(1, s.flags.logic(s.reg(1, 4, 0) | 0xffffffffu, 4), 4, 0);
    while (s.gp[1]) { s.flags.minus(s.reg(0, 1, 0), r(s.memory, s.gp[7], 1), 1); s.gp[7] += 1u; --s.gp[1]; if (s.flags.zf) break; }
    s.set(1, s.flags.plus(s.reg(1, 4, 0), 1u, 4), 4, 0);
    s.set(1, s.flags.minus(0u, s.reg(1, 4, 0), 4), 4, 0);
    s.set(7, s.flags.minus(s.reg(7, 4, 0), 1u, 4), 4, 0);
    s.set(0, r(s.memory, 0xcu + s.gp[5], 1), 1, 0);
    s.other_flags |= 1024u;
    while (s.gp[1]) { s.flags.minus(s.reg(0, 1, 0), r(s.memory, s.gp[7], 1), 1); s.gp[7] += 0xffffffffu; --s.gp[1]; if (s.flags.zf) break; }
    s.set(7, s.flags.plus(s.reg(7, 4, 0), 1u, 4), 4, 0);
    s.flags.minus(r(s.memory, s.gp[7], 1), s.reg(0, 1, 0), 1);
    if (s.flags.zf) s.set(0, s.reg(7, 4, 0), 4, 0);
    else s.set(0, s.flags.logic(0u, 4), 4, 0);
    s.other_flags &= ~1024u;
    s.set(7, s.pop(), 4, 0);
    s.gp[4] = s.gp[5]; s.gp[5] = s.pop();
    if (s.services.instruction) s.services.instruction(0x32c0ccu);
    s.pop();
}

void ref_213e40(WState &s) {
    s.push(kSite, kResume);
    s.set(2, r(s.memory, 0x4ecbd0u, 4), 4, 0);
    s.set(2, r(s.memory, 0x44u + s.gp[2], 4), 4, 0);
    s.set(1, s.flags.logic(s.reg(1, 4, 0) & 0xffffu, 4), 4, 0);
    s.set(1, s.gp[1] + s.gp[1] * 2u, 4, 0);
    s.set(1, r(s.memory, 0x8u + s.gp[2] + s.gp[1] * 4u, 4), 4, 0);
    s.set(2, r(s.memory, s.gp[1], 4), 4, 0);
    s.set(1, r(s.memory, 0x4f0414u, 4), 4, 0);
    s.set(2, s.flags.logic(s.reg(2, 4, 0) & 0xffffu, 4), 4, 0);
    s.set(2, s.flags.shift(s.reg(2, 4, 0), 4u, 4), 4, 0);
    s.set(2, r(s.memory, 0x8u + s.gp[2] + s.gp[1], 4), 4, 0);
    s.set(0, s.flags.logic(0u, 1), 1, 0);
    s.flags.minus(r(s.memory, 0x1f0u + s.gp[2], 2), 6u, 2);
    if (s.flags.zf) s.set(0, 1u, 1, 0);
    if (s.services.instruction) s.services.instruction(0x213e79u);
    s.pop();
}

void ref_2dbc56(WState &s) {
    s.push(kSite, kResume);
    s.set(0, r(s.memory, 0x24u + s.fs_base, 1), 4, 0);
    s.flags.minus(s.reg(0, 1, 0), 2u, 1);
    if (s.flags.cf) s.set(0, r(s.memory, 0x28u + s.fs_base, 4), 4, 0);
    s.set(1, r(s.memory, 0x4u + s.fs_base, 4), 4, 0);
    s.set(0, r(s.memory, 0x48c920u, 4), 4, 0);
    s.set(0, r(s.memory, s.gp[1] + s.gp[0] * 4u, 4), 4, 0);
    s.set(1, r(s.memory, 0x4u + s.gp[4], 4), 4, 0);
    w(s.memory, s.observe, 0x2dbc7bu, 0x8u + s.gp[0], 4, s.reg(1, 4, 0));
    if (s.services.instruction) s.services.instruction(0x2dbc81u);
    s.pop(); s.gp[4] += 4u;
}

void ref_160570(WState &s) {
    s.push(kSite, kResume);
    s.set(2, r(s.memory, 0x4f3218u, 4), 4, 0);
    s.push(0x160576u, s.reg(6, 4, 0));
    s.set(6, r(s.memory, 0x1b8u + s.gp[2], 4), 4, 0);
    s.set(0, s.flags.logic(0u, 1), 1, 0);
    s.flags.logic(s.reg(6, 4, 0), 4);
    if (!s.flags.zf && (s.flags.sf == s.flags.of)) {
        s.set(2, r(s.memory, 0x4f54f4u, 4), 4, 0);
        s.set(6, r(s.memory, 0x44u + s.gp[2], 4), 4, 0);
        s.set(1, s.flags.logic(s.reg(1, 4, 0) & 0xffffu, 4), 4, 0);
        s.set(1, s.flags.product(s.reg(1, 4, 0), 0x21cu), 4, 0);
        s.set(2, r(s.memory, 0x2cu + s.gp[1] + s.gp[6], 4), 4, 0);
        s.set(1, s.flags.plus(s.reg(1, 4, 0), s.reg(6, 4, 0), 4), 4, 0);
        s.flags.minus(s.reg(2, 4, 0), 0xffffffffu, 4);
        if (s.flags.zf) {
            s.flags.minus(r(s.memory, 0x1acu + s.gp[1], 2), 0u, 2);
            if (s.flags.zf) s.set(0, 1u, 1, 0);
        }
    }
    s.set(6, s.pop(), 4, 0);
    if (s.services.instruction) s.services.instruction(0x1605b0u);
    s.pop();
}

void ref_1d3350(WState &s) {
    s.push(kSite, kResume);
    s.set(0, s.flags.plus(s.reg(0, 4, 0), 0x60u, 4), 4, 0);
    s.set(2, 3u, 4, 0);
    s.set(1, s.flags.logic(s.reg(1, 4, 0) | 0xffffffffu, 4), 4, 0);
    do {
        s.set(0, s.flags.minus(s.reg(0, 4, 0), 0x20u, 4), 4, 0);
        s.set(2, s.flags.increment(s.reg(2, 4, 0), 4, true), 4, 0);
        w(s.memory, s.observe, 0x1d3364u, s.gp[0], 4, s.reg(1, 4, 0));
        w(s.memory, s.observe, 0x1d3366u, 0x4u + s.gp[0], 2, s.reg(1, 2, 0));
        w(s.memory, s.observe, 0x1d336au, 0x6u + s.gp[0], 2, s.reg(1, 2, 0));
        w(s.memory, s.observe, 0x1d336eu, 0x8u + s.gp[0], 4, s.reg(1, 4, 0));
        w(s.memory, s.observe, 0x1d3371u, 0x10u + s.gp[0], 1, 0u);
    } while (!s.flags.zf);
    if (s.services.instruction) s.services.instruction(0x1d3377u);
    s.pop();
}

void ref_0b87b0(WState &s) {
    s.push(kSite, kResume);
    s.set(2, r(s.memory, 0x68u + s.gp[0], 4), 4, 0);
    s.set(1, s.flags.logic(s.reg(1, 4, 0) | 0xffffffffu, 4), 4, 0);
    s.flags.minus(s.reg(2, 4, 0), s.reg(1, 4, 0), 4);
    if (!s.flags.zf) {
        s.flags.minus(r(s.memory, s.gp[0], 4), s.reg(1, 4, 0), 4);
        if (!s.flags.zf) {
            s.flags.minus(r(s.memory, 0x6u + s.gp[0], 2), s.reg(1, 2, 0), 2);
            if (!s.flags.zf) {
                s.set(0, 1u, 4, 0);
                if (s.services.instruction) s.services.instruction(0xb87c9u);
                s.pop(); return;
            }
        }
    }
    s.set(0, s.flags.logic(0u, 4), 4, 0);
    if (s.services.instruction) s.services.instruction(0xb87ccu);
    s.pop();
}

int total_diff = 0, total_refusal = 0;

template<class ScopeT, class RefFn, class TransferFn, class SetupFn>
bool run_diff(const char *name, int iters, std::mt19937 &rng,
              SetupFn &&setup, RefFn &&ref_fn, TransferFn &&xfer_fn,
              Word check_base, std::size_t check_len) {
    for (int i = 0; i < iters; ++i) {
        Harness hr, hd;
        hr.init_services(); hd.init_services();
        hr.mount(stack, 0x2000u, 0xa5u); hd.mount(stack, 0x2000u, 0xa5u);
        const Word sp = stack + 0x1000u + Word((i % 4) * 4u); // test all 4-byte stack alignments!
        Abi abi = make_random_abi(rng, sp);
        setup(hr, hd, abi, i);
        auto sr = hr.make_state(abi);
        auto sd = hd.make_state(abi);
        ref_fn(sr);
        {
            ScopeT scope(hd.owner(), hd.services, hd);
            auto port = make_port(sd, hd);
            if (!xfer_fn(port)) {
                std::fprintf(stderr, "FAIL %s iter=%d unexpectedly declined\n", name, i);
                return false;
            }
            sd.gp = port.gp;
            sd.flags = port.flags;
        }
        const Abi ar = sr.save(), ad = sd.save();
        if (!abis_equal(ar, ad, name, i)) return false;
        if (hr.pc != hd.pc) {
            std::fprintf(stderr, "FAIL %s iter=%d pc mismatch: ref=0x%x dir=0x%x\n", name, i, hr.pc, hd.pc);
            return false;
        }
        if (!bytes_equal(hr.read_bytes(stack + 0xf80u, 0x100u), hd.read_bytes(stack + 0xf80u, 0x100u), name, "stack", i))
            return false;
        if (check_len && !bytes_equal(hr.read_bytes(check_base, check_len), hd.read_bytes(check_base, check_len), name, "heap", i))
            return false;
        ++total_diff;
    }
    return true;
}

template<class ScopeT, class TransferFn, class SetupFn>
bool run_refusal(const char *name, std::mt19937 &rng, SetupFn &&setup, TransferFn &&xfer_fn,
                 Word check_base, std::size_t check_len) {
    Harness hd;
    hd.init_services();
    hd.mount(stack, 0x2000u, 0x5au);
    const Word sp = stack + 0x1000u;
    Abi abi = make_random_abi(rng, sp);
    setup(hd, abi);
    const auto before_stack = hd.read_bytes(stack + 0xf80u, 0x100u);
    const auto before_heap = check_len ? hd.read_bytes(check_base, check_len) : std::vector<std::byte>{};
    auto sd = hd.make_state(abi);
    const Word before_pc = hd.pc;
    {
        ScopeT scope(hd.owner(), hd.services, hd);
        auto port = make_port(sd, hd);
        if (xfer_fn(port)) {
            std::fprintf(stderr, "FAIL refusal %s unexpectedly accepted\n", name);
            return false;
        }
    }
    if (!abis_equal(abi, sd.save(), name, -1) || hd.pc != before_pc ||
        before_stack != hd.read_bytes(stack + 0xf80u, 0x100u) ||
        (check_len && before_heap != hd.read_bytes(check_base, check_len))) {
        std::fprintf(stderr, "FAIL refusal %s mutated state/memory on decline\n", name);
        return false;
    }
    ++total_refusal;
    return true;
}

} // namespace

int main() {
    std::mt19937 rng(0x20261224u);
    constexpr Word kHeap = 0x300000u;
    constexpr Word kGlob = 0x4ec000u;
    constexpr Word kConst = 0x46a000u;
    constexpr Word kDef = 0x474000u;
    constexpr Word kNet = 0x4dc000u;
    constexpr Word kTls = 0x48c000u;
    constexpr Word kMp = 0x4f3000u;

    // 1. 0x32cc0c crt_ftol2
    if (!run_diff<halo2::native_frame_crt_ftol2::Scope<Harness>>(
            "0x32cc0c", 180, rng,
            [&](Harness &, Harness &, Abi &abi, int i) {
                const long double vals[] = {0.0L, -0.0L, 1.0L, -1.0L, 0.5L, -0.5L, 1.9L, -1.9L,
                                            123.75L, -456.25L, 4294967296.5L, -4294967296.5L, 1e12L, -1e12L};
                const long double v = (i < 14) ? vals[i] : (double(int(rng() % 200000) - 100000) / 137.0);
                abi.x87_depth = 1u + (i % 3u);
                for (unsigned k = 0; k < abi.x87_depth; ++k) abi.x87[k] = 3.25L + static_cast<long double>(k);
                abi.x87[0] = v;
            },
            ref_32cc0c,
            [](Port &p) { return halo2::native_frame_crt_ftol2::transfer_port(p, kSite, kResume); },
            0u, 0u)) return 1;

    // Refusal #1: 0x32cc0c site guard 0x2a357d & empty x87 stack
    if (!run_refusal<halo2::native_frame_crt_ftol2::Scope<Harness>>(
            "0x32cc0c_site_guard", rng,
            [&](Harness &, Abi &abi) { abi.x87_depth = 1u; abi.x87[0] = 1.5L; },
            [](Port &p) { return halo2::native_frame_crt_ftol2::transfer_port(p, 0x2a357du, 0x2a3582u); },
            0u, 0u)) return 1;
    if (!run_refusal<halo2::native_frame_crt_ftol2::Scope<Harness>>(
            "0x32cc0c_empty_fp", rng,
            [&](Harness &, Abi &abi) { abi.x87_depth = 0u; },
            [](Port &p) { return halo2::native_frame_crt_ftol2::transfer_port(p, kSite, kResume); },
            0u, 0u)) return 1;

    // 2. 0x0b9960 object_placement_data_init
    if (!run_diff<halo2::native_frame_object_placement_data_init::Scope<Harness>>(
            "0x0b9960", 160, rng,
            [&](Harness &hr, Harness &hd, Abi &abi, int i) {
                const Word dst = kHeap + 0x100u, fwd = kHeap + 0x300u, up = kHeap + 0x320u, pos = kHeap + 0x340u;
                const Word tbl = kHeap + 0x400u, arr = kHeap + 0x500u, obj = kHeap + 0x800u;
                const Word mode = Word(i % 5);
                const Word owner_h = (mode == 0u) ? 0xffffffffu : 0x12340001u;
                const std::uint16_t salt = (mode == 1u) ? 0x9999u : 0x1234u;
                const std::uint8_t obj_c0 = (mode == 2u) ? 4u : 0u;
                const std::uint8_t obj_aa = (mode == 3u) ? 0u : 5u;
                const Word pos_arg = (i & 1) ? pos : 0u;
                const Word tag_id = rng(), f13c = rng();
                const std::uint16_t f138 = std::uint16_t(rng());
                const Word v0 = rng(), v1 = rng(), v2 = rng(), v3 = rng(), v4 = rng(), v5 = rng(), p0 = rng(), p1 = rng(), p2 = rng();
                abi.gp[6] = dst;
                for (auto *h : {&hr, &hd}) {
                    h->mount(kHeap, 0x1000u, 0xeeu); h->mount(kGlob, 0x1000u);
                    h->mount(kConst, 0x1000u); h->mount(kDef, 0x1000u);
                    h->write32(0x474d08u, fwd); h->write32(0x474d10u, up);
                    h->writef(0x46a0d0u, 1.0f);
                    h->write32(fwd, v0); h->write32(fwd + 4u, v1); h->write32(fwd + 8u, v2);
                    h->write32(up, v3); h->write32(up + 4u, v4); h->write32(up + 8u, v5);
                    h->write32(pos, p0); h->write32(pos + 4u, p1); h->write32(pos + 8u, p2);
                    h->write32(0x4ecbd0u, tbl);
                    h->write32(tbl + 0x38u, 8u); h->write32(tbl + 0x24u, 12u); h->write32(tbl + 0x44u, arr);
                    h->write16(arr + 12u, salt); h->write8(arr + 12u + 3u, 1u);
                    h->write32(arr + 12u + 8u, obj);
                    h->write8(obj + 0xc0u, obj_c0); h->write8(obj + 0xaau, obj_aa);
                    h->write32(obj + 0x13cu, f13c); h->write16(obj + 0x138u, f138);
                    h->write32(abi.gp[4], tag_id);
                    h->write32(abi.gp[4] + 4u, owner_h);
                    h->write32(abi.gp[4] + 8u, pos_arg);
                }
            },
            ref_0b9960,
            [](Port &p) { return halo2::native_frame_object_placement_data_init::transfer_port(p, kSite, kResume); },
            kHeap + 0x100u, 0xc4u)) return 1;

    // 3. 0x0b1c30 object_sync_flag_by_handle
    if (!run_diff<halo2::native_frame_object_sync_flag_by_handle::Scope<Harness>>(
            "0x0b1c30", 140, rng,
            [&](Harness &hr, Harness &hd, Abi &abi, int i) {
                const Word tbl = kHeap + 0x100u, arr = kHeap + 0x200u, obj = kHeap + 0x400u;
                const Word net = kHeap + 0x800u, world = kHeap + 0x1000u, sarr = kHeap + 0x4000u;
                const Word phys_h = (i % 4 == 0) ? 0xffffffffu : 0x00010002u;
                const Word mode = (i % 3 == 0) ? 4u : 5u;
                const std::uint8_t sflags = (i & 1) ? 4u : 0u;
                const Word mask = rng(), init_val = rng();
                abi.gp[0] = 0x00020001u;
                for (auto *h : {&hr, &hd}) {
                    h->mount(kHeap, 0x5000u); h->mount(kGlob, 0x1000u); h->mount(kNet, 0x1000u);
                    h->write32(0x4ecbd0u, tbl); h->write32(tbl + 0x44u, arr);
                    h->write32(arr + 12u + 8u, obj);
                    h->write32(obj + 0xd4u, phys_h);
                    h->write32(0x4dc04cu, net);
                    h->write32(net + 8u, mode); h->write32(net + 4u, world);
                    h->write32(world + 0x20a4u, sarr);
                    h->write8(sarr + 0x44u + 2u * 8u, sflags);
                    h->write32(world + 0x2098u + 0x14u + 2u * 36u + 0xcu, init_val);
                    h->write32(abi.gp[4], mask);
                }
            },
            ref_0b1c30,
            [](Port &p) { return halo2::native_frame_object_sync_flag_by_handle::transfer_port(p, kSite, kResume); },
            kHeap + 0x3000u, 0x200u)) return 1;

    // 4. 0x122b60 vector3_normalize_with_fallback
    if (!run_diff<halo2::native_frame_vector3_normalize_with_fallback::Scope<Harness>>(
            "0x122b60", 160, rng,
            [&](Harness &hr, Harness &hd, Abi &abi, int i) {
                const Word vec = kHeap + 0x100u, fb = kHeap + 0x200u;
                const bool tiny = (i % 4 == 0);
                const float vx = tiny ? 1e-6f : float(int(rng() % 200) - 100) * 0.1f;
                const float vy = tiny ? 0.0f : float(int(rng() % 200) - 100) * 0.1f;
                const float vz = tiny ? -1e-6f : float(int(rng() % 200) - 100) * 0.1f;
                abi.gp[0] = vec; abi.gp[1] = fb;
                for (auto *h : {&hr, &hd}) {
                    h->mount(kHeap, 0x1000u); h->mount(kConst, 0x1000u);
                    h->writef(0x46a0ecu, 0.0001f);
                    h->writef(0x46a0d0u, 1.0f);
                    h->writef(vec, vx); h->writef(vec + 4u, vy); h->writef(vec + 8u, vz);
                    h->writef(fb, 0.0f); h->writef(fb + 4u, 0.0f); h->writef(fb + 8u, 1.0f);
                }
            },
            ref_122b60,
            [](Port &p) { return halo2::native_frame_vector3_normalize_with_fallback::transfer_port(p, kSite, kResume); },
            kHeap + 0x100u, 16u)) return 1;

    // 5. 0x1d8c80 body_linear_velocity_get & 6. 0x1d8d80 body_angular_velocity_get
    auto setup_vel = [&](Harness &hr, Harness &hd, Abi &abi, int i) {
        const Word cont = kHeap + 0x100u, arr = kHeap + 0x200u, body = kHeap + 0x400u;
        const Word motion = kHeap + 0x600u, def = kHeap + 0x700u, dst = kHeap + 0x800u;
        const Word idx = Word(i % 3);
        const std::uint8_t flag = (i & 1) ? 1u : 0u;
        abi.gp[0] = idx; abi.gp[1] = dst; abi.gp[2] = cont;
        const Word m0 = rng(), m1 = rng(), m2 = rng(), m3 = rng(), m4 = rng(), m5 = rng();
        const Word d0 = rng(), d1 = rng(), d2 = rng();
        for (auto *h : {&hr, &hd}) {
            h->mount(kHeap, 0x1000u); h->mount(kDef, 0x1000u);
            h->write32(cont + 0x70u, arr);
            h->write32(arr + idx * 96u + 0x40u, body);
            h->write8(body + 0x40u, flag);
            h->write32(body + 0x3cu, motion);
            h->write32(motion + 0x40u, m0); h->write32(motion + 0x44u, m1); h->write32(motion + 0x48u, m2);
            h->write32(motion + 0x50u, m3); h->write32(motion + 0x54u, m4); h->write32(motion + 0x58u, m5);
            h->write32(0x474d04u, def);
            h->write32(def, d0); h->write32(def + 4u, d1); h->write32(def + 8u, d2);
        }
    };
    if (!run_diff<halo2::native_frame_body_linear_velocity_get::Scope<Harness>>(
            "0x1d8c80", 120, rng, setup_vel, ref_1d8c80,
            [](Port &p) { return halo2::native_frame_body_linear_velocity_get::transfer_port(p, kSite, kResume); },
            kHeap + 0x800u, 16u)) return 1;
    if (!run_diff<halo2::native_frame_body_angular_velocity_get::Scope<Harness>>(
            "0x1d8d80", 120, rng, setup_vel, ref_1d8d80,
            [](Port &p) { return halo2::native_frame_body_angular_velocity_get::transfer_port(p, kSite, kResume); },
            kHeap + 0x800u, 16u)) return 1;

    // 7. 0x0e04b0 unit_ai_active_flag_get
    if (!run_diff<halo2::native_frame_unit_ai_active_flag_get::Scope<Harness>>(
            "0x0e04b0", 140, rng,
            [&](Harness &hr, Harness &hd, Abi &abi, int i) {
                const Word tbl = kHeap + 0x100u, arr = kHeap + 0x200u, obj = kHeap + 0x400u;
                const Word g = kHeap + 0x900u, base = kHeap + 0xa00u;
                const Word f35c = (i % 5 == 0) ? 1u : 0xffffffffu;
                const Word f354 = (i % 5 == 1) ? 0xffffffffu : Word(i % 4);
                const Word f360 = (i % 5 == 2) ? 2u : 0xffffffffu;
                const std::uint8_t fb = std::uint8_t(rng());
                abi.gp[0] = 0x00010002u;
                for (auto *h : {&hr, &hd}) {
                    h->mount(kHeap, 0x1000u); h->mount(kGlob, 0x1000u);
                    h->write32(0x4ecbd0u, tbl); h->write32(tbl + 0x44u, arr);
                    h->write32(arr + 2u * 12u + 8u, obj);
                    h->write32(obj + 0x35cu, f35c);
                    h->write32(obj + 0x354u, f354);
                    h->write32(obj + 0x360u, f360);
                    h->write32(0x4ecc10u, g); h->write32(g + 0x2cu, base);
                    if (f354 != 0xffffffffu) h->write8(base + f354 * 8u + 4u, fb);
                }
            },
            ref_0e04b0,
            [](Port &p) { return halo2::native_frame_unit_ai_active_flag_get::transfer_port(p, kSite, kResume); },
            0u, 0u)) return 1;

    // 8. 0x1d75b0 havok_property_find_2002
    if (!run_diff<halo2::native_frame_havok_property_find_2002::Scope<Harness>>(
            "0x1d75b0", 140, rng,
            [&](Harness &hr, Harness &hd, Abi &abi, int i) {
                const Word self = kHeap + 0x100u, arr = kHeap + 0x200u;
                const int cnt = (i % 5 == 0) ? 0 : (i % 5 == 1) ? -2 : (i % 7) + 1;
                const int match = (i % 3 == 0 && cnt > 0) ? (i % cnt) : -1;
                std::vector<std::pair<Word, Word>> pairs;
                for (int k = 0; k < (cnt > 0 ? cnt : 0); ++k)
                    pairs.push_back({k == match ? 0x2002u : (0x1000u + Word(k)), rng()});
                abi.gp[1] = self;
                for (auto *h : {&hr, &hd}) {
                    h->mount(kHeap, 0x1000u);
                    h->write32(self + 0x30u, arr);
                    h->write32(self + 0x34u, Word(cnt));
                    for (std::size_t k = 0; k < pairs.size(); ++k) {
                        h->write32(arr + Word(k) * 8u, pairs[k].first);
                        h->write32(arr + Word(k) * 8u + 4u, pairs[k].second);
                    }
                }
            },
            ref_1d75b0,
            [](Port &p) { return halo2::native_frame_havok_property_find_2002::transfer_port(p, kSite, kResume); },
            0u, 0u)) return 1;

    // 9. 0x32c0a0 strrchr_crt
    if (!run_diff<halo2::native_frame_strrchr_crt::Scope<Harness>>(
            "0x32c0a0", 140, rng,
            [&](Harness &hr, Harness &hd, Abi &abi, int i) {
                const Word str = kHeap + 0x100u;
                const char *samples[] = {"", "a", "foo\\bar\\baz.map", "no_slash_here", "////"};
                const char *s = samples[i % 5];
                const std::uint8_t ch = (i % 4 == 0) ? 0u : (i % 4 == 1) ? '\\' : (i % 4 == 2) ? '/' : 'z';
                for (auto *h : {&hr, &hd}) {
                    h->mount(kHeap, 0x1000u);
                    for (std::size_t k = 0; k <= std::strlen(s); ++k) h->write8(str + Word(k), std::uint8_t(s[k]));
                    h->write32(abi.gp[4], str);
                    h->write32(abi.gp[4] + 4u, Word(ch));
                }
            },
            ref_32c0a0,
            [](Port &p) { return halo2::native_frame_strrchr_crt::transfer_port(p, kSite, kResume); },
            0u, 0u)) return 1;

    // 10. 0x213e40 object_is_vehicle_tag
    if (!run_diff<halo2::native_frame_object_is_vehicle_tag::Scope<Harness>>(
            "0x213e40", 120, rng,
            [&](Harness &hr, Harness &hd, Abi &abi, int i) {
                const Word tbl = kHeap + 0x100u, arr = kHeap + 0x200u, obj = kHeap + 0x400u;
                const Word tags = kHeap + 0x600u, tag = kHeap + 0x800u;
                const std::uint16_t type = (i % 3 == 0) ? 6u : std::uint16_t(i % 12);
                abi.gp[1] = 0x00010002u;
                for (auto *h : {&hr, &hd}) {
                    h->mount(kHeap, 0x1000u); h->mount(kGlob, 0x5000u);
                    h->write32(0x4ecbd0u, tbl); h->write32(tbl + 0x44u, arr);
                    h->write32(arr + 2u * 12u + 8u, obj);
                    h->write32(obj, 0x00010001u);
                    h->write32(0x4f0414u, tags);
                    h->write32(tags + 16u + 8u, tag);
                    h->write16(tag + 0x1f0u, type);
                }
            },
            ref_213e40,
            [](Port &p) { return halo2::native_frame_object_is_vehicle_tag::transfer_port(p, kSite, kResume); },
            0u, 0u)) return 1;

    // 11. 0x2dbc56 tls_havok_slot_set
    if (!run_diff<halo2::native_frame_tls_havok_slot_set::Scope<Harness>>(
            "0x2dbc56", 120, rng,
            [&](Harness &hr, Harness &hd, Abi &abi, int i) {
                const Word fs = kHeap + 0x100u, tls_arr = kHeap + 0x200u, slot = kHeap + 0x300u;
                const std::uint8_t tag = std::uint8_t(i % 4);
                const Word val = rng();
                abi.fs_base = fs;
                for (auto *h : {&hr, &hd}) {
                    h->mount(kHeap, 0x1000u); h->mount(kTls, 0x1000u);
                    h->write8(fs + 0x24u, tag);
                    h->write32(fs + 0x28u, 0x11223344u);
                    h->write32(fs + 4u, tls_arr);
                    h->write32(0x48c920u, 3u);
                    h->write32(tls_arr + 12u, slot);
                    h->write32(abi.gp[4], val);
                }
            },
            ref_2dbc56,
            [](Port &p) { return halo2::native_frame_tls_havok_slot_set::transfer_port(p, kSite, kResume); },
            kHeap + 0x300u, 16u)) return 1;

    // 12. 0x160570 player_spawn_ready_check
    if (!run_diff<halo2::native_frame_player_spawn_ready_check::Scope<Harness>>(
            "0x160570", 140, rng,
            [&](Harness &hr, Harness &hd, Abi &abi, int i) {
                const Word g = kHeap + 0x100u, ptbl = kHeap + 0x400u, parr = kHeap + 0x500u;
                const std::int32_t cnt = (i % 5 == 0) ? 0 : (i % 5 == 1) ? -1 : 4;
                const Word f2c = (i % 3 == 0) ? 0xffffffffu : 0x100u;
                const std::uint16_t f1ac = (i % 2 == 0) ? 0u : 7u;
                abi.gp[1] = 0x00010001u;
                for (auto *h : {&hr, &hd}) {
                    h->mount(kHeap, 0x1000u); h->mount(kMp, 0x3000u);
                    h->write32(0x4f3218u, g); h->write32(g + 0x1b8u, Word(cnt));
                    h->write32(0x4f54f4u, ptbl); h->write32(ptbl + 0x44u, parr);
                    h->write32(parr + 0x21cu + 0x2cu, f2c);
                    h->write16(parr + 0x21cu + 0x1acu, f1ac);
                }
            },
            ref_160570,
            [](Port &p) { return halo2::native_frame_player_spawn_ready_check::transfer_port(p, kSite, kResume); },
            0u, 0u)) return 1;

    // 13. 0x1d3350 anim_slot_triple_reset
    if (!run_diff<halo2::native_frame_anim_slot_triple_reset::Scope<Harness>>(
            "0x1d3350", 120, rng,
            [&](Harness &hr, Harness &hd, Abi &abi, int) {
                const Word dst = kHeap + 0x100u;
                abi.gp[0] = dst;
                for (auto *h : {&hr, &hd}) h->mount(kHeap, 0x1000u, 0x77u);
            },
            ref_1d3350,
            [](Port &p) { return halo2::native_frame_anim_slot_triple_reset::transfer_port(p, kSite, kResume); },
            kHeap + 0x100u, 0x60u)) return 1;

    // 14. 0x0b87b0 anim_channel_has_valid_state
    if (!run_diff<halo2::native_frame_anim_channel_has_valid_state::Scope<Harness>>(
            "0x0b87b0", 120, rng,
            [&](Harness &hr, Harness &hd, Abi &abi, int i) {
                const Word chan = kHeap + 0x100u;
                const Word f68 = (i % 4 == 0) ? 0xffffffffu : 5u;
                const Word f0 = (i % 4 == 1) ? 0xffffffffu : 9u;
                const std::uint16_t f6 = (i % 4 == 2) ? 0xffffu : 2u;
                abi.gp[0] = chan;
                for (auto *h : {&hr, &hd}) {
                    h->mount(kHeap, 0x1000u);
                    h->write32(chan + 0x68u, f68);
                    h->write32(chan, f0);
                    h->write16(chan + 6u, f6);
                }
            },
            ref_0b87b0,
            [](Port &p) { return halo2::native_frame_anim_channel_has_valid_state::transfer_port(p, kSite, kResume); },
            0u, 0u)) return 1;

    // Refusal #3: 0x32c0a0 DF=1
    if (!run_refusal<halo2::native_frame_strrchr_crt::Scope<Harness>>(
            "0x32c0a0_df1", rng,
            [&](Harness &h, Abi &abi) {
                h.mount(kHeap, 0x1000u);
                abi.eflags |= 1024u;
                h.write32(abi.gp[4], kHeap + 0x100u);
                h.write32(abi.gp[4] + 4u, 'a');
            },
            [](Port &p) { return halo2::native_frame_strrchr_crt::transfer_port(p, kSite, kResume); },
            0u, 0u)) return 1;

    // Refusal #4: 0x1d3350 watched write receipt
    if (!run_refusal<halo2::native_frame_anim_slot_triple_reset::Scope<Harness>>(
            "0x1d3350_watched", rng,
            [&](Harness &h, Abi &abi) {
                h.mount(kHeap, 0x1000u, 0x77u);
                abi.gp[0] = kHeap + 0x100u;
                h.watching = true;
            },
            [](Port &p) { return halo2::native_frame_anim_slot_triple_reset::transfer_port(p, kSite, kResume); },
            kHeap + 0x100u, 0x60u)) return 1;

    std::printf("PASS wave24: %d differential, %d refusal\n", total_diff, total_refusal);
    return 0;
}
