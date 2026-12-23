// Differential + refusal + sanitizer test suite for Wave 20 native frame direct transfers:
//   1.  native_frame_havok_static_addr_check     (0x283450, RET 0)
//   2.  native_frame_mp_variant_property         (0x160e50, RET 0)
//   3.  native_frame_wcsncmp_crt                 (0x32bde4, RET 0)
//   4.  native_frame_mp_engine_data              (0x164ab0, RET 0)
//   5.  native_frame_mp_object_sync              (0x0b1a10 + 0x0b7e50, RET 4)
//   6.  native_frame_game_stat_add               (0x19baa0, RET 0)
//   7.  native_frame_tls_havok_slot              (0x2dbc2e, RET 0)
//   8.  native_frame_player_iterator_next        (0x1a8f10 + 0x16ea60, RET 0)
//   9.  native_frame_lcg_random_unit             (0x025980, RET 0)
//   10. native_frame_lcg_random_range            (0x0259b0, RET 8)
//   11. native_frame_unpack_rgb888               (0x1346c0, RET 0)
//   12. native_frame_pack_rgb888                 (0x1349e0, RET 0)
//   13. native_frame_object_scan_next            (0x0bcee0, RET 4)
//   14. native_frame_havok_body_wake_fast        (0x315cb0, RET 0 + busy refusal)
#include "gameplay/native_tu15_x87_helpers.hpp"
#include "physics/runtime/native_tu15_frame_havok_static_addr_check_scope.hpp"
#include "physics/runtime/native_tu15_frame_mp_variant_property_scope.hpp"
#include "physics/runtime/native_tu15_frame_wcsncmp_crt_scope.hpp"
#include "physics/runtime/native_tu15_frame_mp_engine_data_scope.hpp"
#include "physics/runtime/native_tu15_frame_mp_object_sync_scope.hpp"
#include "physics/runtime/native_tu15_frame_game_stat_add_scope.hpp"
#include "physics/runtime/native_tu15_frame_tls_havok_slot_scope.hpp"
#include "physics/runtime/native_tu15_frame_player_iterator_next_scope.hpp"
#include "physics/runtime/native_tu15_frame_lcg_random_unit_scope.hpp"
#include "physics/runtime/native_tu15_frame_lcg_random_range_scope.hpp"
#include "physics/runtime/native_tu15_frame_unpack_rgb888_scope.hpp"
#include "physics/runtime/native_tu15_frame_pack_rgb888_scope.hpp"
#include "physics/runtime/native_tu15_frame_object_scan_next_scope.hpp"
#include "physics/runtime/native_tu15_frame_havok_body_wake_fast_scope.hpp"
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
    return static_cast<float>(static_cast<int>(rng() % 2001) - 1000) * 0.001f;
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
            std::fprintf(stderr, "FAIL %s: x87[%u] ref=%Lg dir=%Lg\n", tag, i, r_abi.x87[i], d_abi.x87[i]);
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

void ref_283450(WState &s) {
    s.push(0x283450u, s.reg(6, 4, 0));
    s.set(6, r(s.memory, 8u + s.gp[4], 4), 4, 0);
    s.flags.minus(s.reg(6, 4, 0), 0x80061000u, 4);
    if (s.flags.sf == s.flags.of) goto L28346d;
    s.set(0, 0x80061000u, 4, 0);
    s.set(1, s.flags.logic(s.reg(1, 4, 0) ^ s.reg(1, 4, 0), 4), 4, 0);
    s.flags.minus(s.reg(0, 4, 0), s.reg(6, 4, 0), 4);
    s.set(1, s.flags.zf, 1, 0);
    s.set(0, s.reg(1, 1, 0), 1, 0);
    s.set(6, s.pop(), 4, 0);
    if (s.services.instruction) s.services.instruction(0x28346cu);
    s.pop(); return;
L28346d:
    s.set(0, r(s.memory, 0x556588u, 1), 1, 0);
    s.set(1, r(s.memory, 0x5565acu, 4), 4, 0);
    s.set(2, s.reg(0, 1, 0), 1, 0);
    s.set(2, s.flags.minus(0, s.reg(2, 1, 0), 1), 1, 0);
    s.set(2, s.flags.borrow(s.reg(2, 4, 0), s.reg(2, 4, 0), 4), 4, 0);
    s.set(2, s.flags.logic(s.reg(2, 4, 0) & s.reg(1, 4, 0), 4), 4, 0);
    s.set(2, s.flags.plus(s.reg(2, 4, 0), 0x80061000u, 4), 4, 0);
    s.flags.minus(s.reg(6, 4, 0), s.reg(2, 4, 0), 4);
    if (s.flags.zf || (s.flags.sf != s.flags.of)) goto L2834a0;
    s.set(0, s.flags.minus(0, s.reg(0, 1, 0), 1), 1, 0);
    s.set(0, s.flags.borrow(s.reg(0, 4, 0), s.reg(0, 4, 0), 4), 4, 0);
    s.set(0, s.flags.logic(s.reg(0, 4, 0) & s.reg(1, 4, 0), 4), 4, 0);
    s.set(0, s.flags.plus(s.reg(0, 4, 0), 0x80061000u, 4), 4, 0);
    s.set(1, s.flags.logic(s.reg(1, 4, 0) ^ s.reg(1, 4, 0), 4), 4, 0);
    s.flags.minus(s.reg(0, 4, 0), s.reg(6, 4, 0), 4);
    s.set(1, s.flags.zf, 1, 0);
    s.set(0, s.reg(1, 1, 0), 1, 0);
    s.set(6, s.pop(), 4, 0);
    if (s.services.instruction) s.services.instruction(0x28349fu);
    s.pop(); return;
L2834a0:
    s.set(0, s.reg(6, 4, 0), 4, 0);
    s.set(1, s.flags.logic(s.reg(1, 4, 0) ^ s.reg(1, 4, 0), 4), 4, 0);
    s.flags.minus(s.reg(0, 4, 0), s.reg(6, 4, 0), 4);
    s.set(1, s.flags.zf, 1, 0);
    s.set(0, s.reg(1, 1, 0), 1, 0);
    s.set(6, s.pop(), 4, 0);
    if (s.services.instruction) s.services.instruction(0x2834acu);
    s.pop();
}

void ref_160e50(WState &s) {
    s.push(0x160e50u, s.reg(7, 4, 0));
    s.set(7, r(s.memory, 0x4f63b8u, 4), 4, 0);
    s.set(1, r(s.memory, 0xc14u + s.gp[7], 4), 4, 0);
    s.set(2, r(s.memory, 0x56dfa0u + s.gp[1] * 4u, 4), 4, 0);
    s.set(0, s.flags.logic(0u, 4), 4, 0);
    s.flags.logic(s.gp[2], 4);
    if (s.flags.zf) goto L160e9b;
    s.push(0x160e6au, s.reg(6, 4, 0));
    s.set(6, r(s.memory, 0xc18u + s.gp[7], 4), 4, 0);
    s.set(1, s.flags.logic(0u, 4), 4, 0);
    s.flags.logic(s.gp[6], 4);
    if (s.flags.zf || (s.flags.sf != s.flags.of)) goto L160e9a;
    s.set(2, 0xc20u + s.gp[7], 4, 0);
L160e80:
    s.flags.minus(r(s.memory, s.gp[2], 2), s.reg(3, 2, 0), 2);
    if (s.flags.zf) goto L160e90;
    s.set(1, s.flags.increment(s.gp[1], 4, false), 4, 0);
    s.set(2, s.flags.plus(s.gp[2], 0x10u, 4), 4, 0);
    s.flags.minus(s.gp[1], s.gp[6], 4);
    if (s.flags.sf != s.flags.of) goto L160e80;
    s.set(6, s.pop(), 4, 0);
    s.set(7, s.pop(), 4, 0);
    if (s.services.instruction) s.services.instruction(0x160e8fu);
    s.pop(); return;
L160e90:
    s.set(1, s.flags.shift(s.gp[1], 4u, 4), 4, 0);
    s.set(0, 0xc1cu + s.gp[1] + s.gp[7], 4, 0);
L160e9a:
    s.set(6, s.pop(), 4, 0);
L160e9b:
    s.set(7, s.pop(), 4, 0);
    if (s.services.instruction) s.services.instruction(0x160e9cu);
    s.pop();
}

