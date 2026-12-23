// Differential + refusal + sanitizer test suite for Wave 21 native frame direct transfers:
//   1.  native_frame_network_event_fast          (0x0b1e80, RET 0 + mode==5 busy refusal)
//   2.  native_frame_crc32_update_fast           (0x166a80, RET 4 + cold init refusal)
//   3.  native_frame_game_stat_dual_add          (0x19b1d0, RET 4)
//   4.  native_frame_body_transform_copy_fast    (0x1d8b90, RET 0 + bit6 busy refusal)
//   5.  native_frame_wcsncpy_crt                 (0x32a8ed, RET 0)
//   6.  native_frame_wcsncpy_terminate           (0x1425a0 + 0x32a8ed, RET 0)
//   7.  native_frame_matrix3x3_to_quaternion     (0x144a60, RET 0)
//   8.  native_frame_scenario_color_lookup       (0x083050, RET 4)
//   9.  native_frame_bsp_cluster_portal_test     (0x11e850, RET 4)
//   10. native_frame_unit_seat_bytes_valid       (0x0cfb40, RET 0)
//   11. native_frame_game_globals_flag_byte      (0x13f620, RET 0)
//   12. native_frame_player_team_store           (0x1a87f0, RET 0)
//   13. native_frame_unit_action_clear_fast      (0x0e8f10, RET 0 + callback busy refusal)
//   14. native_frame_scenario_team_color_lookup  (0x1aa2b0, RET 0)
//   15. native_frame_game_mode_is_client         (0x13b360, RET 0)
//   16. native_frame_player_datum_lookup         (0x150990, RET 0)
#include "gameplay/native_tu15_x87_helpers.hpp"
#include "physics/runtime/native_tu15_frame_network_event_fast_scope.hpp"
#include "physics/runtime/native_tu15_frame_crc32_update_fast_scope.hpp"
#include "physics/runtime/native_tu15_frame_game_stat_dual_add_scope.hpp"
#include "physics/runtime/native_tu15_frame_body_transform_copy_fast_scope.hpp"
#include "physics/runtime/native_tu15_frame_wcsncpy_crt_scope.hpp"
#include "physics/runtime/native_tu15_frame_wcsncpy_terminate_scope.hpp"
#include "physics/runtime/native_tu15_frame_matrix3x3_to_quaternion_scope.hpp"
#include "physics/runtime/native_tu15_frame_scenario_color_lookup_scope.hpp"
#include "physics/runtime/native_tu15_frame_bsp_cluster_portal_test_scope.hpp"
#include "physics/runtime/native_tu15_frame_unit_seat_bytes_valid_scope.hpp"
#include "physics/runtime/native_tu15_frame_game_globals_flag_byte_scope.hpp"
#include "physics/runtime/native_tu15_frame_player_team_store_scope.hpp"
#include "physics/runtime/native_tu15_frame_unit_action_clear_fast_scope.hpp"
#include "physics/runtime/native_tu15_frame_scenario_team_color_lookup_scope.hpp"
#include "physics/runtime/native_tu15_frame_game_mode_is_client_scope.hpp"
#include "physics/runtime/native_tu15_frame_player_datum_lookup_scope.hpp"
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
    a.x87_status = static_cast<std::uint16_t>((((8u - x87_depth) & 7u) << 11u) | ((rng() & 1u) ? 0x200u : 0u));
    for (unsigned i = 0; i < x87_depth; ++i) a.x87[i] = static_cast<long double>(int(rng() % 50) - 25) * 0.5L;
    for (auto &x : a.xmm) for (auto &w : x) w = Word(rng());
    return a;
}