void ref_32bde4(WState &s) {
    s.push(0x32bde4u, s.reg(5, 4, 0));
    s.set(5, s.gp[4], 4, 0);
    s.flags.minus(r(s.memory, 0x10u + s.gp[5], 4), 0u, 4);
    if (!s.flags.zf) goto L32bdf1;
    s.set(0, s.flags.logic(0u, 4), 4, 0);
    s.set(5, s.pop(), 4, 0);
    if (s.services.instruction) s.services.instruction(0x32bdf0u);
    s.pop(); return;
L32bdf1:
    s.set(1, r(s.memory, 8u + s.gp[5], 4), 4, 0);
    s.set(2, r(s.memory, 0xcu + s.gp[5], 4), 4, 0);
L32bdf7:
    w(s.memory, s.observe, 0x32bdf7u, 0x10u + s.gp[5], 4, s.flags.increment(r(s.memory, 0x10u + s.gp[5], 4), 4, true));
    if (s.flags.zf) goto L32be0f;
    s.set(0, r(s.memory, s.gp[1], 2), 2, 0);
    s.flags.logic(s.reg(0, 2, 0), 2);
    if (s.flags.zf) goto L32be0f;
    s.flags.minus(s.reg(0, 2, 0), r(s.memory, s.gp[2], 2), 2);
    if (!s.flags.zf) goto L32be0f;
    s.set(1, s.flags.increment(s.gp[1], 4, false), 4, 0);
    s.set(1, s.flags.increment(s.gp[1], 4, false), 4, 0);
    s.set(2, s.flags.increment(s.gp[2], 4, false), 4, 0);
    s.set(2, s.flags.increment(s.gp[2], 4, false), 4, 0);
    goto L32bdf7;
L32be0f:
    s.set(0, r(s.memory, s.gp[1], 2), 4, 0);
    s.set(1, r(s.memory, s.gp[2], 2), 4, 0);
    s.set(0, s.flags.minus(s.gp[0], s.gp[1], 4), 4, 0);
    s.set(5, s.pop(), 4, 0);
    if (s.services.instruction) s.services.instruction(0x32be18u);
    s.pop();
}

void ref_164ab0(WState &s) {
    s.set(1, r(s.memory, 0x4f63b8u, 4), 4, 0);
    s.set(2, r(s.memory, 0xc14u + s.gp[1], 4), 4, 0);
    s.push(0x164abcu, s.gp[6]);
    s.set(6, r(s.memory, 0x56dfa0u + s.gp[2] * 4u, 4), 4, 0);
    s.set(0, s.flags.logic(0u, 4), 4, 0);
    s.flags.logic(s.gp[6], 4);
    s.set(6, s.pop(), 4, 0);
    if (!s.flags.zf) s.set(0, 0x304u + s.gp[1], 4, 0);
    if (s.services.instruction) s.services.instruction(0x164ad1u);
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

void ref_b1a10(WState &s) {
    s.set(0, r(s.memory, 0x4f63b8u, 4), 4, 0);
    s.set(1, r(s.memory, 0xc14u + s.gp[0], 4), 4, 0);
    s.set(2, r(s.memory, 0x56dfa0u + s.gp[1] * 4u, 4), 4, 0);
    s.flags.logic(s.gp[2], 4);
    if (s.flags.zf) goto Lb1a39;
    s.set(0, r(s.memory, 0x24u + s.gp[0], 4), 4, 0);
    s.flags.minus(s.gp[0], 0xffffffffu, 4);
    if (s.flags.zf) goto Lb1a39;
    s.set(2, r(s.memory, 4u + s.gp[4], 4), 4, 0);
    s.push(0xb1a32u, s.gp[2]);
    s.push(0xb1a33u, s.gp[0]);
    s.push(0xb1a34u, 0xb1a39u);
    ref_b7e50(s);
Lb1a39:
    if (s.services.instruction) s.services.instruction(0xb1a39u);
    s.pop(); s.gp[4] += 4u;
}

void ref_19baa0(WState &s) {
    s.set(2, r(s.memory, 0x51dfa0u, 1), 1, 0);
    s.flags.logic(s.reg(2, 1, 0), 1);
    if (s.flags.zf) goto L19bb14;
    s.set(2, r(s.memory, 0x51dfa1u, 1), 1, 0);
    s.flags.logic(s.reg(2, 1, 0), 1);
    if (!s.flags.zf) goto L19bb14;
    s.set(1, s.flags.product(s.gp[1], 0x1b5u), 4, 0);
    s.set(1, s.flags.plus(s.gp[1], s.gp[0], 4), 4, 0);
    s.set(0, s.flags.shift(s.gp[0], 4u, 4), 4, 0);
    s.set(2, r(s.memory, 0x47a6e8u + s.gp[0], 2), 4, 0);
    s.push(0x19bac6u, s.gp[6]);
    s.set(6, 0x51ef4eu + s.gp[1] * 2u, 4, 0);
    s.push(0x19baceu, s.gp[7]);
    s.set(7, r(s.memory, 0x47a6eau + s.gp[0], 2), 4, 0);
    s.set(0, s.flags.logic(0u, 4), 4, 0);
    s.set(0, r(s.memory, s.gp[6], 2), 2, 0);
    s.set(1, s.gp[0], 4, 0);
    s.set(1, s.flags.logic(s.gp[1] & 0x7fffu, 4), 4, 0);
    s.set(1, s.flags.plus(s.gp[1], s.gp[3], 4), 4, 0);
    s.flags.minus(s.gp[1], s.gp[2], 4);
    if (s.flags.sf == s.flags.of) goto L19bafd;
    s.set(1, s.gp[2], 4, 0);
    s.set(2, s.gp[0], 4, 0);
    s.set(2, s.flags.logic(s.gp[2] ^ s.gp[1], 4), 4, 0);
    s.set(2, s.flags.logic(s.gp[2] & 0x7fffu, 4), 4, 0);
    s.set(2, s.flags.logic(s.gp[2] ^ s.gp[0], 4), 4, 0);
    s.set(7, s.pop(), 4, 0);
    w(s.memory, s.observe, 0x19baf8u, s.gp[6], 2, s.reg(2, 2, 0));
    s.set(6, s.pop(), 4, 0);
    if (s.services.instruction) s.services.instruction(0x19bafcu);
    s.pop(); return;
L19bafd:
    s.flags.minus(s.gp[1], s.gp[7], 4);
    if (s.flags.zf || (s.flags.sf != s.flags.of)) goto L19bb03;
    s.set(1, s.gp[7], 4, 0);
L19bb03:
    s.set(2, s.gp[0], 4, 0);
    s.set(2, s.flags.logic(s.gp[2] ^ s.gp[1], 4), 4, 0);
    s.set(2, s.flags.logic(s.gp[2] & 0x7fffu, 4), 4, 0);
    s.set(2, s.flags.logic(s.gp[2] ^ s.gp[0], 4), 4, 0);
    s.set(7, s.pop(), 4, 0);
    w(s.memory, s.observe, 0x19bb10u, s.gp[6], 2, s.reg(2, 2, 0));
    s.set(6, s.pop(), 4, 0);
L19bb14:
    if (s.services.instruction) s.services.instruction(0x19bb14u);
    s.pop();
}

void ref_2dbc2e(WState &s) {
    s.set(0, r(s.memory, 0x24u + s.fs_base, 1), 4, 0);
    s.flags.minus(s.reg(0, 1, 0), 2u, 1);
    if (s.flags.cf) s.set(0, r(s.memory, 0x28u + s.fs_base, 4), 4, 0);
    s.set(0, r(s.memory, 0x48c920u, 4), 4, 0);
    s.set(1, r(s.memory, 4u + s.fs_base, 4), 4, 0);
    s.set(0, r(s.memory, s.gp[1] + s.gp[0] * 4u, 4), 4, 0);
    s.set(0, r(s.memory, 8u + s.gp[0], 4), 4, 0);
    if (s.services.instruction) s.services.instruction(0x2dbc55u);
    s.pop();
}

void ref_1a8f10(WState &s) {
    s.set(2, r(s.memory, 0xcu + s.gp[6], 4), 4, 0);
    s.push(0x1a8f13u, s.gp[5]); s.push(0x1a8f14u, s.gp[7]);
    s.set(7, r(s.memory, 4u + s.gp[6], 4), 4, 0);
    s.set(2, s.flags.increment(s.gp[2], 4, false), 4, 0);
    s.set(1, s.gp[7], 4, 0);
    s.push(0x1a8f1bu, 0x1a8f20u);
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
        w(s.memory, s.observe, 0x1a8f30u, 0xcu + s.gp[6], 4, s.gp[0]);
        s.set(2, sext(r(s.memory, s.gp[1], 2), 2), 4, 0);
        s.set(2, s.flags.shift(s.gp[2], 0x10u, 4), 4, 0);
        s.set(2, s.flags.logic(s.gp[2] | s.gp[0], 4), 4, 0);
        w(s.memory, s.observe, 0x1a8f3bu, 8u + s.gp[6], 4, s.gp[2]);
    } else {
        s.set(0, r(s.memory, 0x20u + s.gp[7], 4), 4, 0);
        w(s.memory, s.observe, 0x1a8f43u, 0xcu + s.gp[6], 4, s.gp[0]);
        w(s.memory, s.observe, 0x1a8f46u, 8u + s.gp[6], 4, 0xffffffffu);
        s.set(1, s.flags.logic(0u, 4), 4, 0);
    }
    s.flags.logic(s.gp[1], 4);
    w(s.memory, s.observe, 0x1a8f51u, s.gp[6], 4, s.gp[1]);
    if (!s.flags.zf) {
        s.push(0x1a8f55u, s.gp[3]);
    L1a8f56:
        s.set(1, r(s.memory, s.gp[6], 4), 4, 0);
        s.flags.minus(r(s.memory, 0x2cu + s.gp[1], 4), 0xffffffffu, 4);
        if (!s.flags.zf) goto L1a8fa3;
        s.set(0, r(s.memory, 0xcu + s.gp[6], 4), 4, 0);
        s.set(0, s.flags.increment(s.gp[0], 4, false), 4, 0);
        s.set(2, r(s.memory, 4u + s.gp[6], 4), 4, 0);
        if (s.flags.sf) goto L1a8f8c;
        s.set(3, r(s.memory, 0x38u + s.gp[2], 4), 4, 0);
        s.flags.minus(s.gp[0], s.gp[3], 4);
        if (s.flags.sf == s.flags.of) goto L1a8f8c;
        s.set(7, r(s.memory, 0x48u + s.gp[2], 4), 4, 0);
    L1a8f71:
        s.set(1, s.flags.logic(s.gp[0] & 0x1fu, 4), 4, 0);
        s.set(5, s.flags.shift(1u, s.reg(1, 1, 0), 4), 4, 0);
        s.set(1, s.flags.right(s.gp[0], 5u, 4, true), 4, 0);
        s.flags.logic(r(s.memory, s.gp[7] + s.gp[1] * 4u, 4) & s.gp[5], 4);
        if (!s.flags.zf) goto L1a8fb0;
        s.set(0, s.flags.increment(s.gp[0], 4, false), 4, 0);
        s.flags.minus(s.gp[0], s.gp[3], 4);
        if (s.flags.sf != s.flags.of) goto L1a8f71;
    L1a8f8c:
        s.set(0, r(s.memory, 0x20u + s.gp[2], 4), 4, 0);
        w(s.memory, s.observe, 0x1a8f8fu, 0xcu + s.gp[6], 4, s.gp[0]);
        w(s.memory, s.observe, 0x1a8f92u, 8u + s.gp[6], 4, 0xffffffffu);
        s.set(1, s.flags.logic(0u, 4), 4, 0);
    L1a8f9b:
        s.set(0, s.gp[1], 4, 0); s.flags.logic(s.gp[0], 4);
        w(s.memory, s.observe, 0x1a8f9fu, s.gp[6], 4, s.gp[1]);
        if (!s.flags.zf) goto L1a8f56;
    L1a8fa3:
        s.set(3, s.pop(), 4, 0); goto L1a8fa4;
    L1a8fb0:
        s.flags.minus(s.gp[0], 0xffffffffu, 4); if (s.flags.zf) goto L1a8f8c;
        s.set(1, r(s.memory, 0x24u + s.gp[2], 4), 4, 0);
        s.set(5, r(s.memory, 0x44u + s.gp[2], 4), 4, 0);
        s.set(1, s.flags.product(s.gp[1], s.gp[0]), 4, 0);
        s.set(1, s.flags.plus(s.gp[1], s.gp[5], 4), 4, 0);
        w(s.memory, s.observe, 0x1a8fc0u, 0xcu + s.gp[6], 4, s.gp[0]);
        s.set(2, sext(r(s.memory, s.gp[1], 2), 2), 4, 0);
        s.set(2, s.flags.shift(s.gp[2], 0x10u, 4), 4, 0);
        s.set(2, s.flags.logic(s.gp[2] | s.gp[0], 4), 4, 0);
        w(s.memory, s.observe, 0x1a8fcbu, 8u + s.gp[6], 4, s.gp[2]);
        goto L1a8f9b;
    }
L1a8fa4:
    s.set(1, r(s.memory, s.gp[6], 4), 4, 0);
    s.set(0, s.flags.logic(0u, 4), 4, 0);
    s.flags.logic(s.gp[1], 4);
    s.set(7, s.pop(), 4, 0);
    s.set(0, !s.flags.zf, 1, 0);
    s.set(5, s.pop(), 4, 0);
    if (s.services.instruction) s.services.instruction(0x1a8fafu);
    s.pop();
}

void ref_25980(WState &s) {
    s.push(0x25980u, s.gp[1]);
    s.set(0, r(s.memory, s.gp[1], 4), 4, 0);
    s.set(0, s.flags.product(s.gp[0], 0x19660du), 4, 0);
    s.set(0, s.flags.plus(s.gp[0], 0x3c6ef35fu, 4), 4, 0);
    w(s.memory, s.observe, 0x2598eu, s.gp[1], 4, s.gp[0]);
    s.set(0, s.flags.right(s.gp[0], 0x10u, 4, false), 4, 0);
    s.flags.logic(s.gp[0], 4);
    w(s.memory, s.observe, 0x25995u, s.gp[4], 4, s.gp[0]);
    s.fp.push(static_cast<long double>(si(r(s.memory, s.gp[4], 4)))); s.fp.status &= ~0x200u;
    if (s.flags.sf != s.flags.of)
        s.fp.st(0) = add(s.fp.st(0), ext(f(r(s.memory, 0x46a0c8u, 4))));
    s.fp.st(0) = mul(s.fp.st(0), ext(f(r(s.memory, 0x46a160u, 4))));
    s.set(1, s.pop(), 4, 0);
    if (s.services.instruction) s.services.instruction(0x259aau);
    s.pop();
}