float rand_f(std::mt19937 &rng) {
    return static_cast<float>(static_cast<int>(rng() % 2001) - 1000) * 0.002f;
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
    for (unsigned i = 0; i < r_abi.x87_depth; ++i) {
        if (std::memcmp(&r_abi.x87[i], &d_abi.x87[i], 10u) != 0) {
            std::fprintf(stderr, "FAIL %s: x87[%u] mismatch\n", tag, i);
            std::exit(1);
        }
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

void ref_b1e80_fast(WState &s) {
    s.set(0, r(s.memory, 0x4f3218u, 4), 4, 0);
    s.set(0, sext(r(s.memory, 0xcu + s.gp[0], 1), 1), 4, 0);
    s.set(4, s.flags.minus(s.gp[4], 0x24u, 4), 4, 0);
    s.flags.minus(s.gp[0], 4u, 4); if (s.flags.sf != s.flags.of) goto Lb1efc;
    s.flags.minus(s.gp[0], 5u, 4); if (!s.flags.zf && (s.flags.sf == s.flags.of)) goto Lb1efc;
    s.set(0, s.flags.minus(s.gp[0], 2u, 4), 4, 0); if (s.flags.zf) goto Lb1efc;
    s.set(0, s.flags.minus(s.gp[0], 2u, 4), 4, 0); if (s.flags.zf) goto Lb1efc;
    std::exit(2);
Lb1efc:
    s.set(4, s.flags.plus(s.gp[4], 0x24u, 4), 4, 0);
    if (s.services.instruction) s.services.instruction(0xb1effu);
    s.pop();
}

void ref_166a80_fast(WState &s) {
    s.push(0x166a80u, s.gp[5]);
    s.set(5, r(s.memory, 8u + s.gp[4], 4), 4, 0);
    s.push(0x166a85u, s.gp[6]);
    s.set(6, s.gp[0], 4, 0);
    s.set(0, r(s.memory, 0x56e225u, 1), 1, 0);
    s.flags.logic(s.reg(0, 1, 0), 1);
    if (s.flags.zf) std::exit(2);
    s.flags.logic(s.gp[7], 4);
    s.set(0, r(s.memory, s.gp[5], 4), 4, 0);
    if (s.flags.zf || (s.flags.sf != s.flags.of)) goto L166acc;
    s.set(2, s.gp[7], 4, 0);
L166ab0:
    s.set(1, s.flags.logic(0u, 4), 4, 0);
    s.set(1, r(s.memory, s.gp[6], 1), 1, 0);
    s.set(1, s.flags.logic(s.gp[1] ^ s.gp[0], 4), 4, 0);
    s.set(1, s.flags.logic(s.gp[1] & 0xffu, 4), 4, 0);
    s.set(1, r(s.memory, 0x56e258u + s.gp[1] * 4u, 4), 4, 0);
    s.set(0, s.flags.right(s.gp[0], 8u, 4, false), 4, 0);
    s.set(6, s.flags.increment(s.gp[6], 4, false), 4, 0);
    s.set(0, s.flags.logic(s.gp[0] ^ s.gp[1], 4), 4, 0);
    s.set(2, s.flags.increment(s.gp[2], 4, true), 4, 0);
    if (!s.flags.zf) goto L166ab0;
L166acc:
    s.set(6, s.pop(), 4, 0);
    w(s.memory, s.observe, 0x166acdu, s.gp[5], 4, s.gp[0]);
    s.set(5, s.pop(), 4, 0);
    if (s.services.instruction) s.services.instruction(0x166ad1u);
    s.pop(); s.gp[4] += 4u;
}

void ref_19b1d0(WState &s) {
    s.push(0x19b1d0u, s.gp[1]); s.push(0x19b1d1u, s.gp[3]); s.set(3, s.gp[1], 4, 0);
    s.set(1, r(s.memory, 0x51dfa0u, 1), 1, 0); s.flags.logic(s.reg(1, 1, 0), 1);
    s.push(0x19b1dcu, s.gp[6]); s.set(6, s.gp[2], 4, 0);
    if (s.flags.zf) goto L19b2a0;
    s.set(1, r(s.memory, 0x51dfa1u, 1), 1, 0); s.flags.logic(s.reg(1, 1, 0), 1);
    if (!s.flags.zf) goto L19b2a0;
    s.set(1, s.flags.shift(s.gp[3], 4u, 4), 4, 0);
    s.flags.minus(s.gp[0], 0xffffffffu, 4);
    s.set(2, r(s.memory, 0x47a388u + s.gp[1], 2), 4, 0);
    s.push(0x19b202u, s.gp[7]);
    s.set(7, r(s.memory, 0x47a38au + s.gp[1], 2), 4, 0);
    w(s.memory, s.observe, 0x19b20au, 0xcu + s.gp[4], 4, s.gp[7]);
    if (s.flags.zf) goto L19b259;
    s.set(0, s.flags.product(s.gp[0], 0x1b5u), 4, 0);
    s.set(0, s.flags.plus(s.gp[0], s.gp[3], 4), 4, 0);
    s.set(7, 0x51eef4u + s.gp[0] * 2u, 4, 0);
    s.set(0, s.flags.logic(0u, 4), 4, 0);
    s.set(0, r(s.memory, s.gp[7], 2), 2, 0);
    s.push(0x19b224u, s.gp[5]);
    s.set(5, r(s.memory, 0x18u + s.gp[4], 4), 4, 0);
    s.set(1, s.flags.logic(s.gp[0] & 0x7fffu, 4), 4, 0);
    s.set(1, s.flags.plus(s.gp[1], s.gp[5], 4), 4, 0);
    s.flags.minus(s.gp[1], s.gp[2], 4);
    if (s.flags.sf == s.flags.of) goto L19b23b;
    s.set(1, s.gp[2], 4, 0); goto L19b245;
L19b23b:
    s.set(5, r(s.memory, 0x10u + s.gp[4], 4), 4, 0);
    s.flags.minus(s.gp[1], s.gp[5], 4);
    if (s.flags.zf || (s.flags.sf != s.flags.of)) goto L19b245;
    s.set(1, s.gp[5], 4, 0);
L19b245:
    s.set(5, s.flags.logic(s.gp[0] ^ s.gp[1], 4), 4, 0);
    s.set(5, s.flags.logic(s.gp[5] & 0x7fffu, 4), 4, 0);
    s.set(5, s.flags.logic(s.gp[5] ^ s.gp[0], 4), 4, 0);
    w(s.memory, s.observe, 0x19b251u, s.gp[7], 2, s.reg(5, 2, 0));
    s.set(7, r(s.memory, 0x10u + s.gp[4], 4), 4, 0);
    s.set(5, s.pop(), 4, 0);
L19b259:
    s.flags.minus(s.gp[6], 0xffffffffu, 4);
    if (s.flags.zf) goto L19b29f;
    s.set(6, s.flags.product(s.gp[6], 0x2du), 4, 0);
    s.set(6, s.flags.plus(s.gp[6], s.gp[3], 4), 4, 0);
    s.set(3, r(s.memory, 0x14u + s.gp[4], 4), 4, 0);
    s.set(0, s.flags.logic(0u, 4), 4, 0);
    s.set(0, r(s.memory, 0x522994u + s.gp[6] * 2u, 2), 2, 0);
    s.set(6, 0x522994u + s.gp[6] * 2u, 4, 0);
    s.set(1, s.flags.logic(s.gp[0] & 0x7fffu, 4), 4, 0);
    s.set(1, s.flags.plus(s.gp[1], s.gp[3], 4), 4, 0);
    s.flags.minus(s.gp[1], s.gp[2], 4);
    if (s.flags.sf == s.flags.of) goto L19b28a;
    s.set(1, s.gp[2], 4, 0); goto L19b290;
L19b28a:
    s.flags.minus(s.gp[1], s.gp[7], 4);
    if (s.flags.zf || (s.flags.sf != s.flags.of)) goto L19b290;
    s.set(1, s.gp[7], 4, 0);
L19b290:
    s.set(2, s.flags.logic(s.gp[0] ^ s.gp[1], 4), 4, 0);
    s.set(2, s.flags.logic(s.gp[2] & 0x7fffu, 4), 4, 0);
    s.set(2, s.flags.logic(s.gp[2] ^ s.gp[0], 4), 4, 0);
    w(s.memory, s.observe, 0x19b29cu, s.gp[6], 2, s.reg(2, 2, 0));
L19b29f:
    s.set(7, s.pop(), 4, 0);
L19b2a0:
    s.set(6, s.pop(), 4, 0); s.set(3, s.pop(), 4, 0); s.set(1, s.pop(), 4, 0);
    if (s.services.instruction) s.services.instruction(0x19b2a3u);
    s.pop(); s.gp[4] += 4u;
}

void ref_1d8b90_fast(WState &s) {
    s.push(0x1d8b90u, s.gp[5]); s.set(5, s.gp[4], 4, 0);
    s.set(4, s.flags.logic(s.gp[4] & 0xfffffff0u, 4), 4, 0);
    s.set(4, s.flags.minus(s.gp[4], 0x40u, 4), 4, 0);
    s.set(2, r(s.memory, 0x70u + s.gp[1], 4), 4, 0);
    s.set(0, s.gp[0] + s.gp[0] * 2u, 4, 0);
    s.set(0, s.flags.shift(s.gp[0], 5u, 4), 4, 0);
    s.set(0, r(s.memory, 0x40u + s.gp[0] + s.gp[2], 4), 4, 0);
    s.set(0, r(s.memory, 0x3cu + s.gp[0], 4), 4, 0);
    s.xmm[0] = v(s.memory, 0x80u + s.gp[0]);
    s.set(2, r(s.memory, 4u + s.gp[1], 4), 4, 0);
    s.set(0, s.flags.plus(s.gp[0], 0x80u, 4), 4, 0);
    vw(s.memory, s.observe, 0x1d8bb8u, s.gp[4], s.xmm[0]);
    s.xmm[0] = v(s.memory, 0x10u + s.gp[0]);
    vw(s.memory, s.observe, 0x1d8bc0u, 0x10u + s.gp[4], s.xmm[0]);
    s.xmm[0] = v(s.memory, 0x20u + s.gp[0]);
    s.set(2, s.flags.right(s.gp[2], 6u, 4, false), 4, 0);
    s.flags.logic(s.reg(2, 1, 0) & 1u, 1);
    vw(s.memory, s.observe, 0x1d8bcfu, 0x20u + s.gp[4], s.xmm[0]);
    s.xmm[0] = v(s.memory, 0x30u + s.gp[0]);
    vw(s.memory, s.observe, 0x1d8bd8u, 0x30u + s.gp[4], s.xmm[0]);
    if (!s.flags.zf) std::exit(2);
    s.xmm[0] = _mm_set_ss(f(r(s.memory, 0x46a0d0u, 4)));
    w(s.memory, s.observe, 0x1d8bf4u, s.gp[6], 4, u(_mm_cvtss_f32(s.xmm[0])));
    static constexpr Word so[12] = {0, 4, 8, 16, 20, 24, 32, 36, 40, 48, 52, 56};
    static constexpr Word doff[12] = {4, 8, 12, 16, 20, 24, 28, 32, 36, 40, 44, 48};
    for (int i = 0; i < 12; ++i) {
        s.xmm[0] = _mm_set_ss(f(r(s.memory, so[i] + s.gp[4], 4)));
        w(s.memory, s.observe, 0x1d8bfdu, doff[i] + s.gp[6], 4, u(_mm_cvtss_f32(s.xmm[0])));
    }
    s.set(4, s.gp[5], 4, 0); s.set(5, s.pop(), 4, 0);
    if (s.services.instruction) s.services.instruction(0x1d8c7eu);
    s.pop();
}

void ref_32a8ed(WState &s) {
    s.set(1, r(s.memory, 0xcu + s.gp[4], 4), 4, 0);
    s.flags.logic(s.gp[1], 4);
    s.push(0x32a8f3u, s.gp[6]); s.push(0x32a8f4u, s.gp[7]);
    s.set(7, r(s.memory, 0xcu + s.gp[4], 4), 4, 0);
    s.set(6, s.gp[7], 4, 0);
    if (s.flags.zf) goto L32a925;
    s.set(2, r(s.memory, 0x10u + s.gp[4], 4), 4, 0);
L32a901:
    s.set(0, r(s.memory, s.gp[2], 2), 2, 0);
    w(s.memory, s.observe, 0x32a904u, s.gp[7], 2, s.reg(0, 2, 0));
    s.set(7, s.flags.increment(s.gp[7], 4, false), 4, 0);
    s.set(7, s.flags.increment(s.gp[7], 4, false), 4, 0);
    s.set(2, s.flags.increment(s.gp[2], 4, false), 4, 0);
    s.set(2, s.flags.increment(s.gp[2], 4, false), 4, 0);
    s.flags.logic(s.reg(0, 2, 0), 2);
    if (s.flags.zf) goto L32a913;
    s.set(1, s.flags.increment(s.gp[1], 4, true), 4, 0);
    if (!s.flags.zf) goto L32a901;
L32a913:
    s.flags.logic(s.gp[1], 4); if (s.flags.zf) goto L32a925;
    s.set(1, s.flags.increment(s.gp[1], 4, true), 4, 0); if (s.flags.zf) goto L32a925;
    s.set(0, s.flags.logic(0u, 4), 4, 0);
    s.set(1, s.flags.right(s.gp[1], 1u, 4, false), 4, 0);
    while (s.gp[1]) { w(s.memory, s.observe, 0x32a91eu, s.gp[7], 4, s.gp[0]); s.gp[7] += 4u; --s.gp[1]; }
    {
        const auto a = s.gp[1], b = s.gp[1];
        const auto full = std::uint64_t(a) + b + unsigned(s.flags.cf);
        const auto x = std::uint32_t(full);
        s.flags.cf = full > 0xffffffffull;
        s.flags.of = ((~(a ^ b) & (a ^ x)) & 0x80000000u) != 0;
        s.flags.af = ((a ^ b ^ x) & 16u) != 0;
        s.flags.result(x, 4); s.set(1, x, 4, 0);
    }
    while (s.gp[1]) { w(s.memory, s.observe, 0x32a922u, s.gp[7], 2, s.gp[0]); s.gp[7] += 2u; --s.gp[1]; }
L32a925:
    s.set(7, s.pop(), 4, 0); s.set(0, s.gp[6], 4, 0); s.set(6, s.pop(), 4, 0);
    if (s.services.instruction) s.services.instruction(0x32a929u);
    s.pop();
}

void ref_1425a0(WState &s) {
    s.set(0, 0xffffffffu + s.gp[6], 4, 0);
    s.push(0x1425a3u, s.gp[0]); s.push(0x1425a4u, s.gp[1]); s.push(0x1425a5u, s.gp[7]);
    s.push(0x1425a6u, 0x1425abu); ref_32a8ed(s);
    s.set(4, s.flags.plus(s.gp[4], 0xcu, 4), 4, 0);
    w(s.memory, s.observe, 0x1425aeu, 0xfffffffeu + s.gp[7] + s.gp[6] * 2u, 2, 0u);
    if (s.services.instruction) s.services.instruction(0x1425b5u);
    s.pop();
}

void ref_144a60(WState &s) {
    s.push(0x144a60u, s.gp[1]);
    s.xmm[0] = _mm_set_ss(f(r(s.memory, 0x10u + s.gp[1], 4)));
    s.xmm[0] = _mm_add_ss(s.xmm[0], _mm_set_ss(f(r(s.memory, s.gp[1], 4))));
    s.xmm[0] = _mm_add_ss(s.xmm[0], _mm_set_ss(f(r(s.memory, 0x20u + s.gp[1], 4))));
    s.xmm[1] = _mm_xor_ps(s.xmm[1], s.xmm[1]);
    s.flags.scalar_compare(s.xmm[0], s.xmm[1], false);
    w(s.memory, s.observe, 0x144a75u, s.gp[4], 4, u(_mm_cvtss_f32(s.xmm[0])));
    if (s.flags.cf || s.flags.zf) goto L144add;
    s.fp.push(ext(f(r(s.memory, s.gp[4], 4)))); s.fp.status &= ~0x200u;
    s.xmm[0] = _mm_set_ss(f(r(s.memory, 0x46a130u, 4)));
    s.fp.st(0) = add(s.fp.st(0), ext(f(r(s.memory, 0x46a0d0u, 4))));
    s.fp.st(0) = halo2::physics_solver_detail::root(s.fp.st(0));
    s.fp.st(0) = mul(s.fp.st(0), ext(f(r(s.memory, 0x46a0ccu, 4))));
    w(s.memory, s.observe, 0x144a95u, s.gp[4], 4, halo2::native_tu15_x87::single_spill(s.fp.st(0), s.fp.status));
    s.xmm[0] = _mm_div_ss(s.xmm[0], _mm_set_ss(f(r(s.memory, s.gp[4], 4))));
    w(s.memory, s.observe, 0x144a9du, 0xcu + s.gp[3], 4, halo2::native_tu15_x87::single_spill(s.fp.st(0), s.fp.status)); s.fp.pop();
    s.xmm[2] = _mm_mul_ss(_mm_sub_ss(_mm_set_ss(f(r(s.memory, 0x14u + s.gp[1], 4))), _mm_set_ss(f(r(s.memory, 0x1cu + s.gp[1], 4)))), s.xmm[0]);
    w(s.memory, s.observe, 0x144aaeu, s.gp[3], 4, u(_mm_cvtss_f32(s.xmm[2])));
    s.xmm[2] = _mm_mul_ss(_mm_sub_ss(_mm_set_ss(f(r(s.memory, 0x18u + s.gp[1], 4))), _mm_set_ss(f(r(s.memory, 8u + s.gp[1], 4)))), s.xmm[0]);
    w(s.memory, s.observe, 0x144ac0u, 4u + s.gp[3], 4, u(_mm_cvtss_f32(s.xmm[2])));
    s.xmm[2] = _mm_mul_ss(_mm_sub_ss(_mm_set_ss(f(r(s.memory, 4u + s.gp[1], 4))), _mm_set_ss(f(r(s.memory, 0xcu + s.gp[1], 4)))), s.xmm[0]);
    w(s.memory, s.observe, 0x144ad3u, 8u + s.gp[3], 4, u(_mm_cvtss_f32(s.xmm[2])));
    goto L144bb5;
L144add:
    s.xmm[0] = _mm_set_ss(f(r(s.memory, 0x10u + s.gp[1], 4)));
    s.push(0x144ae2u, s.gp[5]); s.push(0x144ae3u, s.gp[6]); s.set(6, s.flags.logic(0u, 4), 4, 0);
    s.flags.scalar_compare(s.xmm[0], _mm_set_ss(f(r(s.memory, s.gp[1], 4))), false);
    s.push(0x144ae9u, s.gp[7]);
    if (!(s.flags.cf || s.flags.zf)) s.set(6, 1u, 4, 0);
    s.xmm[0] = _mm_set_ss(f(r(s.memory, 0x20u + s.gp[1], 4)));
    s.set(0, s.flags.shift(s.gp[6], 4u, 4), 4, 0);
    s.flags.scalar_compare(s.xmm[0], _mm_set_ss(f(r(s.memory, s.gp[0] + s.gp[1], 4))), false);
    if (!(s.flags.cf || s.flags.zf)) s.set(6, 2u, 4, 0);
    s.set(0, 1u + s.gp[6], 4, 0); s.gp[2] = si(s.gp[0]) < 0 ? 0xffffffffu : 0u; s.set(7, 3u, 4, 0); s.quotient(s.gp[7], true);
    s.set(0, 2u + s.gp[6], 4, 0); s.set(5, 3u, 4, 0); s.xmm[0] = _mm_set_ss(f(r(s.memory, 0x46a130u, 4)));
    s.set(7, s.gp[2], 4, 0); s.gp[2] = si(s.gp[0]) < 0 ? 0xffffffffu : 0u; s.quotient(s.gp[5], true);
    s.set(0, s.flags.shift(s.gp[6], 4u, 4), 4, 0); s.set(5, s.flags.shift(s.gp[7], 4u, 4), 4, 0);
    s.fp.push(ext(f(r(s.memory, s.gp[0] + s.gp[1], 4)))); s.fp.status &= ~0x200u;
    s.fp.st(0) = sub(s.fp.st(0), ext(f(r(s.memory, s.gp[1] + s.gp[5], 4))));
    s.set(0, s.flags.shift(s.gp[2], 4u, 4), 4, 0);
    s.fp.st(0) = sub(s.fp.st(0), ext(f(r(s.memory, s.gp[0] + s.gp[1], 4))));
    s.set(0, s.gp[7] + s.gp[7] * 2u, 4, 0); s.set(0, s.flags.plus(s.gp[0], s.gp[2], 4), 4, 0);
    s.set(5, s.gp[2] + s.gp[2] * 2u, 4, 0);
    s.fp.st(0) = add(s.fp.st(0), ext(f(r(s.memory, 0x46a0d0u, 4))));
    s.set(5, s.flags.plus(s.gp[5], s.gp[7], 4), 4, 0);
    s.fp.st(0) = halo2::physics_solver_detail::root(s.fp.st(0)); s.fp.st(0) = mul(s.fp.st(0), ext(f(r(s.memory, 0x46a0ccu, 4))));
    w(s.memory, s.observe, 0x144b56u, 0xcu + s.gp[4], 4, halo2::native_tu15_x87::single_spill(s.fp.st(0), s.fp.status));
    s.xmm[0] = _mm_div_ss(s.xmm[0], _mm_set_ss(f(r(s.memory, 0xcu + s.gp[4], 4))));
    w(s.memory, s.observe, 0x144b60u, s.gp[3] + s.gp[6] * 4u, 4, halo2::native_tu15_x87::single_spill(s.fp.st(0), s.fp.status)); s.fp.pop();
    s.xmm[2] = _mm_mul_ss(_mm_sub_ss(_mm_set_ss(f(r(s.memory, s.gp[1] + s.gp[0] * 4u, 4))), _mm_set_ss(f(r(s.memory, s.gp[1] + s.gp[5] * 4u, 4)))), s.xmm[0]);
    w(s.memory, s.observe, 0x144b71u, 0xcu + s.gp[3], 4, u(_mm_cvtss_f32(s.xmm[2])));
    s.set(0, s.gp[6] + s.gp[6] * 2u, 4, 0); s.set(5, s.gp[0] + s.gp[7], 4, 0);
    s.xmm[2] = _mm_set_ss(f(r(s.memory, s.gp[1] + s.gp[5] * 4u, 4)));
    s.set(0, s.gp[7] + s.gp[7] * 2u, 4, 0); s.set(0, s.flags.plus(s.gp[0], s.gp[6], 4), 4, 0);
    s.xmm[2] = _mm_mul_ss(_mm_add_ss(s.xmm[2], _mm_set_ss(f(r(s.memory, s.gp[1] + s.gp[0] * 4u, 4)))), s.xmm[0]);
    w(s.memory, s.observe, 0x144b8fu, s.gp[3] + s.gp[7] * 4u, 4, u(_mm_cvtss_f32(s.xmm[2])));
    s.set(0, s.gp[6] + s.gp[6] * 2u, 4, 0); s.set(7, s.gp[0] + s.gp[2], 4, 0);
    s.xmm[2] = _mm_set_ss(f(r(s.memory, s.gp[1] + s.gp[7] * 4u, 4)));
    s.set(0, s.gp[2] + s.gp[2] * 2u, 4, 0); s.set(0, s.flags.plus(s.gp[0], s.gp[6], 4), 4, 0);
    s.xmm[2] = _mm_add_ss(s.xmm[2], _mm_set_ss(f(r(s.memory, s.gp[1] + s.gp[0] * 4u, 4))));
    s.set(7, s.pop(), 4, 0); s.set(6, s.pop(), 4, 0);
    s.xmm[2] = _mm_mul_ss(s.xmm[2], s.xmm[0]);
    w(s.memory, s.observe, 0x144bafu, s.gp[3] + s.gp[2] * 4u, 4, u(_mm_cvtss_f32(s.xmm[2])));
    s.set(5, s.pop(), 4, 0);
L144bb5:
    s.flags.scalar_compare(s.xmm[1], _mm_set_ss(f(r(s.memory, 0xcu + s.gp[3], 4))), false);
    s.set(0, s.gp[3], 4, 0);
    if (!(s.flags.cf || s.flags.zf)) {
        s.xmm[0] = _mm_sub_ss(s.xmm[1], _mm_set_ss(f(r(s.memory, 0xcu + s.gp[3], 4))));
        w(s.memory, s.observe, 0x144bc5u, 0xcu + s.gp[3], 4, u(_mm_cvtss_f32(s.xmm[0])));
        s.xmm[0] = _mm_sub_ss(s.xmm[1], _mm_set_ss(f(r(s.memory, s.gp[3], 4))));
        w(s.memory, s.observe, 0x144bd1u, s.gp[3], 4, u(_mm_cvtss_f32(s.xmm[0])));
        s.xmm[0] = _mm_sub_ss(s.xmm[1], _mm_set_ss(f(r(s.memory, 4u + s.gp[3], 4))));
        s.xmm[1] = _mm_sub_ss(s.xmm[1], _mm_set_ss(f(r(s.memory, 8u + s.gp[3], 4))));
        w(s.memory, s.observe, 0x144be2u, 4u + s.gp[3], 4, u(_mm_cvtss_f32(s.xmm[0])));
        w(s.memory, s.observe, 0x144be7u, 8u + s.gp[3], 4, u(_mm_cvtss_f32(s.xmm[1])));
    }
    s.set(1, s.pop(), 4, 0);
    if (s.services.instruction) s.services.instruction(0x144bedu);
    s.pop();
}

void ref_83050(WState &s) {
    s.set(1, r(s.memory, 0x4ecc1cu, 4), 4, 0);
    s.set(1, r(s.memory, 0x16cu + s.gp[1], 4), 4, 0);
    s.flags.minus(s.gp[1], 0xffffffffu, 4);
    s.push(0x8305fu, s.gp[5]); s.set(5, r(s.memory, 8u + s.gp[4], 2), 2, 0);
    s.push(0x83065u, s.gp[6]); s.push(0x83066u, s.gp[7]);
    s.set(7, r(s.memory, 0x474c94u, 4), 4, 0);
    s.set(2, r(s.memory, s.gp[7], 4), 4, 0);
    s.set(6, r(s.memory, 4u + s.gp[7], 4), 4, 0);
    s.set(7, r(s.memory, 8u + s.gp[7], 4), 4, 0);
    if (!s.flags.zf) {
        s.set(1, s.flags.logic(s.gp[1] & 0xffffu, 4), 4, 0);
        s.push(0x8307du, s.gp[3]);
        s.set(3, r(s.memory, 0x4f0414u, 4), 4, 0);
        s.set(1, s.flags.shift(s.gp[1], 4u, 4), 4, 0);
        s.flags.logic(s.reg(5, 2, 0), 2);
        s.set(1, r(s.memory, 8u + s.gp[1] + s.gp[3], 4), 4, 0);
        s.set(3, r(s.memory, 4u + s.gp[1], 4), 4, 0);
        if (s.flags.sf == s.flags.of) {
            s.set(1, sext(s.reg(5, 2, 0), 2), 4, 0);
            s.flags.minus(s.gp[1], r(s.memory, 0x10u + s.gp[3], 4), 4);
            if (s.flags.sf != s.flags.of) {
                s.set(2, s.gp[1] + s.gp[1] * 2u, 4, 0);
                s.set(1, r(s.memory, 0x14u + s.gp[3], 4), 4, 0);
                s.set(2, s.gp[1] + s.gp[2] * 4u, 4, 0);
                s.set(1, s.gp[2], 4, 0);
                s.set(2, r(s.memory, s.gp[1], 4), 4, 0);
                s.set(6, r(s.memory, 4u + s.gp[1], 4), 4, 0);
                s.set(7, r(s.memory, 8u + s.gp[1], 4), 4, 0);
            }
        }
        s.set(3, s.pop(), 4, 0);
    }
    s.set(1, s.gp[0], 4, 0);
    w(s.memory, s.observe, 0x830b1u, s.gp[1], 4, s.gp[2]);
    w(s.memory, s.observe, 0x830b3u, 4u + s.gp[1], 4, s.gp[6]);
    w(s.memory, s.observe, 0x830b6u, 8u + s.gp[1], 4, s.gp[7]);
    s.set(7, s.pop(), 4, 0); s.set(6, s.pop(), 4, 0); s.set(5, s.pop(), 4, 0);
    if (s.services.instruction) s.services.instruction(0x830bcu);
    s.pop(); s.gp[4] += 4u;
}

void ref_11e850(WState &s) {
    s.set(1, r(s.memory, 4u + s.gp[1], 2), 2, 0);
    s.set(0, s.flags.logic(0u, 1), 1, 0);
    s.flags.minus(s.reg(1, 2, 0), 0xffffffffu, 2);
    s.push(0x11e85au, s.gp[5]); s.set(5, r(s.memory, 8u + s.gp[4], 4), 4, 0);
    if (s.flags.zf) goto L11e8da;
    s.set(1, sext(s.reg(1, 2, 0), 2), 4, 0);
    s.set(1, s.flags.product(s.gp[1], 0xb0u), 4, 0);
    s.push(0x11e86au, s.gp[6]);
    s.set(6, r(s.memory, 0x4ecc18u, 4), 4, 0);
    s.set(1, s.flags.plus(s.gp[1], r(s.memory, 0xa0u + s.gp[6], 4), 4), 4, 0);
    s.set(1, r(s.memory, 0x70u + s.gp[1], 1), 1, 0);
    s.flags.minus(s.reg(1, 1, 0), 0xffu, 1); if (s.flags.zf) goto L11e8d9;
    s.set(6, r(s.memory, 0x68u + s.gp[6], 4), 4, 0);
    s.set(2, s.flags.logic(0u, 4), 4, 0); s.set(2, s.reg(1, 1, 0), 1, 0);
    s.set(2, s.flags.logic(s.gp[2] & 0x7fu, 4), 4, 0);
    s.set(2, s.gp[2] + s.gp[2] * 2u, 4, 0);
    s.set(2, s.gp[6] + s.gp[2] * 8u, 4, 0);
    s.set(6, r(s.memory, 2u + s.gp[2], 2), 2, 0);
    s.flags.minus(s.reg(6, 2, 0), 0xffffffffu, 2); if (s.flags.zf) goto L11e8d9;
    s.flags.logic(s.reg(1, 1, 0), 1); if (!s.flags.sf) goto L11e8cf;
    s.xmm[0] = _mm_mul_ss(_mm_set_ss(f(r(s.memory, 0xcu + s.gp[2], 4))), _mm_set_ss(f(r(s.memory, 8u + s.gp[7], 4))));
    s.xmm[1] = _mm_mul_ss(_mm_set_ss(f(r(s.memory, 8u + s.gp[2], 4))), _mm_set_ss(f(r(s.memory, 4u + s.gp[7], 4))));
    s.xmm[0] = _mm_add_ss(s.xmm[0], s.xmm[1]);
    s.xmm[1] = _mm_mul_ss(_mm_set_ss(f(r(s.memory, 4u + s.gp[2], 4))), _mm_set_ss(f(r(s.memory, s.gp[7], 4))));
    s.xmm[0] = _mm_sub_ss(_mm_add_ss(s.xmm[0], s.xmm[1]), _mm_set_ss(f(r(s.memory, 0x10u + s.gp[2], 4))));
    s.xmm[1] = _mm_xor_ps(s.xmm[1], s.xmm[1]);
    s.flags.scalar_compare(s.xmm[1], s.xmm[0], false);
    if (s.flags.cf || s.flags.zf) goto L11e8d9;
L11e8cf:
    s.flags.logic(s.gp[5], 4); s.set(0, 1u, 1, 0);
    if (!s.flags.zf) w(s.memory, s.observe, 0x11e8d5u, s.gp[5], 2, s.reg(6, 2, 0));
L11e8d9:
    s.set(6, s.pop(), 4, 0);
L11e8da:
    s.set(5, s.pop(), 4, 0);
    if (s.services.instruction) s.services.instruction(0x11e8dbu);
    s.pop(); s.gp[4] += 4u;
}

void ref_cfb40(WState &s) {
    s.set(1, r(s.memory, 0x4ecbd0u, 4), 4, 0);
    s.set(2, r(s.memory, 0x44u + s.gp[1], 4), 4, 0);
    s.set(0, s.flags.logic(s.gp[0] & 0xffffu, 4), 4, 0);
    s.set(0, s.gp[0] + s.gp[0] * 2u, 4, 0);
    s.set(1, r(s.memory, 8u + s.gp[2] + s.gp[0] * 4u, 4), 4, 0);
    s.push(0xcfb55u, s.gp[3]);
    s.set(3, r(s.memory, 0x212u + s.gp[1], 1), 1, 0);
    s.set(2, s.flags.logic(s.reg(2, 1, 0) | 0xffu, 1), 1, 0);
    s.set(0, s.flags.logic(0u, 1), 1, 0);
    s.flags.minus(s.reg(3, 1, 0), s.reg(2, 1, 0), 1);
    if (!s.flags.zf) {
        s.flags.minus(r(s.memory, 0x213u + s.gp[1], 1), s.reg(2, 1, 0), 1);
        if (!s.flags.zf) s.set(0, 1u, 1, 0);
    }
    s.set(3, s.pop(), 4, 0);
    if (s.services.instruction) s.services.instruction(0xcfb70u);
    s.pop();
}

void ref_13f620(WState &s) {
    s.set(1, r(s.memory, 0x51df50u, 4), 4, 0);
    s.set(0, s.flags.logic(0u, 1), 1, 0);
    s.flags.logic(s.gp[1], 4);
    if (!s.flags.zf) s.set(0, r(s.memory, 5u + s.gp[1], 1), 1, 0);
    if (s.services.instruction) s.services.instruction(0x13f62fu);
    s.pop();
}

void ref_1a87f0(WState &s) {
    s.set(2, r(s.memory, 0x4f54f4u, 4), 4, 0);
    w(s.memory, s.observe, 0x1a87f6u, 0xcu + s.gp[1], 4, s.gp[0]);
    s.set(2, r(s.memory, 0x44u + s.gp[2], 4), 4, 0);
    s.set(0, s.flags.logic(s.gp[0] & 0xffffu, 4), 4, 0);
    s.set(0, s.flags.product(s.gp[0], 0x21cu), 4, 0);
    s.set(0, sext(r(s.memory, 0xc0u + s.gp[0] + s.gp[2], 1), 1), 4, 0);
    w(s.memory, s.observe, 0x1a880fu, 0x10u + s.gp[1], 4, s.gp[0]);
    if (s.services.instruction) s.services.instruction(0x1a8812u);
    s.pop();
}

void ref_e8f10_fast(WState &s) {
    s.set(2, r(s.memory, 0x4ecbd0u, 4), 4, 0);
    s.set(2, r(s.memory, 0x44u + s.gp[2], 4), 4, 0);
    s.set(0, s.flags.logic(s.gp[1] & 0xffffu, 4), 4, 0);
    s.set(0, s.gp[0] + s.gp[0] * 2u, 4, 0);
    s.set(0, r(s.memory, 8u + s.gp[2] + s.gp[0] * 4u, 4), 4, 0);
    s.push(0xe8f27u, s.gp[6]);
    s.set(6, sext(r(s.memory, 0x346u + s.gp[0], 2), 2), 4, 0);
    s.set(6, s.flags.plus(s.gp[6], s.gp[0], 4), 4, 0);
    s.set(0, r(s.memory, 0x473d28u + s.gp[7] * 4u, 4), 4, 0);
    s.set(0, r(s.memory, 0xcu + s.gp[0], 4), 4, 0);
    s.flags.logic(s.gp[0], 4);
    if (!s.flags.zf) std::exit(2);
    s.set(1, s.flags.logic(s.gp[7] & 0x1fu, 4), 4, 0);
    s.set(2, s.flags.shift(1u, s.reg(1, 1, 0), 4), 4, 0);
    s.set(0, s.flags.right(s.gp[7], 5u, 4, true), 4, 0);
    s.set(1, r(s.memory, 4u + s.gp[6] + s.gp[0] * 4u, 4), 4, 0);
    s.set(0, 4u + s.gp[6] + s.gp[0] * 4u, 4, 0);
    s.set(2, ~s.gp[2], 4, 0);
    s.set(1, s.flags.logic(s.gp[1] & s.gp[2], 4), 4, 0);
    w(s.memory, s.observe, 0xe8f60u, s.gp[0], 4, s.gp[1]);
    s.set(6, s.pop(), 4, 0);
    if (s.services.instruction) s.services.instruction(0xe8f63u);
    s.pop();
}

void ref_1aa2b0(WState &s) {
    s.push(0x1aa2b0u, s.gp[3]); s.set(3, r(s.memory, 0x4ecc20u, 4), 4, 0);
    s.flags.logic(s.gp[3], 4);
    s.push(0x1aa2b9u, s.gp[6]); s.push(0x1aa2bau, s.gp[7]);
    s.set(7, r(s.memory, 0x474c70u, 4), 4, 0);
    s.set(2, r(s.memory, s.gp[7], 4), 4, 0);
    s.set(6, r(s.memory, 4u + s.gp[7], 4), 4, 0);
    s.set(7, r(s.memory, 8u + s.gp[7], 4), 4, 0);
    if (!s.flags.zf) {
        s.flags.logic(s.gp[1], 4);
        s.set(3, r(s.memory, 0x4ecc1cu, 4), 4, 0);
        if (s.flags.sf == s.flags.of) {
            s.flags.minus(s.gp[1], r(s.memory, 0x160u + s.gp[3], 4), 4);
            if (s.flags.sf != s.flags.of) {
                s.set(2, r(s.memory, 0x164u + s.gp[3], 4), 4, 0);
                s.set(1, s.gp[1] + s.gp[1] * 2u, 4, 0);
                s.set(1, s.gp[2] + s.gp[1] * 4u, 4, 0);
                s.set(2, r(s.memory, s.gp[1], 4), 4, 0);
                s.set(6, r(s.memory, 4u + s.gp[1], 4), 4, 0);
                s.set(7, r(s.memory, 8u + s.gp[1], 4), 4, 0);
            }
        }
    }
    s.set(1, s.gp[0], 4, 0);
    w(s.memory, s.observe, 0x1aa2f3u, s.gp[1], 4, s.gp[2]);
    w(s.memory, s.observe, 0x1aa2f5u, 4u + s.gp[1], 4, s.gp[6]);
    w(s.memory, s.observe, 0x1aa2f8u, 8u + s.gp[1], 4, s.gp[7]);
    s.set(7, s.pop(), 4, 0); s.set(6, s.pop(), 4, 0); s.set(3, s.pop(), 4, 0);
    if (s.services.instruction) s.services.instruction(0x1aa2feu);
    s.pop();
}

void ref_13b360(WState &s) {
    s.set(1, r(s.memory, 0x4f3218u, 4), 4, 0);
    s.set(2, r(s.memory, 0xcu + s.gp[1], 1), 1, 0);
    s.set(0, s.flags.logic(0u, 1), 1, 0);
    s.flags.minus(s.reg(2, 1, 0), 4u, 1);
    if (s.flags.zf) s.set(0, 1u, 1, 0);
    if (s.services.instruction) s.services.instruction(0x13b372u);
    s.pop();
}

void ref_150990(WState &s) {
    s.set(0, s.flags.logic(s.gp[0] | 0xffffffffu, 4), 4, 0);
    s.flags.minus(s.gp[1], 0xffffffffu, 4);
    if (!s.flags.zf) {
        s.set(0, r(s.memory, 0x4f54f0u, 4), 4, 0);
        s.set(0, r(s.memory, 0xcu + s.gp[0] + s.gp[1] * 4u, 4), 4, 0);
    }
    if (s.services.instruction) s.services.instruction(0x1509a1u);
    s.pop();
}
} // namespace

int main() {
    std::mt19937 rng(0x21261222u);
    int diff = 0, ref_tests = 0;

    // 1. 0x0b1e80 (network_event_fast)
    for (int t = 0; t < 150; ++t) {
        Harness hr, hd; hr.init_services(); hd.init_services();
        static constexpr std::int8_t modes[] = {-1, 0, 1, 2, 3, 4, 6, 7};
        const std::uint8_t mode = static_cast<std::uint8_t>(modes[t % 8]);
        for (auto *h : {&hr, &hd}) {
            h->mount_page(stack, 0x2000u); h->mount_page(0x4f3000u); h->mount_page(0x300000u);
            h->put32(0x4f3218u, 0x300000u); h->put8(0x30000cu, mode);
        }
        const Word sp = stack + 0x1000u + (Word(rng()) & 0xfcu), site = 0xb1000u + Word(t), resume = site + 5u;
        Abi abi = make_abi(rng, sp, t % 8);
        WState sr(hr.bank, hr.empty_obs, hr.services, Image::TitleUpdate15); sr.load(abi);
        WState sd(hd.bank, hd.empty_obs, hd.services, Image::TitleUpdate15); sd.load(abi);
        sr.push(site, resume); ref_b1e80_fast(sr);
        halo2::native_frame_network_event_fast::Scope<Harness> sc(hd.owner(), hd.services, hd);
        MockPort p{sd, sd.gp, sd.flags, &hd.pc};
        if (!halo2::native_frame_network_event_fast::transfer_port(p, site, resume)) return 1;
        assert_eq("0x0b1e80", sr.save(), sd.save(), hr.pc, hd.pc, hr, hd, {{stack, 0x2000u}});
        ++diff;
    }

    // 2. 0x166a80 (crc32_update_fast)
    for (int t = 0; t < 150; ++t) {
        Harness hr, hd; hr.init_services(); hd.init_services();
        const Word buf = 0x300100u, crc_ptr = 0x300400u;
        const std::int32_t len = (t % 5 == 0) ? 0 : (t % 5 == 1) ? -3 : int(1 + (rng() % 64));
        const Word init_crc = Word(rng());
        std::vector<std::uint8_t> data(64);
        for (auto &b : data) b = std::uint8_t(rng());
        for (auto *h : {&hr, &hd}) {
            h->mount_page(stack, 0x2000u); h->mount_page(0x56e000u, 0x2000u); h->mount_page(0x300000u);
            h->put8(0x56e225u, 1u);
            for (Word i = 0; i < 256u; ++i) {
                Word c = i;
                for (int k = 0; k < 8; ++k) c = (c & 1u) ? (0xedb88320u ^ (c >> 1u)) : (c >> 1u);
                h->put32(0x56e258u + i * 4u, c);
            }
            for (int i = 0; i < 64; ++i) h->put8(buf + Word(i), data[i]);
            h->put32(crc_ptr, init_crc);
        }
        const Word sp = stack + 0x1000u + (Word(rng()) & 0xfcu), site = 0x166000u + Word(t), resume = site + 5u;
        hr.put32(sp, crc_ptr); hd.put32(sp, crc_ptr);
        Abi abi = make_abi(rng, sp, t % 8); abi.gp[0] = buf; abi.gp[7] = Word(len);
        WState sr(hr.bank, hr.empty_obs, hr.services, Image::TitleUpdate15); sr.load(abi);
        WState sd(hd.bank, hd.empty_obs, hd.services, Image::TitleUpdate15); sd.load(abi);
        sr.push(site, resume); ref_166a80_fast(sr);
        halo2::native_frame_crc32_update_fast::Scope<Harness> sc(hd.owner(), hd.services, hd);
        MockPort p{sd, sd.gp, sd.flags, &hd.pc};
        if (!halo2::native_frame_crc32_update_fast::transfer_port(p, site, resume)) return 1;
        assert_eq("0x166a80", sr.save(), sd.save(), hr.pc, hd.pc, hr, hd, {{stack, 0x2000u}, {crc_ptr, 4u}});
        ++diff;
    }

    // 3. 0x19b1d0 (game_stat_dual_add)
    for (int t = 0; t < 200; ++t) {
        Harness hr, hd; hr.init_services(); hd.init_services();
        const std::uint8_t en = (t % 7 == 0) ? 0u : 1u, dis = (t % 7 == 1) ? 1u : 0u;
        const Word stat_id = Word(rng() % 32u);
        const Word p_id = (t % 4 == 0) ? 0xffffffffu : Word(rng() % 4u);
        const Word t_id = (t % 5 == 0) ? 0xffffffffu : Word(rng() % 4u);
        const std::uint16_t lo = std::uint16_t(rng() % 100u), hi = std::uint16_t(lo + (rng() % 500u));
        const std::uint16_t cur_p = std::uint16_t(rng()), cur_t = std::uint16_t(rng());
        const Word delta = Word(int(rng() % 801) - 400);
        for (auto *h : {&hr, &hd}) {
            h->mount_page(stack, 0x2000u); h->mount_page(0x51d000u, 0x7000u); h->mount_page(0x47a000u, 0x2000u);
            h->put8(0x51dfa0u, en); h->put8(0x51dfa1u, dis);
            h->put16(0x47a388u + stat_id * 16u, lo); h->put16(0x47a38au + stat_id * 16u, hi);
            if (p_id != 0xffffffffu) h->put16(0x51eef4u + (p_id * 0x1b5u + stat_id) * 2u, cur_p);
            if (t_id != 0xffffffffu) h->put16(0x522994u + (t_id * 0x2du + stat_id) * 2u, cur_t);
        }
        const Word sp = stack + 0x1000u + (Word(rng()) & 0xfcu), site = 0x19b000u + Word(t), resume = site + 5u;
        hr.put32(sp, delta); hd.put32(sp, delta);
        Abi abi = make_abi(rng, sp, t % 8); abi.gp[0] = p_id; abi.gp[1] = stat_id; abi.gp[2] = t_id;
        WState sr(hr.bank, hr.empty_obs, hr.services, Image::TitleUpdate15); sr.load(abi);
        WState sd(hd.bank, hd.empty_obs, hd.services, Image::TitleUpdate15); sd.load(abi);
        sr.push(site, resume); ref_19b1d0(sr);
        halo2::native_frame_game_stat_dual_add::Scope<Harness> sc(hd.owner(), hd.services, hd);
        MockPort p{sd, sd.gp, sd.flags, &hd.pc};
        if (!halo2::native_frame_game_stat_dual_add::transfer_port(p, site, resume)) return 1;
        assert_eq("0x19b1d0", sr.save(), sd.save(), hr.pc, hd.pc, hr, hd, {{stack, 0x2000u}, {0x51e000u, 0x6000u}});
        ++diff;
    }

    // 4. 0x1d8b90 (body_transform_copy_fast)
    for (int t = 0; t < 150; ++t) {
        Harness hr, hd; hr.init_services(); hd.init_services();
        const Word obj = 0x300000u, arr = 0x300200u, ent = 0x300600u, body = 0x300800u, dst = 0x301000u;
        const Word idx = Word(t % 4);
        std::array<float, 16> mat{};
        for (auto &x : mat) x = rand_f(rng) * 10.0f;
        const Word flags_w = Word(rng()) & ~0x40u;
        for (auto *h : {&hr, &hd}) {
            h->mount_page(stack, 0x2000u); h->mount_page(0x300000u, 0x2000u); h->mount_page(0x46a000u);
            h->putf(0x46a0d0u, 1.0f);
            h->put32(obj + 4u, flags_w);
            h->put32(obj + 0x70u, arr);
            h->put32(arr + ((idx * 3u) << 5u) + 0x40u, ent);
            h->put32(ent + 0x3cu, body);
            for (int i = 0; i < 16; ++i) h->putf(body + 0x80u + Word(i * 4), mat[i]);
        }
        const Word sp = stack + 0x1000u + (Word(rng()) & 0xfcu), site = 0x1d8000u + Word(t), resume = site + 5u;
        Abi abi = make_abi(rng, sp, t % 8); abi.gp[0] = idx; abi.gp[1] = obj; abi.gp[6] = dst;
        WState sr(hr.bank, hr.empty_obs, hr.services, Image::TitleUpdate15); sr.load(abi);
        WState sd(hd.bank, hd.empty_obs, hd.services, Image::TitleUpdate15); sd.load(abi);
        sr.push(site, resume); ref_1d8b90_fast(sr);
        halo2::native_frame_body_transform_copy_fast::Scope<Harness> sc(hd.owner(), hd.services, hd);
        MockPort p{sd, sd.gp, sd.flags, &hd.pc};
        if (!halo2::native_frame_body_transform_copy_fast::transfer_port(p, site, resume)) return 1;
        assert_eq("0x1d8b90", sr.save(), sd.save(), hr.pc, hd.pc, hr, hd, {{stack, 0x2000u}, {dst, 0x34u}});
        ++diff;
    }

    // 5. 0x32a8ed (wcsncpy_crt) & 6. 0x1425a0 (wcsncpy_terminate)
    for (int t = 0; t < 150; ++t) {
        Harness hr, hd; hr.init_services(); hd.init_services();
        const Word dst = 0x300100u, src = 0x300400u;
        const Word count = (t % 6 == 0) ? 0u : (t % 6 == 1) ? 1u : (1u + (rng() % 24u));
        const Word slen = rng() % 20u;
        std::vector<std::uint16_t> wsrc(32, 0u);
        for (Word i = 0; i < slen; ++i) wsrc[i] = std::uint16_t(0x41u + (rng() % 26u));
        for (auto *h : {&hr, &hd}) {
            h->mount_page(stack, 0x2000u); h->mount_page(0x300000u);
            for (int i = 0; i < 32; ++i) {
                h->put16(src + Word(i * 2), wsrc[i]);
                h->put16(dst + Word(i * 2), 0xbeefu);
            }
        }
        const Word sp = stack + 0x1000u + (Word(rng()) & 0xfcu), site = 0x32a000u + Word(t), resume = site + 5u;
        for (auto *h : {&hr, &hd}) {
            h->put32(sp, dst); h->put32(sp + 4u, src); h->put32(sp + 8u, count);
        }
        Abi abi = make_abi(rng, sp, t % 8);
        WState sr(hr.bank, hr.empty_obs, hr.services, Image::TitleUpdate15); sr.load(abi);
        WState sd(hd.bank, hd.empty_obs, hd.services, Image::TitleUpdate15); sd.load(abi);
        sr.push(site, resume); ref_32a8ed(sr);
        halo2::native_frame_wcsncpy_crt::Scope<Harness> sc(hd.owner(), hd.services, hd);
        MockPort p{sd, sd.gp, sd.flags, &hd.pc};
        if (!halo2::native_frame_wcsncpy_crt::transfer_port(p, site, resume)) return 1;
        assert_eq("0x32a8ed", sr.save(), sd.save(), hr.pc, hd.pc, hr, hd, {{stack, 0x2000u}, {dst, 64u}});
        ++diff;
    }
    for (int t = 0; t < 150; ++t) {
        Harness hr, hd; hr.init_services(); hd.init_services();
        const Word dst = 0x300100u, src = 0x300400u;
        const Word cap = 1u + (rng() % 24u), slen = rng() % 20u;
        std::vector<std::uint16_t> wsrc(32, 0u);
        for (Word i = 0; i < slen; ++i) wsrc[i] = std::uint16_t(0x41u + (rng() % 26u));
        for (auto *h : {&hr, &hd}) {
            h->mount_page(stack, 0x2000u); h->mount_page(0x300000u);
            for (int i = 0; i < 32; ++i) {
                h->put16(src + Word(i * 2), wsrc[i]);
                h->put16(dst + Word(i * 2), 0xbeefu);
            }
        }
        const Word sp = stack + 0x1000u + (Word(rng()) & 0xfcu), site = 0x142000u + Word(t), resume = site + 5u;
        Abi abi = make_abi(rng, sp, t % 8); abi.gp[1] = src; abi.gp[6] = cap; abi.gp[7] = dst;
        WState sr(hr.bank, hr.empty_obs, hr.services, Image::TitleUpdate15); sr.load(abi);
        WState sd(hd.bank, hd.empty_obs, hd.services, Image::TitleUpdate15); sd.load(abi);
        sr.push(site, resume); ref_1425a0(sr);
        halo2::native_frame_wcsncpy_terminate::Scope<Harness> sc(hd.owner(), hd.services, hd);
        MockPort p{sd, sd.gp, sd.flags, &hd.pc};
        if (!halo2::native_frame_wcsncpy_terminate::transfer_port(p, site, resume)) return 1;
        assert_eq("0x1425a0", sr.save(), sd.save(), hr.pc, hd.pc, hr, hd, {{stack, 0x2000u}, {dst, 64u}});
        ++diff;
    }

    // 7. 0x144a60 (matrix3x3_to_quaternion) — covers trace>0 AND all 3 diagonal branches!
    for (int t = 0; t < 200; ++t) {
        Harness hr, hd; hr.init_services(); hd.init_services();
        const Word mat = 0x300100u, out = 0x300200u;
        float m[9]{};
        // Construct orthonormal rotation matrices covering all 4 Shepperd branches
        const float ang = float(t) * 0.17f;
        const float c = std::cos(ang), sn = std::sin(ang);
        switch (t % 4) {
            case 0: // trace > 0 (small rot)
                m[0]=c; m[1]=-sn; m[2]=0; m[3]=sn; m[4]=c; m[5]=0; m[6]=0; m[7]=0; m[8]=1; break;
            case 1: // m00 dominant (180 deg around X)
                m[0]=1; m[1]=0; m[2]=0; m[3]=0; m[4]=-c; m[5]=-sn; m[6]=0; m[7]=sn; m[8]=-c; break;
            case 2: // m11 dominant (180 deg around Y)
                m[0]=-c; m[1]=0; m[2]=sn; m[3]=0; m[4]=1; m[5]=0; m[6]=-sn; m[7]=0; m[8]=-c; break;
            default: // m22 dominant (180 deg around Z)
                m[0]=-c; m[1]=-sn; m[2]=0; m[3]=sn; m[4]=-c; m[5]=0; m[6]=0; m[7]=0; m[8]=1; break;
        }
        if (t % 8 >= 4) { m[0] = -m[0]; m[4] = -m[4]; } // exercise w<0 negation too
        for (auto *h : {&hr, &hd}) {
            h->mount_page(stack, 0x2000u); h->mount_page(0x300000u); h->mount_page(0x46a000u);
            h->putf(0x46a0ccu, 0.5f); h->putf(0x46a0d0u, 1.0f); h->putf(0x46a130u, 0.25f);
            for (int i = 0; i < 9; ++i) h->putf(mat + Word(i * 4), m[i]);
        }
        const Word sp = stack + 0x1000u + (Word(rng()) & 0xfcu), site = 0x144000u + Word(t), resume = site + 5u;
        Abi abi = make_abi(rng, sp, t % 8); abi.gp[1] = mat; abi.gp[3] = out;
        WState sr(hr.bank, hr.empty_obs, hr.services, Image::TitleUpdate15); sr.load(abi);
        WState sd(hd.bank, hd.empty_obs, hd.services, Image::TitleUpdate15); sd.load(abi);
        sr.push(site, resume); ref_144a60(sr);
        halo2::native_frame_matrix3x3_to_quaternion::Scope<Harness> sc(hd.owner(), hd.services, hd);
        MockPort p{sd, sd.gp, sd.flags, &hd.pc};
        if (!halo2::native_frame_matrix3x3_to_quaternion::transfer_port(p, site, resume)) return 1;
        assert_eq("0x144a60", sr.save(), sd.save(), hr.pc, hd.pc, hr, hd, {{stack, 0x2000u}, {out, 0x10u}});
        ++diff;
    }

    // 8. 0x083050 (scenario_color_lookup)
    for (int t = 0; t < 150; ++t) {
        Harness hr, hd; hr.init_services(); hd.init_services();
        const Word globals = 0x300000u, def_c = 0x300300u, tags = 0x301000u, tag_def = 0x302000u, blk = 0x302100u, elems = 0x302200u, out = 0x300400u;
        const Word tag_h = (t % 5 == 0) ? 0xffffffffu : (0x00010000u | Word(t % 8));
        const std::int16_t idx = (t % 5 == 1) ? -1 : (t % 5 == 2) ? 10 : std::int16_t(rng() % 6u);
        const Word dc0 = Word(rng()), dc1 = Word(rng()), dc2 = Word(rng());
        const Word ec0 = Word(rng()), ec1 = Word(rng()), ec2 = Word(rng());
        for (auto *h : {&hr, &hd}) {
            h->mount_page(stack, 0x2000u); h->mount_page(0x4ec000u); h->mount_page(0x474000u); h->mount_page(0x4f0000u);
            h->mount_page(0x300000u, 0x3000u);
            h->put32(0x4ecc1cu, globals); h->put32(globals + 0x16cu, tag_h);
            h->put32(0x474c94u, def_c); h->put32(def_c, dc0); h->put32(def_c + 4u, dc1); h->put32(def_c + 8u, dc2);
            h->put32(0x4f0414u, tags);
            if (tag_h != 0xffffffffu) h->put32(tags + ((tag_h & 0xffffu) << 4u) + 8u, tag_def);
            h->put32(tag_def + 4u, blk); h->put32(blk + 0x10u, 6u); h->put32(blk + 0x14u, elems);
            if (idx >= 0 && idx < 6) {
                h->put32(elems + Word(idx) * 12u, ec0);
                h->put32(elems + Word(idx) * 12u + 4u, ec1);
                h->put32(elems + Word(idx) * 12u + 8u, ec2);
            }
        }
        const Word sp = stack + 0x1000u + (Word(rng()) & 0xfcu), site = 0x83000u + Word(t), resume = site + 5u;
        hr.put32(sp, Word(std::uint16_t(idx))); hd.put32(sp, Word(std::uint16_t(idx)));
        Abi abi = make_abi(rng, sp, t % 8); abi.gp[0] = out;
        WState sr(hr.bank, hr.empty_obs, hr.services, Image::TitleUpdate15); sr.load(abi);
        WState sd(hd.bank, hd.empty_obs, hd.services, Image::TitleUpdate15); sd.load(abi);
        sr.push(site, resume); ref_83050(sr);
        halo2::native_frame_scenario_color_lookup::Scope<Harness> sc(hd.owner(), hd.services, hd);
        MockPort p{sd, sd.gp, sd.flags, &hd.pc};
        if (!halo2::native_frame_scenario_color_lookup::transfer_port(p, site, resume)) return 1;
        assert_eq("0x083050", sr.save(), sd.save(), hr.pc, hd.pc, hr, hd, {{stack, 0x2000u}, {out, 0xcu}});
        ++diff;
    }

    // 9. 0x11e850 (bsp_cluster_portal_test)
    for (int t = 0; t < 200; ++t) {
        Harness hr, hd; hr.init_services(); hd.init_services();
        const Word loc = 0x300000u, pt = 0x300040u, out = 0x300080u, bsp = 0x300100u, cl = 0x301000u, portals = 0x302000u;
        const std::uint16_t cl_idx = (t % 6 == 0) ? 0xffffu : std::uint16_t(t % 4);
        const std::uint8_t b = (t % 6 == 1) ? 0xffu : std::uint8_t(((t & 1) ? 0x80u : 0u) | (t % 5));
        const std::uint16_t val = (t % 6 == 2) ? 0xffffu : std::uint16_t(rng() & 0x7fffu);
        const Word out_arg = (t % 4 == 0) ? 0u : out;
        float pv[3] = {rand_f(rng), rand_f(rng), rand_f(rng)};
        float pl[4] = {rand_f(rng), rand_f(rng), rand_f(rng), rand_f(rng)};
        for (auto *h : {&hr, &hd}) {
            h->mount_page(stack, 0x2000u); h->mount_page(0x4ec000u); h->mount_page(0x300000u, 0x3000u);
            h->put32(0x4ecc18u, bsp); h->put32(bsp + 0xa0u, cl); h->put32(bsp + 0x68u, portals);
            h->put16(loc + 4u, cl_idx);
            for (int i = 0; i < 3; ++i) h->putf(pt + Word(i * 4), pv[i]);
            if (cl_idx != 0xffffu) h->put8(cl + Word(cl_idx) * 0xb0u + 0x70u, b);
            if (b != 0xffu) {
                const Word ent = portals + Word(b & 0x7fu) * 24u;
                h->put16(ent + 2u, val);
                for (int i = 0; i < 4; ++i) h->putf(ent + 4u + Word(i * 4), pl[i]);
            }
        }
        const Word sp = stack + 0x1000u + (Word(rng()) & 0xfcu), site = 0x11e000u + Word(t), resume = site + 5u;
        hr.put32(sp, out_arg); hd.put32(sp, out_arg);
        Abi abi = make_abi(rng, sp, t % 8); abi.gp[1] = loc; abi.gp[7] = pt;
        WState sr(hr.bank, hr.empty_obs, hr.services, Image::TitleUpdate15); sr.load(abi);
        WState sd(hd.bank, hd.empty_obs, hd.services, Image::TitleUpdate15); sd.load(abi);
        sr.push(site, resume); ref_11e850(sr);
        halo2::native_frame_bsp_cluster_portal_test::Scope<Harness> sc(hd.owner(), hd.services, hd);
        MockPort p{sd, sd.gp, sd.flags, &hd.pc};
        if (!halo2::native_frame_bsp_cluster_portal_test::transfer_port(p, site, resume)) return 1;
        assert_eq("0x11e850", sr.save(), sd.save(), hr.pc, hd.pc, hr, hd, {{stack, 0x2000u}, {out, 4u}});
        ++diff;
    }

    // 10. 0x0cfb40 (unit_seat_bytes_valid)
    for (int t = 0; t < 150; ++t) {
        Harness hr, hd; hr.init_services(); hd.init_services();
        const Word pool = 0x300000u, rows = 0x300100u, obj = 0x301000u;
        const Word obj_h = 0x00010000u | Word(t % 8);
        const std::uint8_t b0 = (t % 3 == 0) ? 0xffu : std::uint8_t(t & 7);
        const std::uint8_t b1 = (t % 4 == 0) ? 0xffu : std::uint8_t(t & 7);
        for (auto *h : {&hr, &hd}) {
            h->mount_page(stack, 0x2000u); h->mount_page(0x4ec000u); h->mount_page(0x300000u, 0x2000u);
            h->put32(0x4ecbd0u, pool); h->put32(pool + 0x44u, rows);
            h->put32(rows + (obj_h & 0xffffu) * 12u + 8u, obj);
            h->put8(obj + 0x212u, b0); h->put8(obj + 0x213u, b1);
        }
        const Word sp = stack + 0x1000u + (Word(rng()) & 0xfcu), site = 0xcfb00u + Word(t), resume = site + 5u;
        Abi abi = make_abi(rng, sp, t % 8); abi.gp[0] = obj_h;
        WState sr(hr.bank, hr.empty_obs, hr.services, Image::TitleUpdate15); sr.load(abi);
        WState sd(hd.bank, hd.empty_obs, hd.services, Image::TitleUpdate15); sd.load(abi);
        sr.push(site, resume); ref_cfb40(sr);
        halo2::native_frame_unit_seat_bytes_valid::Scope<Harness> sc(hd.owner(), hd.services, hd);
        MockPort p{sd, sd.gp, sd.flags, &hd.pc};
        if (!halo2::native_frame_unit_seat_bytes_valid::transfer_port(p, site, resume)) return 1;
        assert_eq("0x0cfb40", sr.save(), sd.save(), hr.pc, hd.pc, hr, hd, {{stack, 0x2000u}});
        ++diff;
    }

    // 11. 0x13f620 (game_globals_flag_byte)
    for (int t = 0; t < 100; ++t) {
        Harness hr, hd; hr.init_services(); hd.init_services();
        const Word ptr = (t % 3 == 0) ? 0u : 0x300100u;
        const std::uint8_t val = std::uint8_t(rng());
        for (auto *h : {&hr, &hd}) {
            h->mount_page(stack, 0x2000u); h->mount_page(0x51d000u); h->mount_page(0x300000u);
            h->put32(0x51df50u, ptr);
            if (ptr) h->put8(ptr + 5u, val);
        }
        const Word sp = stack + 0x1000u + (Word(rng()) & 0xfcu), site = 0x13f000u + Word(t), resume = site + 5u;
        Abi abi = make_abi(rng, sp, t % 8);
        WState sr(hr.bank, hr.empty_obs, hr.services, Image::TitleUpdate15); sr.load(abi);
        WState sd(hd.bank, hd.empty_obs, hd.services, Image::TitleUpdate15); sd.load(abi);
        sr.push(site, resume); ref_13f620(sr);
        halo2::native_frame_game_globals_flag_byte::Scope<Harness> sc(hd.owner(), hd.services, hd);
        MockPort p{sd, sd.gp, sd.flags, &hd.pc};
        if (!halo2::native_frame_game_globals_flag_byte::transfer_port(p, site, resume)) return 1;
        assert_eq("0x13f620", sr.save(), sd.save(), hr.pc, hd.pc, hr, hd, {{stack, 0x2000u}});
        ++diff;
    }

    // 12. 0x1a87f0 (player_team_store)
    for (int t = 0; t < 100; ++t) {
        Harness hr, hd; hr.init_services(); hd.init_services();
        const Word pool = 0x300000u, data = 0x301000u, dst = 0x300200u;
        const Word hdl = 0x00020000u | Word(t % 4);
        const std::uint8_t team = std::uint8_t(int(rng() % 10) - 2);
        for (auto *h : {&hr, &hd}) {
            h->mount_page(stack, 0x2000u); h->mount_page(0x4f5000u); h->mount_page(0x300000u, 0x3000u);
            h->put32(0x4f54f4u, pool); h->put32(pool + 0x44u, data);
            h->put8(data + (hdl & 0xffffu) * 0x21cu + 0xc0u, team);
        }
        const Word sp = stack + 0x1000u + (Word(rng()) & 0xfcu), site = 0x1a8000u + Word(t), resume = site + 5u;
        Abi abi = make_abi(rng, sp, t % 8); abi.gp[0] = hdl; abi.gp[1] = dst;
        WState sr(hr.bank, hr.empty_obs, hr.services, Image::TitleUpdate15); sr.load(abi);
        WState sd(hd.bank, hd.empty_obs, hd.services, Image::TitleUpdate15); sd.load(abi);
        sr.push(site, resume); ref_1a87f0(sr);
        halo2::native_frame_player_team_store::Scope<Harness> sc(hd.owner(), hd.services, hd);
        MockPort p{sd, sd.gp, sd.flags, &hd.pc};
        if (!halo2::native_frame_player_team_store::transfer_port(p, site, resume)) return 1;
        assert_eq("0x1a87f0", sr.save(), sd.save(), hr.pc, hd.pc, hr, hd, {{stack, 0x2000u}, {dst, 0x20u}});
        ++diff;
    }

    // 13. 0x0e8f10 (unit_action_clear_fast)
    for (int t = 0; t < 150; ++t) {
        Harness hr, hd; hr.init_services(); hd.init_services();
        const Word pool = 0x300000u, rows = 0x300100u, obj = 0x301000u, desc = 0x302000u;
        const Word unit_h = 0x00010000u | Word(t % 8);
        const Word act = Word(rng() % 64u);
        const std::uint16_t off_w = 0x400u;
        const Word old_mask = Word(rng());
        for (auto *h : {&hr, &hd}) {
            h->mount_page(stack, 0x2000u); h->mount_page(0x4ec000u); h->mount_page(0x473000u, 0x2000u);
            h->mount_page(0x300000u, 0x3000u);
            h->put32(0x4ecbd0u, pool); h->put32(pool + 0x44u, rows);
            h->put32(rows + (unit_h & 0xffffu) * 12u + 8u, obj);
            h->put16(obj + 0x346u, off_w);
            h->put32(0x473d28u + act * 4u, desc); h->put32(desc + 0xcu, 0u);
            h->put32(obj + off_w + 4u + (act >> 5u) * 4u, old_mask);
        }
        const Word sp = stack + 0x1000u + (Word(rng()) & 0xfcu), site = 0xe8f00u + Word(t), resume = site + 5u;
        Abi abi = make_abi(rng, sp, t % 8); abi.gp[1] = unit_h; abi.gp[7] = act;
        WState sr(hr.bank, hr.empty_obs, hr.services, Image::TitleUpdate15); sr.load(abi);
        WState sd(hd.bank, hd.empty_obs, hd.services, Image::TitleUpdate15); sd.load(abi);
        sr.push(site, resume); ref_e8f10_fast(sr);
        halo2::native_frame_unit_action_clear_fast::Scope<Harness> sc(hd.owner(), hd.services, hd);
        MockPort p{sd, sd.gp, sd.flags, &hd.pc};
        if (!halo2::native_frame_unit_action_clear_fast::transfer_port(p, site, resume)) return 1;
        assert_eq("0x0e8f10", sr.save(), sd.save(), hr.pc, hd.pc, hr, hd, {{stack, 0x2000u}, {obj + off_w, 0x20u}});
        ++diff;
    }

    // 14. 0x1aa2b0 (scenario_team_color_lookup)
    for (int t = 0; t < 150; ++t) {
        Harness hr, hd; hr.init_services(); hd.init_services();
        const Word globals = 0x300000u, def_c = 0x300300u, elems = 0x301000u, out = 0x300400u;
        const Word active = (t % 4 == 0) ? 0u : 1u;
        const std::int32_t idx = (t % 4 == 1) ? -1 : (t % 4 == 2) ? 10 : int(rng() % 6u);
        const Word dc0 = Word(rng()), dc1 = Word(rng()), dc2 = Word(rng());
        const Word ec0 = Word(rng()), ec1 = Word(rng()), ec2 = Word(rng());
        for (auto *h : {&hr, &hd}) {
            h->mount_page(stack, 0x2000u); h->mount_page(0x4ec000u); h->mount_page(0x474000u); h->mount_page(0x300000u, 0x2000u);
            h->put32(0x4ecc20u, active); h->put32(0x4ecc1cu, globals);
            h->put32(0x474c70u, def_c); h->put32(def_c, dc0); h->put32(def_c + 4u, dc1); h->put32(def_c + 8u, dc2);
            h->put32(globals + 0x160u, 6u); h->put32(globals + 0x164u, elems);
            if (idx >= 0 && idx < 6) {
                h->put32(elems + Word(idx) * 12u, ec0);
                h->put32(elems + Word(idx) * 12u + 4u, ec1);
                h->put32(elems + Word(idx) * 12u + 8u, ec2);
            }
        }
        const Word sp = stack + 0x1000u + (Word(rng()) & 0xfcu), site = 0x1aa000u + Word(t), resume = site + 5u;
        Abi abi = make_abi(rng, sp, t % 8); abi.gp[0] = out; abi.gp[1] = Word(idx);
        WState sr(hr.bank, hr.empty_obs, hr.services, Image::TitleUpdate15); sr.load(abi);
        WState sd(hd.bank, hd.empty_obs, hd.services, Image::TitleUpdate15); sd.load(abi);
        sr.push(site, resume); ref_1aa2b0(sr);
        halo2::native_frame_scenario_team_color_lookup::Scope<Harness> sc(hd.owner(), hd.services, hd);
        MockPort p{sd, sd.gp, sd.flags, &hd.pc};
        if (!halo2::native_frame_scenario_team_color_lookup::transfer_port(p, site, resume)) return 1;
        assert_eq("0x1aa2b0", sr.save(), sd.save(), hr.pc, hd.pc, hr, hd, {{stack, 0x2000u}, {out, 0xcu}});
        ++diff;
    }

    // 15. 0x13b360 (game_mode_is_client)
    for (int t = 0; t < 100; ++t) {
        Harness hr, hd; hr.init_services(); hd.init_services();
        const std::uint8_t mode = std::uint8_t(t % 7);
        for (auto *h : {&hr, &hd}) {
            h->mount_page(stack, 0x2000u); h->mount_page(0x4f3000u); h->mount_page(0x300000u);
            h->put32(0x4f3218u, 0x300000u); h->put8(0x30000cu, mode);
        }
        const Word sp = stack + 0x1000u + (Word(rng()) & 0xfcu), site = 0x13b000u + Word(t), resume = site + 5u;
        Abi abi = make_abi(rng, sp, t % 8);
        WState sr(hr.bank, hr.empty_obs, hr.services, Image::TitleUpdate15); sr.load(abi);
        WState sd(hd.bank, hd.empty_obs, hd.services, Image::TitleUpdate15); sd.load(abi);
        sr.push(site, resume); ref_13b360(sr);
        halo2::native_frame_game_mode_is_client::Scope<Harness> sc(hd.owner(), hd.services, hd);
        MockPort p{sd, sd.gp, sd.flags, &hd.pc};
        if (!halo2::native_frame_game_mode_is_client::transfer_port(p, site, resume)) return 1;
        assert_eq("0x13b360", sr.save(), sd.save(), hr.pc, hd.pc, hr, hd, {{stack, 0x2000u}});
        ++diff;
    }

    // 16. 0x150990 (player_datum_lookup)
    for (int t = 0; t < 100; ++t) {
        Harness hr, hd; hr.init_services(); hd.init_services();
        const Word idx = (t % 3 == 0) ? 0xffffffffu : Word(t % 16);
        const Word val = Word(rng());
        for (auto *h : {&hr, &hd}) {
            h->mount_page(stack, 0x2000u); h->mount_page(0x4f5000u); h->mount_page(0x300000u);
            h->put32(0x4f54f0u, 0x300000u);
            if (idx != 0xffffffffu) h->put32(0x30000cu + idx * 4u, val);
        }
        const Word sp = stack + 0x1000u + (Word(rng()) & 0xfcu), site = 0x150000u + Word(t), resume = site + 5u;
        Abi abi = make_abi(rng, sp, t % 8); abi.gp[1] = idx;
        WState sr(hr.bank, hr.empty_obs, hr.services, Image::TitleUpdate15); sr.load(abi);
        WState sd(hd.bank, hd.empty_obs, hd.services, Image::TitleUpdate15); sd.load(abi);
        sr.push(site, resume); ref_150990(sr);
        halo2::native_frame_player_datum_lookup::Scope<Harness> sc(hd.owner(), hd.services, hd);
        MockPort p{sd, sd.gp, sd.flags, &hd.pc};
        if (!halo2::native_frame_player_datum_lookup::transfer_port(p, site, resume)) return 1;
        assert_eq("0x150990", sr.save(), sd.save(), hr.pc, hd.pc, hr, hd, {{stack, 0x2000u}});
        ++diff;
    }

    // Refusal tests (busy paths + watching)
    {
        // 0x0b1e80 busy when mode == 5
        Harness h; h.init_services(); h.mount_page(stack, 0x2000u); h.mount_page(0x4f3000u); h.mount_page(0x300000u);
        h.put32(0x4f3218u, 0x300000u); h.put8(0x30000cu, 5u);
        Abi abi = make_abi(rng, stack + 0x1000u);
        WState s(h.bank, h.empty_obs, h.services, Image::TitleUpdate15); s.load(abi);
        halo2::native_frame_network_event_fast::Scope<Harness> sc(h.owner(), h.services, h);
        MockPort p{s, s.gp, s.flags, &h.pc};
        if (halo2::native_frame_network_event_fast::transfer_port(p, 0xb1000u, 0xb1005u)) return 1;
        ++ref_tests;
    }
    {
        // 0x166a80 busy when init flag == 0
        Harness h; h.init_services(); h.mount_page(stack, 0x2000u); h.mount_page(0x56e000u); h.mount_page(0x300000u);
        h.put8(0x56e225u, 0u); h.put32(stack + 0x1000u, 0x300400u);
        Abi abi = make_abi(rng, stack + 0x1000u);
        WState s(h.bank, h.empty_obs, h.services, Image::TitleUpdate15); s.load(abi);
        halo2::native_frame_crc32_update_fast::Scope<Harness> sc(h.owner(), h.services, h);
        MockPort p{s, s.gp, s.flags, &h.pc};
        if (halo2::native_frame_crc32_update_fast::transfer_port(p, 0x166000u, 0x166005u)) return 1;
        ++ref_tests;
    }
    {
        // 0x1d8b90 busy when bit 6 set
        Harness h; h.init_services(); h.mount_page(stack, 0x2000u); h.mount_page(0x300000u, 0x2000u); h.mount_page(0x46a000u);
        h.put32(0x300004u, 0x40u);
        Abi abi = make_abi(rng, stack + 0x1000u); abi.gp[1] = 0x300000u; abi.gp[6] = 0x301000u;
        WState s(h.bank, h.empty_obs, h.services, Image::TitleUpdate15); s.load(abi);
        halo2::native_frame_body_transform_copy_fast::Scope<Harness> sc(h.owner(), h.services, h);
        MockPort p{s, s.gp, s.flags, &h.pc};
        if (halo2::native_frame_body_transform_copy_fast::transfer_port(p, 0x1d8000u, 0x1d8005u)) return 1;
        ++ref_tests;
    }
    {
        // 0x0e8f10 busy when callback ptr != 0
        Harness h; h.init_services(); h.mount_page(stack, 0x2000u); h.mount_page(0x4ec000u); h.mount_page(0x473000u, 0x2000u);
        h.mount_page(0x300000u, 0x3000u);
        h.put32(0x4ecbd0u, 0x300000u); h.put32(0x300044u, 0x300100u); h.put32(0x300108u, 0x301000u);
        h.put32(0x473d28u, 0x302000u); h.put32(0x30200cu, 0x0e9000u);
        Abi abi = make_abi(rng, stack + 0x1000u); abi.gp[1] = 0u; abi.gp[7] = 0u;
        WState s(h.bank, h.empty_obs, h.services, Image::TitleUpdate15); s.load(abi);
        halo2::native_frame_unit_action_clear_fast::Scope<Harness> sc(h.owner(), h.services, h);
        MockPort p{s, s.gp, s.flags, &h.pc};
        if (halo2::native_frame_unit_action_clear_fast::transfer_port(p, 0xe8f00u, 0xe8f05u)) return 1;
        ++ref_tests;
    }
    {
        // watching refusal on 0x19b1d0, 0x144a60, 0x1425a0
        Harness h; h.init_services(); h.mount_page(stack, 0x2000u); h.mount_page(0x300000u, 0x2000u);
        h.watching = true;
        Abi abi = make_abi(rng, stack + 0x1000u); abi.gp[1] = 0x300100u; abi.gp[3] = 0x300200u; abi.gp[6] = 8u; abi.gp[7] = 0x300300u;
        WState s(h.bank, h.empty_obs, h.services, Image::TitleUpdate15); s.load(abi);
        halo2::native_frame_game_stat_dual_add::Scope<Harness> sc1(h.owner(), h.services, h);
        halo2::native_frame_matrix3x3_to_quaternion::Scope<Harness> sc2(h.owner(), h.services, h);
        halo2::native_frame_wcsncpy_terminate::Scope<Harness> sc3(h.owner(), h.services, h);
        MockPort p{s, s.gp, s.flags, &h.pc};
        if (halo2::native_frame_game_stat_dual_add::transfer_port(p, 0x19b000u, 0x19b005u)) return 1;
        if (halo2::native_frame_matrix3x3_to_quaternion::transfer_port(p, 0x144000u, 0x144005u)) return 1;
        if (halo2::native_frame_wcsncpy_terminate::transfer_port(p, 0x142000u, 0x142005u)) return 1;
        ref_tests += 3;
    }

    std::printf("PASS wave21: %d differential, %d refusal\n", diff, ref_tests);
    return 0;
}