void ref_259b0(WState &s) {
    s.push(0x259b0u, s.gp[1]);
    s.set(0, r(s.memory, s.gp[1], 4), 4, 0);
    s.set(0, s.flags.product(s.gp[0], 0x19660du), 4, 0);
    s.set(0, s.flags.plus(s.gp[0], 0x3c6ef35fu, 4), 4, 0);
    w(s.memory, s.observe, 0x259beu, s.gp[1], 4, s.gp[0]);
    s.set(0, s.flags.right(s.gp[0], 0x10u, 4, false), 4, 0);
    s.flags.logic(s.gp[0], 4);
    w(s.memory, s.observe, 0x259c5u, s.gp[4], 4, s.gp[0]);
    s.fp.push(static_cast<long double>(si(r(s.memory, s.gp[4], 4)))); s.fp.status &= ~0x200u;
    if (s.flags.sf != s.flags.of)
        s.fp.st(0) = add(s.fp.st(0), ext(f(r(s.memory, 0x46a0c8u, 4))));
    s.fp.st(0) = mul(s.fp.st(0), ext(f(r(s.memory, 0x46a160u, 4))));
    s.fp.push(ext(f(r(s.memory, 0xcu + s.gp[4], 4)))); s.fp.status &= ~0x200u;
    s.fp.st(0) = sub(s.fp.st(0), ext(f(r(s.memory, 8u + s.gp[4], 4))));
    s.fp.st(1) = mul(s.fp.st(1), s.fp.st(0)); s.fp.pop();
    s.fp.st(0) = add(s.fp.st(0), ext(f(r(s.memory, 8u + s.gp[4], 4))));
    s.set(1, s.pop(), 4, 0);
    if (s.services.instruction) s.services.instruction(0x259e8u);
    s.pop(); s.gp[4] += 8u;
}

void ref_1346c0(WState &s) {
    s.push(0x1346c0u, s.gp[1]);
    s.set(2, s.gp[1], 4, 0);
    s.set(2, s.flags.right(s.gp[2], 0x10u, 4, false), 4, 0);
    s.set(2, s.flags.logic(s.gp[2] & 0xffu, 4), 4, 0);
    s.flags.logic(s.gp[2], 4);
    w(s.memory, s.observe, 0x1346ceu, s.gp[4], 4, s.gp[2]);
    s.fp.push(static_cast<long double>(si(r(s.memory, s.gp[4], 4)))); s.fp.status &= ~0x200u;
    if (s.flags.sf != s.flags.of) s.fp.st(0) = add(s.fp.st(0), ext(f(r(s.memory, 0x46a0c8u, 4))));
    s.fp.st(0) = mul(s.fp.st(0), ext(f(r(s.memory, 0x46a0c4u, 4))));
    s.set(2, s.gp[1], 4, 0);
    s.set(2, s.flags.right(s.gp[2], 8u, 4, false), 4, 0);
    s.set(2, s.flags.logic(s.gp[2] & 0xffu, 4), 4, 0);
    s.flags.logic(s.gp[2], 4);
    w(s.memory, s.observe, 0x1346efu, s.gp[0], 4, halo2::native_tu15_x87::single_spill(s.fp.st(0), s.fp.status)); s.fp.pop();
    w(s.memory, s.observe, 0x1346f1u, s.gp[4], 4, s.gp[2]);
    s.fp.push(static_cast<long double>(si(r(s.memory, s.gp[4], 4)))); s.fp.status &= ~0x200u;
    if (s.flags.sf != s.flags.of) s.fp.st(0) = add(s.fp.st(0), ext(f(r(s.memory, 0x46a0c8u, 4))));
    s.fp.st(0) = mul(s.fp.st(0), ext(f(r(s.memory, 0x46a0c4u, 4))));
    s.set(1, s.flags.logic(s.gp[1] & 0xffu, 4), 4, 0);
    s.flags.logic(s.gp[1], 4);
    w(s.memory, s.observe, 0x13470du, s.gp[4], 4, s.gp[1]);
    w(s.memory, s.observe, 0x134710u, 4u + s.gp[0], 4, halo2::native_tu15_x87::single_spill(s.fp.st(0), s.fp.status)); s.fp.pop();
    s.fp.push(static_cast<long double>(si(r(s.memory, s.gp[4], 4)))); s.fp.status &= ~0x200u;
    if (s.flags.sf != s.flags.of) s.fp.st(0) = add(s.fp.st(0), ext(f(r(s.memory, 0x46a0c8u, 4))));
    s.fp.st(0) = mul(s.fp.st(0), ext(f(r(s.memory, 0x46a0c4u, 4))));
    w(s.memory, s.observe, 0x134724u, 8u + s.gp[0], 4, halo2::native_tu15_x87::single_spill(s.fp.st(0), s.fp.status)); s.fp.pop();
    s.set(1, s.pop(), 4, 0);
    if (s.services.instruction) s.services.instruction(0x134728u);
    s.pop();
}

void ref_1349e0(WState &s) {
    s.set(4, s.flags.minus(s.gp[4], 8u, 4), 4, 0);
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
    w(s.memory, s.observe, 0x134a0eu, s.gp[4], 4, halo2::physics_contact_runtime_detail::integer_spill(s.fp.st(0), s.fp.status)); s.fp.pop();
    w(s.memory, s.observe, 0x134a11u, s.gp[4], 4, s.flags.logic(r(s.memory, s.gp[4], 4) & 0xffu, 4));
    s.set(2, r(s.memory, s.gp[4], 4), 4, 0);
    w(s.memory, s.observe, 0x134a1bu, s.gp[4], 4, halo2::physics_contact_runtime_detail::integer_spill(s.fp.st(0), s.fp.status)); s.fp.pop();
    w(s.memory, s.observe, 0x134a1eu, s.gp[4], 4, s.flags.logic(r(s.memory, s.gp[4], 4) & 0xffu, 4));
    w(s.memory, s.observe, 0x134a25u, s.gp[4], 4, s.flags.shift(r(s.memory, s.gp[4], 4), 8u, 4));
    s.set(2, s.flags.logic(s.gp[2] | r(s.memory, s.gp[4], 4), 4), 4, 0);
    w(s.memory, s.observe, 0x134a2cu, s.gp[4], 4, halo2::physics_contact_runtime_detail::integer_spill(s.fp.st(0), s.fp.status)); s.fp.pop();
    w(s.memory, s.observe, 0x134a2fu, s.gp[4], 4, s.flags.logic(r(s.memory, s.gp[4], 4) & 0xffu, 4));
    w(s.memory, s.observe, 0x134a36u, s.gp[4], 4, s.flags.shift(r(s.memory, s.gp[4], 4), 0x10u, 4));
    s.set(2, s.flags.logic(s.gp[2] | r(s.memory, s.gp[4], 4), 4), 4, 0);
    w(s.memory, s.observe, 0x134a3du, s.gp[4], 4, s.gp[2]);
    s.set(0, r(s.memory, s.gp[4], 4), 4, 0);
    s.set(4, s.flags.plus(s.gp[4], 8u, 4), 4, 0);
    if (s.services.instruction) s.services.instruction(0x134a46u);
    s.pop();
}

void ref_315cb0_fast(WState &s) {
    s.push(0x315cb0u, s.gp[6]);
    s.set(6, s.gp[1], 4, 0);
    s.set(1, r(s.memory, 8u + s.gp[6], 4), 4, 0);
    s.flags.logic(s.gp[1], 4);
    if (!s.flags.zf) std::exit(2);
    s.set(6, s.pop(), 4, 0);
    if (s.services.instruction) s.services.instruction(0x315cdau);
    s.pop();
}
} // namespace

int main() {
    std::mt19937 rng(0x20261222u);
    int diff = 0, ref_tests = 0;

    // 1. 0x283450 (havok_static_addr_check)
    for (int t = 0; t < 200; ++t) {
        Harness hr, hd; hr.init_services(); hd.init_services();
        const std::uint8_t flag = (t % 3 == 0) ? 0u : std::uint8_t(1u + (rng() % 3u));
        const Word len = (t % 5 == 0) ? 0u : (0x1000u + (rng() & 0xffffu));
        Word arg{};
        switch (t % 5) {
            case 0: arg = 0x70000000u + (rng() & 0xffffu); break; // < 0x80061000 signed (positive!)
            case 1: arg = 0x80000000u + (rng() & 0x60fffu); break; // < 0x80061000 signed (negative!)
            case 2: arg = 0x80061000u; break; // exact base
            case 3: arg = 0x80061000u + (rng() % (len + 0x100u)); break; // inside/near range
            default: arg = 0x90000000u + (rng() & 0xffffu); break; // above
        }
        for (auto *h : {&hr, &hd}) {
            h->mount_page(stack, 0x2000u); h->mount_page(0x556000u);
            h->put8(0x556588u, flag); h->put32(0x5565acu, len);
        }
        const Word sp = stack + 0x1000u + (Word(rng()) & 0xfcu), site = 0x283000u + Word(t), resume = site + 5u;
        hr.put32(sp, arg); hd.put32(sp, arg);
        Abi abi = make_abi(rng, sp, t % 8);
        WState sr(hr.bank, hr.empty_obs, hr.services, Image::TitleUpdate15); sr.load(abi);
        WState sd(hd.bank, hd.empty_obs, hd.services, Image::TitleUpdate15); sd.load(abi);
        sr.push(site, resume); ref_283450(sr);
        halo2::native_frame_havok_static_addr_check::Scope<Harness> sc(hd.owner(), hd.services, hd);
        MockPort p{sd, sd.gp, sd.flags, &hd.pc};
        if (!halo2::native_frame_havok_static_addr_check::transfer_port(p, site, resume)) return 1;
        assert_eq("0x283450", sr.save(), sd.save(), hr.pc, hd.pc, hr, hd, {{stack, 0x2000u}});
        ++diff;
    }

    // 2. 0x160e50 (mp_variant_property)
    for (int t = 0; t < 200; ++t) {
        Harness hr, hd; hr.init_services(); hd.init_services();
        const Word globals = 0x300000u;
        const Word eng_idx = Word(t % 6);
        const Word eng_ptr = (t % 7 == 0) ? 0u : 0x400000u;
        const std::int32_t count = (t % 8 == 0) ? 0 : (t % 8 == 1) ? -1 : int(1 + (rng() % 16));
        const std::uint16_t key = std::uint16_t(rng() % 20u);
        std::vector<std::uint16_t> keys(16);
        for (int i = 0; i < 16; ++i) keys[i] = std::uint16_t(rng() % 25u);
        if (count > 0 && (t & 1)) keys[rng() % count] = key;
        for (auto *h : {&hr, &hd}) {
            h->mount_page(stack, 0x2000u); h->mount_page(0x4f6000u); h->mount_page(0x56d000u, 0x2000u);
            h->mount_page(globals, 0x2000u);
            h->put32(0x4f63b8u, globals);
            h->put32(globals + 0xc14u, eng_idx);
            h->put32(0x56dfa0u + eng_idx * 4u, eng_ptr);
            h->put32(globals + 0xc18u, Word(count));
            for (int i = 0; i < 16; ++i) h->put16(globals + 0xc20u + Word(i * 16), keys[i]);
        }
        const Word sp = stack + 0x1000u + (Word(rng()) & 0xfcu), site = 0x160000u + Word(t), resume = site + 5u;
        Abi abi = make_abi(rng, sp, t % 8); abi.gp[3] = (abi.gp[3] & 0xffff0000u) | key;
        WState sr(hr.bank, hr.empty_obs, hr.services, Image::TitleUpdate15); sr.load(abi);
        WState sd(hd.bank, hd.empty_obs, hd.services, Image::TitleUpdate15); sd.load(abi);
        sr.push(site, resume); ref_160e50(sr);
        halo2::native_frame_mp_variant_property::Scope<Harness> sc(hd.owner(), hd.services, hd);
        MockPort p{sd, sd.gp, sd.flags, &hd.pc};
        if (!halo2::native_frame_mp_variant_property::transfer_port(p, site, resume)) return 1;
        assert_eq("0x160e50", sr.save(), sd.save(), hr.pc, hd.pc, hr, hd, {{stack, 0x2000u}});
        ++diff;
    }

    // 3. 0x32bde4 (wcsncmp_crt)
    for (int t = 0; t < 200; ++t) {
        Harness hr, hd; hr.init_services(); hd.init_services();
        const Word s1 = 0x300100u, s2 = 0x300400u;
        const Word n = (t % 7 == 0) ? 0u : (t % 7 == 1) ? 1u : (1u + (rng() % 32u));
        std::vector<std::uint16_t> w1(40), w2(40);
        const int common = int(rng() % 20u);
        for (int i = 0; i < 40; ++i) {
            std::uint16_t c = std::uint16_t(0x20u + (rng() % 90u));
            w1[i] = c;
            w2[i] = (i < common) ? c : std::uint16_t(0x20u + (rng() % 90u));
        }
        if (t % 3 == 0) w1[rng() % 16u] = 0u;
        if (t % 4 == 0) w2[rng() % 16u] = 0u;
        for (auto *h : {&hr, &hd}) {
            h->mount_page(stack, 0x2000u); h->mount_page(0x300000u);
            for (int i = 0; i < 40; ++i) {
                h->put16(s1 + Word(i * 2), w1[i]);
                h->put16(s2 + Word(i * 2), w2[i]);
            }
        }
        const Word sp = stack + 0x1000u + (Word(rng()) & 0xfcu), site = 0x32b000u + Word(t), resume = site + 5u;
        for (auto *h : {&hr, &hd}) {
            h->put32(sp, s1); h->put32(sp + 4u, s2); h->put32(sp + 8u, n);
        }
        Abi abi = make_abi(rng, sp, t % 8);
        WState sr(hr.bank, hr.empty_obs, hr.services, Image::TitleUpdate15); sr.load(abi);
        WState sd(hd.bank, hd.empty_obs, hd.services, Image::TitleUpdate15); sd.load(abi);
        sr.push(site, resume); ref_32bde4(sr);
        halo2::native_frame_wcsncmp_crt::Scope<Harness> sc(hd.owner(), hd.services, hd);
        MockPort p{sd, sd.gp, sd.flags, &hd.pc};
        if (!halo2::native_frame_wcsncmp_crt::transfer_port(p, site, resume)) return 1;
        assert_eq("0x32bde4", sr.save(), sd.save(), hr.pc, hd.pc, hr, hd, {{stack, 0x2000u}});
        ++diff;
    }

    // 4. 0x164ab0 (mp_engine_data)
    for (int t = 0; t < 150; ++t) {
        Harness hr, hd; hr.init_services(); hd.init_services();
        const Word globals = 0x300000u, idx = Word(t % 8), eng = (t & 1) ? 0x410000u : 0u;
        for (auto *h : {&hr, &hd}) {
            h->mount_page(stack, 0x2000u); h->mount_page(0x4f6000u); h->mount_page(0x56d000u, 0x2000u);
            h->mount_page(globals, 0x2000u);
            h->put32(0x4f63b8u, globals); h->put32(globals + 0xc14u, idx);
            h->put32(0x56dfa0u + idx * 4u, eng);
        }
        const Word sp = stack + 0x1000u + (Word(rng()) & 0xfcu), site = 0x164000u + Word(t), resume = site + 5u;
        Abi abi = make_abi(rng, sp, t % 8);
        WState sr(hr.bank, hr.empty_obs, hr.services, Image::TitleUpdate15); sr.load(abi);
        WState sd(hd.bank, hd.empty_obs, hd.services, Image::TitleUpdate15); sd.load(abi);
        sr.push(site, resume); ref_164ab0(sr);
        halo2::native_frame_mp_engine_data::Scope<Harness> sc(hd.owner(), hd.services, hd);
        MockPort p{sd, sd.gp, sd.flags, &hd.pc};
        if (!halo2::native_frame_mp_engine_data::transfer_port(p, site, resume)) return 1;
        assert_eq("0x164ab0", sr.save(), sd.save(), hr.pc, hd.pc, hr, hd, {{stack, 0x2000u}});
        ++diff;
    }

    // 5. 0x0b1a10 (mp_object_sync)
    for (int t = 0; t < 200; ++t) {
        Harness hr, hd; hr.init_services(); hd.init_services();
        const Word globals = 0x300000u, net = 0x310000u, sim = 0x320000u, tab = 0x330000u;
        const Word idx = Word(t % 6), eng = (t % 5 == 0) ? 0u : 0x410000u;
        const Word obj_h = (t % 5 == 1) ? 0xffffffffu : (0x00100000u | (rng() & 0x3fu));
        const Word state_v = (t % 4 == 0) ? 4u : (t % 4 == 1) ? 5u : (t % 4 == 2) ? 3u : 2u;
        const std::uint8_t flags = (t & 1) ? 4u : 0u;
        const Word mask = Word(rng()), old_val = Word(rng());
        for (auto *h : {&hr, &hd}) {
            h->mount_page(stack, 0x2000u); h->mount_page(0x4f6000u); h->mount_page(0x56d000u, 0x2000u);
            h->mount_page(0x4dc000u); h->mount_page(globals, 0x2000u);
            h->mount_page(net); h->mount_page(sim, 0x4000u); h->mount_page(tab, 0x2000u);
            h->put32(0x4f63b8u, globals); h->put32(globals + 0xc14u, idx);
            h->put32(0x56dfa0u + idx * 4u, eng); h->put32(globals + 0x24u, obj_h);
            h->put32(0x4dc04cu, net); h->put32(net + 8u, state_v); h->put32(net + 4u, sim);
            h->put32(sim + 0x20a4u, tab);
            const Word slot = obj_h & 0x3ffu;
            if (obj_h != 0xffffffffu) {
                h->put8(tab + 0x44u + slot * 8u, flags);
                h->put32(sim + 0x2098u + 0x14u + slot * 36u + 0xcu, old_val);
            }
        }
        const Word sp = stack + 0x1000u + (Word(rng()) & 0xfcu), site = 0xb1000u + Word(t), resume = site + 5u;
        hr.put32(sp, mask); hd.put32(sp, mask);
        Abi abi = make_abi(rng, sp, t % 8);
        WState sr(hr.bank, hr.empty_obs, hr.services, Image::TitleUpdate15); sr.load(abi);
        WState sd(hd.bank, hd.empty_obs, hd.services, Image::TitleUpdate15); sd.load(abi);
        sr.push(site, resume); ref_b1a10(sr);
        halo2::native_frame_mp_object_sync::Scope<Harness> sc(hd.owner(), hd.services, hd);
        MockPort p{sd, sd.gp, sd.flags, &hd.pc};
        if (!halo2::native_frame_mp_object_sync::transfer_port(p, site, resume)) return 1;
        assert_eq("0x0b1a10", sr.save(), sd.save(), hr.pc, hd.pc, hr, hd, {{stack, 0x2000u}, {sim, 0x4000u}});
        ++diff;
    }

    // 6. 0x19baa0 (game_stat_add)
    for (int t = 0; t < 200; ++t) {
        Harness hr, hd; hr.init_services(); hd.init_services();
        const std::uint8_t en = (t % 6 == 0) ? 0u : 1u;
        const std::uint8_t dis = (t % 6 == 1) ? 1u : 0u;
        const Word stat_id = Word(rng() % 32u), player_id = Word(rng() % 4u);
        const std::uint16_t lo = std::uint16_t(rng() % 100u);
        const std::uint16_t hi = std::uint16_t(lo + (rng() % 500u));
        const std::uint16_t cur = std::uint16_t(rng() & 0xffffu);
        const std::int32_t delta = int(rng() % 801) - 400;
        for (auto *h : {&hr, &hd}) {
            h->mount_page(stack, 0x2000u); h->mount_page(0x51d000u, 0x4000u); h->mount_page(0x47a000u, 0x2000u);
            h->put8(0x51dfa0u, en); h->put8(0x51dfa1u, dis);
            h->put16(0x47a6e8u + stat_id * 16u, lo);
            h->put16(0x47a6eau + stat_id * 16u, hi);
            h->put16(0x51ef4eu + (player_id * 0x1b5u + stat_id) * 2u, cur);
        }
        const Word sp = stack + 0x1000u + (Word(rng()) & 0xfcu), site = 0x19b000u + Word(t), resume = site + 5u;
        Abi abi = make_abi(rng, sp, t % 8);
        abi.gp[0] = stat_id; abi.gp[1] = player_id; abi.gp[3] = Word(delta);
        WState sr(hr.bank, hr.empty_obs, hr.services, Image::TitleUpdate15); sr.load(abi);
        WState sd(hd.bank, hd.empty_obs, hd.services, Image::TitleUpdate15); sd.load(abi);
        sr.push(site, resume); ref_19baa0(sr);
        halo2::native_frame_game_stat_add::Scope<Harness> sc(hd.owner(), hd.services, hd);
        MockPort p{sd, sd.gp, sd.flags, &hd.pc};
        if (!halo2::native_frame_game_stat_add::transfer_port(p, site, resume)) return 1;
        assert_eq("0x19baa0", sr.save(), sd.save(), hr.pc, hd.pc, hr, hd, {{stack, 0x2000u}, {0x51e000u, 0x3000u}});
        ++diff;
    }

    // 7. 0x2dbc2e (tls_havok_slot)
    for (int t = 0; t < 150; ++t) {
        Harness hr, hd; hr.init_services(); hd.init_services();
        const Word fs_base = 0x300000u, tls_arr = 0x301000u, slot_ptr = 0x302000u;
        const std::uint8_t b24 = std::uint8_t(t % 4);
        const Word idx = Word(rng() % 16u), val = Word(rng()), w28 = Word(rng());
        for (auto *h : {&hr, &hd}) {
            h->mount_page(stack, 0x2000u); h->mount_page(0x48c000u); h->mount_page(fs_base, 0x3000u);
            h->put8(fs_base + 0x24u, b24); h->put32(fs_base + 0x28u, w28);
            h->put32(fs_base + 4u, tls_arr); h->put32(0x48c920u, idx);
            h->put32(tls_arr + idx * 4u, slot_ptr); h->put32(slot_ptr + 8u, val);
        }
        const Word sp = stack + 0x1000u + (Word(rng()) & 0xfcu), site = 0x2db000u + Word(t), resume = site + 5u;
        Abi abi = make_abi(rng, sp, t % 8); abi.fs_base = fs_base;
        WState sr(hr.bank, hr.empty_obs, hr.services, Image::TitleUpdate15); sr.load(abi);
        WState sd(hd.bank, hd.empty_obs, hd.services, Image::TitleUpdate15); sd.load(abi);
        sr.push(site, resume); ref_2dbc2e(sr);
        halo2::native_frame_tls_havok_slot::Scope<Harness> sc(hd.owner(), hd.services, hd);
        MockPort p{sd, sd.gp, sd.flags, &hd.pc};
        if (!halo2::native_frame_tls_havok_slot::transfer_port(p, site, resume)) return 1;
        assert_eq("0x2dbc2e", sr.save(), sd.save(), hr.pc, hd.pc, hr, hd, {{stack, 0x2000u}});
        ++diff;
    }

    // 8. 0x1a8f10 (player_iterator_next)
    for (int t = 0; t < 200; ++t) {
        Harness hr, hd; hr.init_services(); hd.init_services();
        const Word iter = 0x300100u, arr = 0x300200u, bits = 0x300300u, data = 0x301000u;
        const Word stride = 0x40u, cap = 16u, limit = 16u;
        const Word mask = Word(rng()) & 0xffffu;
        const std::int32_t start_idx = (t % 5 == 0) ? -1 : int(rng() % 16u);
        std::vector<std::uint16_t> salts(16);
        std::vector<Word> unit_hs(16);
        for (int i = 0; i < 16; ++i) {
            salts[i] = std::uint16_t(0xe000u | (rng() & 0xfffu));
            unit_hs[i] = ((rng() % 3u) == 0u) ? 0xffffffffu : (0x12340000u | Word(i));
        }
        for (auto *h : {&hr, &hd}) {
            h->mount_page(stack, 0x2000u); h->mount_page(0x300000u, 0x3000u);
            h->put32(iter + 4u, arr); h->put32(iter + 0xcu, Word(start_idx));
            h->put32(arr + 0x20u, cap); h->put32(arr + 0x24u, stride);
            h->put32(arr + 0x38u, limit); h->put32(arr + 0x44u, data); h->put32(arr + 0x48u, bits);
            h->put32(bits, mask);
            for (int i = 0; i < 16; ++i) {
                h->put16(data + Word(i) * stride, salts[i]);
                h->put32(data + Word(i) * stride + 0x2cu, unit_hs[i]);
            }
        }
        const Word sp = stack + 0x1000u + (Word(rng()) & 0xfcu), site = 0x1a8000u + Word(t), resume = site + 5u;
        Abi abi = make_abi(rng, sp, t % 8); abi.gp[6] = iter;
        WState sr(hr.bank, hr.empty_obs, hr.services, Image::TitleUpdate15); sr.load(abi);
        WState sd(hd.bank, hd.empty_obs, hd.services, Image::TitleUpdate15); sd.load(abi);
        sr.push(site, resume); ref_1a8f10(sr);
        halo2::native_frame_player_iterator_next::Scope<Harness> sc(hd.owner(), hd.services, hd);
        MockPort p{sd, sd.gp, sd.flags, &hd.pc};
        if (!halo2::native_frame_player_iterator_next::transfer_port(p, site, resume)) return 1;
        assert_eq("0x1a8f10", sr.save(), sd.save(), hr.pc, hd.pc, hr, hd, {{stack, 0x2000u}, {iter, 0x10u}});
        ++diff;
    }

    // 9. 0x025980 (lcg_random_unit)
    for (int t = 0; t < 150; ++t) {
        Harness hr, hd; hr.init_services(); hd.init_services();
        const Word seed_ptr = 0x300100u, seed = Word(rng());
        for (auto *h : {&hr, &hd}) {
            h->mount_page(stack, 0x2000u); h->mount_page(0x300000u); h->mount_page(0x46a000u);
            h->put32(seed_ptr, seed);
            h->putf(0x46a0c8u, 4294967296.0f);
            h->putf(0x46a160u, 1.0f / 65536.0f);
        }
        const Word sp = stack + 0x1000u + (Word(rng()) & 0xfcu), site = 0x25000u + Word(t), resume = site + 5u;
        Abi abi = make_abi(rng, sp, t % 8); abi.gp[1] = seed_ptr;
        WState sr(hr.bank, hr.empty_obs, hr.services, Image::TitleUpdate15); sr.load(abi);
        WState sd(hd.bank, hd.empty_obs, hd.services, Image::TitleUpdate15); sd.load(abi);
        sr.push(site, resume); ref_25980(sr);
        halo2::native_frame_lcg_random_unit::Scope<Harness> sc(hd.owner(), hd.services, hd);
        MockPort p{sd, sd.gp, sd.flags, &hd.pc};
        if (!halo2::native_frame_lcg_random_unit::transfer_port(p, site, resume)) return 1;
        assert_eq("0x025980", sr.save(), sd.save(), hr.pc, hd.pc, hr, hd, {{stack, 0x2000u}, {seed_ptr, 4u}});
        ++diff;
    }

    // 10. 0x0259b0 (lcg_random_range)
    for (int t = 0; t < 150; ++t) {
        Harness hr, hd; hr.init_services(); hd.init_services();
        const Word seed_ptr = 0x300100u, seed = Word(rng());
        const float lo = rand_f(rng) * 100.0f, hi = lo + std::fabs(rand_f(rng)) * 50.0f;
        for (auto *h : {&hr, &hd}) {
            h->mount_page(stack, 0x2000u); h->mount_page(0x300000u); h->mount_page(0x46a000u);
            h->put32(seed_ptr, seed);
            h->putf(0x46a0c8u, 4294967296.0f);
            h->putf(0x46a160u, 1.0f / 65536.0f);
        }
        const Word sp = stack + 0x1000u + (Word(rng()) & 0xfcu), site = 0x25500u + Word(t), resume = site + 5u;
        hr.putf(sp, lo); hr.putf(sp + 4u, hi);
        hd.putf(sp, lo); hd.putf(sp + 4u, hi);
        Abi abi = make_abi(rng, sp, t % 7); abi.gp[1] = seed_ptr;
        WState sr(hr.bank, hr.empty_obs, hr.services, Image::TitleUpdate15); sr.load(abi);
        WState sd(hd.bank, hd.empty_obs, hd.services, Image::TitleUpdate15); sd.load(abi);
        sr.push(site, resume); ref_259b0(sr);
        halo2::native_frame_lcg_random_range::Scope<Harness> sc(hd.owner(), hd.services, hd);
        MockPort p{sd, sd.gp, sd.flags, &hd.pc};
        if (!halo2::native_frame_lcg_random_range::transfer_port(p, site, resume)) return 1;
        assert_eq("0x0259b0", sr.save(), sd.save(), hr.pc, hd.pc, hr, hd, {{stack, 0x2000u}, {seed_ptr, 4u}});
        ++diff;
    }

    // 11. 0x1346c0 (unpack_rgb888)
    for (int t = 0; t < 150; ++t) {
        Harness hr, hd; hr.init_services(); hd.init_services();
        const Word dst = 0x300100u;
        for (auto *h : {&hr, &hd}) {
            h->mount_page(stack, 0x2000u); h->mount_page(0x300000u); h->mount_page(0x46a000u);
            h->putf(0x46a0c4u, 1.0f / 255.0f);
            h->putf(0x46a0c8u, 4294967296.0f);
        }
        const Word sp = stack + 0x1000u + (Word(rng()) & 0xfcu), site = 0x134000u + Word(t), resume = site + 5u;
        Abi abi = make_abi(rng, sp, t % 8); abi.gp[0] = dst;
        WState sr(hr.bank, hr.empty_obs, hr.services, Image::TitleUpdate15); sr.load(abi);
        WState sd(hd.bank, hd.empty_obs, hd.services, Image::TitleUpdate15); sd.load(abi);
        sr.push(site, resume); ref_1346c0(sr);
        halo2::native_frame_unpack_rgb888::Scope<Harness> sc(hd.owner(), hd.services, hd);
        MockPort p{sd, sd.gp, sd.flags, &hd.pc};
        if (!halo2::native_frame_unpack_rgb888::transfer_port(p, site, resume)) return 1;
        assert_eq("0x1346c0", sr.save(), sd.save(), hr.pc, hd.pc, hr, hd, {{stack, 0x2000u}, {dst, 0xcu}});
        ++diff;
    }

    // 12. 0x1349e0 (pack_rgb888)
    for (int t = 0; t < 150; ++t) {
        Harness hr, hd; hr.init_services(); hd.init_services();
        const Word src = 0x300100u;
        const float r_v = std::fabs(rand_f(rng)), g_v = std::fabs(rand_f(rng)), b_v = std::fabs(rand_f(rng));
        for (auto *h : {&hr, &hd}) {
            h->mount_page(stack, 0x2000u); h->mount_page(0x300000u); h->mount_page(0x46a000u);
            h->putf(0x46a148u, 255.0f);
            h->putf(src, r_v); h->putf(src + 4u, g_v); h->putf(src + 8u, b_v);
        }
        const Word sp = stack + 0x1000u + (Word(rng()) & 0xfcu), site = 0x134500u + Word(t), resume = site + 5u;
        hr.put32(sp, src); hd.put32(sp, src);
        Abi abi = make_abi(rng, sp, t % 5);
        WState sr(hr.bank, hr.empty_obs, hr.services, Image::TitleUpdate15); sr.load(abi);
        WState sd(hd.bank, hd.empty_obs, hd.services, Image::TitleUpdate15); sd.load(abi);
        sr.push(site, resume); ref_1349e0(sr);
        halo2::native_frame_pack_rgb888::Scope<Harness> sc(hd.owner(), hd.services, hd);
        MockPort p{sd, sd.gp, sd.flags, &hd.pc};
        if (!halo2::native_frame_pack_rgb888::transfer_port(p, site, resume)) return 1;
        assert_eq("0x1349e0", sr.save(), sd.save(), hr.pc, hd.pc, hr, hd, {{stack, 0x2000u}});
        ++diff;
    }

    // 13. 0x0bcee0 (object_scan_next)
    for (int t = 0; t < 150; ++t) {
        Harness hr, hd; hr.init_services(); hd.init_services();
        const Word pool = 0x300000u, rows = 0x301000u, scan = 0x302000u;
        const Word limit = 16u;
        const std::uint16_t start_cur = std::uint16_t(rng() % 18u);
        const Word req_flags = Word(rng() & 0xffu);
        std::vector<std::uint16_t> salts(limit);
        std::vector<std::uint8_t> types(limit);
        std::vector<Word> ptrs(limit);
        for (unsigned i = 0; i < limit; ++i) {
            salts[i] = std::uint16_t(0xe000u | (rng() & 0xfffu));
            types[i] = std::uint8_t(rng() % 8u);
            ptrs[i] = ((rng() % 3u) == 0u) ? 0u : (0x350000u + i * 0x100u);
        }
        for (auto *h : {&hr, &hd}) {
            h->mount_page(stack, 0x2000u); h->mount_page(0x4ec000u); h->mount_page(pool, 0x3000u);
            h->put32(0x4ecbd0u, pool);
            h->put32(pool + 0x38u, limit); h->put32(pool + 0x44u, rows);
            h->put32(scan, req_flags); h->put16(scan + 6u, start_cur); h->put32(scan + 8u, 0xffffffffu);
            for (unsigned i = 0; i < limit; ++i) {
                h->put16(rows + i * 12u, salts[i]);
                h->put8(rows + i * 12u + 2u, types[i]);
                h->put32(rows + i * 12u + 8u, ptrs[i]);
            }
        }
        const Word sp = stack + 0x1000u + (Word(rng()) & 0xfcu), site = 0xbce00u + Word(t), resume = site + 5u;
        hr.put32(sp, scan); hd.put32(sp, scan);
        Abi abi = make_abi(rng, sp, t % 8);
        WState sr(hr.bank, hr.empty_obs, hr.services, Image::TitleUpdate15); sr.load(abi);
        WState sd(hd.bank, hd.empty_obs, hd.services, Image::TitleUpdate15); sd.load(abi);
        sr.push(site, resume);
        if (!halo2::native_object_scan_detail::bridge(sr)) return 1;
        halo2::native_frame_object_scan_next::Scope<Harness> sc(hd.owner(), hd.services, hd);
        MockPort p{sd, sd.gp, sd.flags, &hd.pc};
        if (!halo2::native_frame_object_scan_next::transfer_port(p, site, resume)) return 1;
        assert_eq("0x0bcee0", sr.save(), sd.save(), hr.pc, hd.pc, hr, hd, {{stack, 0x2000u}, {scan, 0xcu}});
        ++diff;
    }

    // 14. 0x315cb0 (havok_body_wake_fast)
    for (int t = 0; t < 150; ++t) {
        Harness hr, hd; hr.init_services(); hd.init_services();
        const Word body = 0x300100u;
        for (auto *h : {&hr, &hd}) {
            h->mount_page(stack, 0x2000u); h->mount_page(0x300000u);
            h->put32(body + 8u, 0u);
        }
        const Word sp = stack + 0x1000u + (Word(rng()) & 0xfcu), site = 0x315000u + Word(t), resume = site + 5u;
        Abi abi = make_abi(rng, sp, t % 8); abi.gp[1] = body;
        WState sr(hr.bank, hr.empty_obs, hr.services, Image::TitleUpdate15); sr.load(abi);
        WState sd(hd.bank, hd.empty_obs, hd.services, Image::TitleUpdate15); sd.load(abi);
        sr.push(site, resume); ref_315cb0_fast(sr);
        halo2::native_frame_havok_body_wake_fast::Scope<Harness> sc(hd.owner(), hd.services, hd);
        MockPort p{sd, sd.gp, sd.flags, &hd.pc};
        if (!halo2::native_frame_havok_body_wake_fast::transfer_port(p, site, resume)) return 1;
        assert_eq("0x315cb0", sr.save(), sd.save(), hr.pc, hd.pc, hr, hd, {{stack, 0x2000u}});
        ++diff;
    }

    // Refusal tests (busy wake, x87 overflow, watching)
    {
        // 0x315cb0 busy when world_ptr != 0
        Harness h; h.init_services();
        h.mount_page(stack, 0x2000u); h.mount_page(0x300000u);
        h.put32(0x300108u, 0x400000u);
        Abi abi = make_abi(rng, stack + 0x1000u); abi.gp[1] = 0x300100u;
        WState s(h.bank, h.empty_obs, h.services, Image::TitleUpdate15); s.load(abi);
        halo2::native_frame_havok_body_wake_fast::Scope<Harness> sc(h.owner(), h.services, h);
        MockPort p{s, s.gp, s.flags, &h.pc};
        if (halo2::native_frame_havok_body_wake_fast::transfer_port(p, 0x315000u, 0x315005u)) return 1;
        if (s.save().gp != abi.gp) return 1;
        ++ref_tests;
    }
    {
        // 0x1349e0 refuses when x87 depth > 4; 0x0259b0 refuses when x87 depth > 6
        Harness h; h.init_services();
        h.mount_page(stack, 0x2000u); h.mount_page(0x300000u); h.mount_page(0x46a000u);
        h.put32(stack + 0x1000u, 0x300100u);
        Abi abi5 = make_abi(rng, stack + 0x1000u, 5);
        WState s5(h.bank, h.empty_obs, h.services, Image::TitleUpdate15); s5.load(abi5);
        halo2::native_frame_pack_rgb888::Scope<Harness> sc1(h.owner(), h.services, h);
        MockPort p5{s5, s5.gp, s5.flags, &h.pc};
        if (halo2::native_frame_pack_rgb888::transfer_port(p5, 0x134500u, 0x134505u)) return 1;
        Abi abi7 = make_abi(rng, stack + 0x1000u, 7); abi7.gp[1] = 0x300100u;
        WState s7(h.bank, h.empty_obs, h.services, Image::TitleUpdate15); s7.load(abi7);
        halo2::native_frame_lcg_random_range::Scope<Harness> sc2(h.owner(), h.services, h);
        MockPort p7{s7, s7.gp, s7.flags, &h.pc};
        if (halo2::native_frame_lcg_random_range::transfer_port(p7, 0x25500u, 0x25505u)) return 1;
        ref_tests += 2;
    }
    {
        // watching refusal on 0x32bde4, 0x19baa0, 0x0bcee0, 0x025980
        Harness h; h.init_services(); h.mount_page(stack, 0x2000u); h.mount_page(0x300000u, 0x2000u);
        h.watching = true;
        Abi abi = make_abi(rng, stack + 0x1000u); abi.gp[1] = 0x300100u;
        WState s(h.bank, h.empty_obs, h.services, Image::TitleUpdate15); s.load(abi);
        halo2::native_frame_wcsncmp_crt::Scope<Harness> sc1(h.owner(), h.services, h);
        halo2::native_frame_game_stat_add::Scope<Harness> sc2(h.owner(), h.services, h);
        halo2::native_frame_object_scan_next::Scope<Harness> sc3(h.owner(), h.services, h);
        halo2::native_frame_lcg_random_unit::Scope<Harness> sc4(h.owner(), h.services, h);
        MockPort p{s, s.gp, s.flags, &h.pc};
        if (halo2::native_frame_wcsncmp_crt::transfer_port(p, 0x32b000u, 0x32b005u)) return 1;
        if (halo2::native_frame_game_stat_add::transfer_port(p, 0x19b000u, 0x19b005u)) return 1;
        if (halo2::native_frame_object_scan_next::transfer_port(p, 0xbce00u, 0xbce05u)) return 1;
        if (halo2::native_frame_lcg_random_unit::transfer_port(p, 0x25000u, 0x25005u)) return 1;
        ref_tests += 4;
    }

    std::printf("PASS wave20: %d differential, %d refusal\n", diff, ref_tests);
    return 0;
}
