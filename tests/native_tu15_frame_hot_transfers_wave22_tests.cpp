// Differential + refusal + sanitizer test suite for Wave 22 native frame direct transfers:
//   1.  native_frame_anim_channel_init           (0x1ce720, RET 20)
//   2.  native_frame_vector3_dominant_axis       (0x123210, RET 0)
//   3.  native_frame_sound_class_definition      (0x228220, RET 4)
//   4.  native_frame_havok_body_property_pair    (0x0de8c0, RET 4)
//   5.  native_frame_game_stat_dual_set          (0x19b2b0, RET 0)
//   6.  native_frame_mp_team_index_by_flag       (0x15b3b0, RET 4)
//   7.  native_frame_camera_sample_push          (0x244d00, RET 0)
//   8.  native_frame_havok_inv_transform_vec     (0x2e46e0, RET 8)
//   9.  native_frame_wcslen_crt                  (0x32a970, RET 0)
//   10. native_frame_difficulty_parameter        (0x1f1950, RET 4)
//   11. native_frame_current_difficulty_parameter(0x1f19b0 + 0x1f1950, RET 4)
//   12. native_frame_crt_clearfp                 (0x32b3c5, RET 0)
//   13. native_frame_crt_controlfp               (0x32b3d6, RET 0)
#include "gameplay/native_tu15_x87_helpers.hpp"
#include "physics/runtime/native_tu15_frame_anim_channel_init_scope.hpp"
#include "physics/runtime/native_tu15_frame_vector3_dominant_axis_scope.hpp"
#include "physics/runtime/native_tu15_frame_sound_class_definition_scope.hpp"
#include "physics/runtime/native_tu15_frame_havok_body_property_pair_scope.hpp"
#include "physics/runtime/native_tu15_frame_game_stat_dual_set_scope.hpp"
#include "physics/runtime/native_tu15_frame_mp_team_index_by_flag_scope.hpp"
#include "physics/runtime/native_tu15_frame_camera_sample_push_scope.hpp"
#include "physics/runtime/native_tu15_frame_havok_inv_transform_vec_scope.hpp"
#include "physics/runtime/native_tu15_frame_wcslen_crt_scope.hpp"
#include "physics/runtime/native_tu15_frame_difficulty_parameter_scope.hpp"
#include "physics/runtime/native_tu15_frame_current_difficulty_parameter_scope.hpp"
#include "physics/runtime/native_tu15_frame_crt_clearfp_scope.hpp"
#include "physics/runtime/native_tu15_frame_crt_controlfp_scope.hpp"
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
    return static_cast<float>(static_cast<int>(rng() % 2001) - 1000) * 0.01f;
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

void ref_1ce720(WState &s) {
    s.push(0x1ce720u, s.gp[6]); s.set(6, s.gp[1], 4, 0);
    s.set(1, s.flags.logic(s.gp[1] | 0xffffffffu, 4), 4, 0);
    s.flags.minus(s.gp[6], s.gp[1], 4); if (s.flags.zf) goto L1ce7a0;
    s.push(0x1ce72au, s.gp[7]); s.set(7, r(s.memory, 0xcu + s.gp[4], 4), 4, 0);
    s.set(7, s.flags.right(s.gp[7], 0x10u, 4, false), 4, 0);
    s.flags.minus(s.reg(7, 2, 0), s.reg(1, 2, 0), 2); s.set(7, s.pop(), 4, 0);
    if (s.flags.zf) goto L1ce7a0;
    w(s.memory, s.observe, 0x1ce738u, 4u + s.gp[0], 2, s.reg(1, 2, 0));
    w(s.memory, s.observe, 0x1ce73cu, 6u + s.gp[0], 2, s.reg(1, 2, 0));
    s.xmm[0] = _mm_xor_ps(s.xmm[0], s.xmm[0]);
    s.set(1, s.flags.logic(0u, 4), 4, 0);
    w(s.memory, s.observe, 0x1ce745u, 0x10u + s.gp[0], 1, s.reg(1, 1, 0));
    w(s.memory, s.observe, 0x1ce748u, 0x11u + s.gp[0], 1, s.reg(1, 1, 0));
    w(s.memory, s.observe, 0x1ce74bu, 0x14u + s.gp[0], 2, s.reg(1, 2, 0));
    w(s.memory, s.observe, 0x1ce74fu, 0x16u + s.gp[0], 2, s.reg(1, 2, 0));
    s.set(1, r(s.memory, 0xcu + s.gp[4], 4), 4, 0);
    w(s.memory, s.observe, 0x1ce757u, 8u + s.gp[0], 4, s.gp[1]);
    s.set(1, r(s.memory, 0x10u + s.gp[4], 1), 1, 0);
    w(s.memory, s.observe, 0x1ce75eu, 0xcu + s.gp[0], 1, s.reg(1, 1, 0));
    s.set(1, r(s.memory, 0x14u + s.gp[4], 1), 1, 0);
    w(s.memory, s.observe, 0x1ce765u, 0x12u + s.gp[0], 2, s.reg(2, 2, 0));
    w(s.memory, s.observe, 0x1ce769u, 0xdu + s.gp[0], 1, s.reg(1, 1, 0));
    s.set(1, sext(r(s.memory, 0x18u + s.gp[4], 1), 1), 2, 0);
    w(s.memory, s.observe, 0x1ce772u, s.gp[0], 4, s.gp[6]);
    s.set(6, r(s.memory, 8u + s.gp[4], 4), 4, 0);
    s.set(2, s.flags.right(s.gp[2], 0xeu, 4, false), 4, 0);
    w(s.memory, s.observe, 0x1ce77bu, 0x1cu + s.gp[0], 4, u(_mm_cvtss_f32(s.xmm[0])));
    s.xmm[0] = _mm_set_ss(f(r(s.memory, 0x46a0d0u, 4)));
    s.set(2, s.flags.logic(s.reg(2, 1, 0) & 2u, 1), 1, 0);
    w(s.memory, s.observe, 0x1ce78bu, 4u + s.gp[0], 4, s.gp[6]);
    w(s.memory, s.observe, 0x1ce78eu, 0x18u + s.gp[0], 4, u(_mm_cvtss_f32(s.xmm[0])));
    w(s.memory, s.observe, 0x1ce793u, 0xeu + s.gp[0], 2, s.reg(1, 2, 0));
    w(s.memory, s.observe, 0x1ce797u, 0x10u + s.gp[0], 1, s.reg(2, 1, 0));
    s.set(0, 1u, 1, 0); s.set(6, s.pop(), 4, 0);
    if (s.services.instruction) s.services.instruction(0x1ce79du);
    s.pop(); s.gp[4] += 20u; return;
L1ce7a0:
    s.set(0, s.flags.logic(0u, 1), 1, 0); s.set(6, s.pop(), 4, 0);
    if (s.services.instruction) s.services.instruction(0x1ce7a3u);
    s.pop(); s.gp[4] += 20u;
}

void ref_123210(WState &s) {
    s.set(4, s.flags.minus(s.gp[4], 0xcu, 4), 4, 0);
    s.fp.push(ext(f(r(s.memory, s.gp[0], 4)))); s.fp.status &= ~0x200u;
    s.fp.st(0) = std::fabs(s.fp.st(0)); s.fp.status &= ~0x200u;
    w(s.memory, s.observe, 0x123217u, 8u + s.gp[4], 4, halo2::native_tu15_x87::single_spill(s.fp.st(0), s.fp.status)); s.fp.pop();
    s.fp.push(ext(f(r(s.memory, 4u + s.gp[0], 4)))); s.fp.status &= ~0x200u;
    s.xmm[0] = _mm_set_ss(f(r(s.memory, 8u + s.gp[4], 4)));
    s.fp.st(0) = std::fabs(s.fp.st(0)); s.fp.status &= ~0x200u;
    w(s.memory, s.observe, 0x123226u, 4u + s.gp[4], 4, halo2::native_tu15_x87::single_spill(s.fp.st(0), s.fp.status)); s.fp.pop();
    s.fp.push(ext(f(r(s.memory, 8u + s.gp[0], 4)))); s.fp.status &= ~0x200u;
    s.fp.st(0) = std::fabs(s.fp.st(0)); s.fp.status &= ~0x200u;
    w(s.memory, s.observe, 0x12322fu, s.gp[4], 4, halo2::native_tu15_x87::single_spill(s.fp.st(0), s.fp.status)); s.fp.pop();
    s.fp.push(ext(f(r(s.memory, 4u + s.gp[4], 4)))); s.fp.status &= ~0x200u;
    s.fp.push(ext(f(r(s.memory, s.gp[4], 4)))); s.fp.status &= ~0x200u;
    s.compare_and_pop(s.fp.st(1)); s.fp.status &= ~0x200u; s.fp.pop();
    if (s.flags.cf) goto L123251;
    s.xmm[1] = _mm_set_ss(f(r(s.memory, s.gp[4], 4)));
    s.flags.scalar_compare(s.xmm[1], s.xmm[0], false);
    if (s.flags.cf) goto L123251;
    s.set(0, 2u, 2, 0); s.set(4, s.flags.plus(s.gp[4], 0xcu, 4), 4, 0);
    if (s.services.instruction) s.services.instruction(0x123250u);
    s.pop(); return;
L123251:
    s.xmm[1] = _mm_set_ss(f(r(s.memory, 4u + s.gp[4], 4)));
    s.flags.scalar_compare(s.xmm[1], s.xmm[0], false);
    if (s.flags.cf) goto L123264;
    s.set(0, 1u, 2, 0); s.set(4, s.flags.plus(s.gp[4], 0xcu, 4), 4, 0);
    if (s.services.instruction) s.services.instruction(0x123263u);
    s.pop(); return;
L123264:
    s.set(0, s.flags.logic(0u, 2), 2, 0); s.set(4, s.flags.plus(s.gp[4], 0xcu, 4), 4, 0);
    if (s.services.instruction) s.services.instruction(0x12326au);
    s.pop();
}

void ref_228220(WState &s) {
    s.set(0, r(s.memory, 0x4ecc1cu, 4), 4, 0);
    s.set(1, r(s.memory, 0xc0u + s.gp[0], 4), 4, 0);
    s.flags.logic(s.gp[1], 4);
    if (!s.flags.zf) s.set(0, r(s.memory, 0xc4u + s.gp[0], 4), 4, 0);
    else s.set(0, s.flags.logic(0u, 4), 4, 0);
    s.set(0, r(s.memory, 4u + s.gp[0], 4), 4, 0);
    s.set(1, r(s.memory, 0x4f0414u, 4), 4, 0);
    s.set(0, s.flags.logic(s.gp[0] & 0xffffu, 4), 4, 0);
    s.set(0, s.flags.shift(s.gp[0], 4u, 4), 4, 0);
    s.set(2, r(s.memory, 8u + s.gp[0] + s.gp[1], 4), 4, 0);
    s.set(0, sext(r(s.memory, 4u + s.gp[4], 2), 2), 4, 0);
    s.set(1, r(s.memory, 4u + s.gp[2], 4), 4, 0);
    s.set(0, s.flags.product(s.gp[0], 0x5cu), 4, 0);
    s.set(0, s.flags.plus(s.gp[0], s.gp[1], 4), 4, 0);
    if (s.services.instruction) s.services.instruction(0x22825bu);
    s.pop(); s.gp[4] += 4u;
}

void ref_de8c0(WState &s) {
    s.set(2, r(s.memory, 0x7cu + s.gp[1], 4), 4, 0);
    s.set(0, s.gp[0] + s.gp[0] * 2u, 4, 0);
    s.set(0, s.gp[2] + s.gp[0] * 4u, 4, 0);
    s.set(0, r(s.memory, 8u + s.gp[0], 4), 4, 0);
    s.set(2, r(s.memory, 0xcu + s.gp[0], 4), 4, 0);
    s.set(1, r(s.memory, 0x34u + s.gp[2], 4), 4, 0);
    s.set(0, r(s.memory, 0x10u + s.gp[0], 4), 4, 0);
    s.push(0xde8d5u, s.gp[6]); s.set(6, s.flags.logic(0u, 4), 4, 0);
    s.flags.logic(s.gp[1], 4); s.push(0xde8dau, s.gp[7]);
    if (s.flags.zf || (s.flags.sf != s.flags.of)) goto Lde8f2;
    s.set(2, r(s.memory, 0x30u + s.gp[2], 4), 4, 0); s.set(7, s.gp[2], 4, 0);
Lde8e2:
    s.flags.minus(r(s.memory, s.gp[7], 4), 0x2002u, 4); if (s.flags.zf) goto Lde91a;
    s.set(6, s.flags.increment(s.gp[6], 4, false), 4, 0);
    s.set(7, s.flags.plus(s.gp[7], 8u, 4), 4, 0);
    s.flags.minus(s.gp[6], s.gp[1], 4); if (s.flags.sf != s.flags.of) goto Lde8e2;
Lde8f2:
    s.set(6, s.flags.logic(0u, 4), 4, 0);
Lde8f4:
    s.set(1, r(s.memory, 0xcu + s.gp[4], 4), 4, 0);
    w(s.memory, s.observe, 0xde8f8u, s.gp[1], 4, s.gp[6]);
    s.set(2, r(s.memory, 0x34u + s.gp[0], 4), 4, 0);
    s.set(1, s.flags.logic(0u, 4), 4, 0);
    s.flags.logic(s.gp[2], 4); if (s.flags.zf || (s.flags.sf != s.flags.of)) goto Lde929;
    s.set(7, r(s.memory, 0x30u + s.gp[0], 4), 4, 0); s.set(6, s.gp[7], 4, 0);
Lde908:
    s.flags.minus(r(s.memory, s.gp[6], 4), 0x2001u, 4); if (s.flags.zf) goto Lde920;
    s.set(1, s.flags.increment(s.gp[1], 4, false), 4, 0);
    s.set(6, s.flags.plus(s.gp[6], 8u, 4), 4, 0);
    s.flags.minus(s.gp[1], s.gp[2], 4); if (s.flags.sf != s.flags.of) goto Lde908;
    goto Lde929;
Lde91a:
    s.set(6, r(s.memory, 4u + s.gp[2] + s.gp[6] * 8u, 4), 4, 0); goto Lde8f4;
Lde920:
    s.set(1, r(s.memory, 4u + s.gp[7] + s.gp[1] * 8u, 4), 4, 0);
    s.flags.minus(s.gp[1], 0xffffffffu, 4); if (s.flags.zf) goto Lde958;
Lde929:
    s.set(1, s.flags.logic(0u, 4), 4, 0); s.flags.logic(s.gp[2], 4);
    if (s.flags.zf || (s.flags.sf != s.flags.of)) goto Lde944;
    s.set(6, r(s.memory, 0x30u + s.gp[0], 4), 4, 0); s.set(0, s.gp[6], 4, 0);
Lde934:
    s.flags.minus(r(s.memory, s.gp[0], 4), 0x2002u, 4); if (s.flags.zf) goto Lde94d;
    s.set(1, s.flags.increment(s.gp[1], 4, false), 4, 0);
    s.set(0, s.flags.plus(s.gp[0], 8u, 4), 4, 0);
    s.flags.minus(s.gp[1], s.gp[2], 4); if (s.flags.sf != s.flags.of) goto Lde934;
Lde944:
    s.set(7, s.pop(), 4, 0); s.set(1, s.flags.logic(0u, 4), 4, 0); s.set(6, s.pop(), 4, 0);
    w(s.memory, s.observe, 0xde948u, s.gp[3], 4, s.gp[1]);
    if (s.services.instruction) s.services.instruction(0xde94au);
    s.pop(); s.gp[4] += 4u; return;
Lde94d:
    s.set(1, r(s.memory, 4u + s.gp[6] + s.gp[1] * 8u, 4), 4, 0);
    s.set(7, s.pop(), 4, 0); s.set(6, s.pop(), 4, 0);
    w(s.memory, s.observe, 0xde953u, s.gp[3], 4, s.gp[1]);
    if (s.services.instruction) s.services.instruction(0xde955u);
    s.pop(); s.gp[4] += 4u; return;
Lde958:
    s.set(7, s.pop(), 4, 0); s.set(6, s.pop(), 4, 0);
    w(s.memory, s.observe, 0xde95au, s.gp[3], 4, 0xffffffffu);
    if (s.services.instruction) s.services.instruction(0xde960u);
    s.pop(); s.gp[4] += 4u;
}

void ref_19b2b0(WState &s) {
    s.push(0x19b2b0u, s.gp[1]); s.push(0x19b2b1u, s.gp[7]); s.set(7, s.gp[0], 4, 0);
    s.set(0, r(s.memory, 0x51dfa0u, 1), 1, 0); s.flags.logic(s.reg(0, 1, 0), 1); if (s.flags.zf) goto L19b34e;
    s.set(0, r(s.memory, 0x51dfa1u, 1), 1, 0); s.flags.logic(s.reg(0, 1, 0), 1); if (!s.flags.zf) goto L19b34e;
    s.set(0, s.flags.shift(s.gp[6], 4u, 4), 4, 0);
    s.flags.minus(s.gp[1], 0xffffffffu, 4);
    s.set(2, r(s.memory, 0x47a388u + s.gp[0], 2), 4, 0);
    s.push(0x19b2ddu, s.gp[5]); s.set(5, r(s.memory, 0x47a38au + s.gp[0], 2), 4, 0);
    w(s.memory, s.observe, 0x19b2e5u, 8u + s.gp[4], 4, s.gp[5]);
    if (s.flags.zf) goto L19b31f;
    s.set(1, s.flags.product(s.gp[1], 0x1b5u), 4, 0);
    s.set(1, s.flags.plus(s.gp[1], s.gp[6], 4), 4, 0);
    s.flags.minus(s.gp[3], s.gp[2], 4); s.set(0, 0x51eef4u + s.gp[1] * 2u, 4, 0);
    if (s.flags.sf != s.flags.of) { s.set(1, s.gp[2], 4, 0); }
    else { s.flags.minus(s.gp[3], s.gp[5], 4); s.set(1, (!s.flags.zf && (s.flags.sf == s.flags.of)) ? s.gp[5] : s.gp[3], 4, 0); }
    s.set(5, s.flags.logic(0u, 4), 4, 0); s.set(5, r(s.memory, s.gp[0], 2), 2, 0);
    s.set(5, s.flags.logic(s.reg(5, 2, 0) ^ s.reg(1, 2, 0), 2), 2, 0);
    s.set(5, s.flags.logic(s.gp[5] & 0x7fffu, 4), 4, 0);
    w(s.memory, s.observe, 0x19b318u, s.gp[0], 2, s.flags.logic(r(s.memory, s.gp[0], 2) ^ s.reg(5, 2, 0), 2));
    s.set(5, r(s.memory, 8u + s.gp[4], 4), 4, 0);
L19b31f:
    s.flags.minus(s.gp[7], 0xffffffffu, 4); if (s.flags.zf) goto L19b34d;
    s.set(7, s.flags.product(s.gp[7], 0x2du), 4, 0); s.set(7, s.flags.plus(s.gp[7], s.gp[6], 4), 4, 0);
    s.flags.minus(s.gp[3], s.gp[2], 4); s.set(0, 0x522994u + s.gp[7] * 2u, 4, 0);
    if (s.flags.sf == s.flags.of) { s.flags.minus(s.gp[3], s.gp[5], 4); s.set(2, (!s.flags.zf && (s.flags.sf == s.flags.of)) ? s.gp[5] : s.gp[3], 4, 0); }
    s.set(1, s.flags.logic(0u, 4), 4, 0); s.set(1, r(s.memory, s.gp[0], 2), 2, 0);
    s.set(1, s.flags.logic(s.reg(1, 2, 0) ^ s.reg(2, 2, 0), 2), 2, 0);
    s.set(1, s.flags.logic(s.gp[1] & 0x7fffu, 4), 4, 0);
    w(s.memory, s.observe, 0x19b34au, s.gp[0], 2, s.flags.logic(r(s.memory, s.gp[0], 2) ^ s.reg(1, 2, 0), 2));
L19b34d: s.set(5, s.pop(), 4, 0);
L19b34e: s.set(7, s.pop(), 4, 0); s.set(1, s.pop(), 4, 0);
    if (s.services.instruction) s.services.instruction(0x19b350u);
    s.pop();
}

void ref_15b3b0(WState &s) {
    s.push(0x15b3b0u, s.gp[3]); s.push(0x15b3b1u, s.gp[5]); s.push(0x15b3b2u, s.gp[6]);
    s.set(6, r(s.memory, 0x4f63b8u, 4), 4, 0); s.push(0x15b3b9u, s.gp[7]);
    s.set(0, s.flags.logic(0u, 4), 4, 0); s.set(2, 2u, 4, 0); s.set(7, 0x12u + s.gp[6], 4, 0);
L15b3c4:
    s.flags.minus(s.gp[2], 2u, 4); if (s.flags.sf != s.flags.of) goto L15b3ee;
    s.flags.minus(s.gp[2], 0xbu, 4); if (s.flags.sf == s.flags.of) goto L15b3ee;
    s.set(3, r(s.memory, 8u + s.gp[6], 2), 4, 0); s.set(1, s.gp[0], 4, 0);
    s.set(5, s.flags.shift(1u, s.reg(1, 1, 0), 4), 4, 0); s.flags.logic(s.gp[5] & s.gp[3], 4);
    s.set(1, !s.flags.zf, 1, 0); s.flags.logic(s.reg(1, 1, 0), 1); if (s.flags.zf) goto L15b3ee;
    s.set(1, sext(r(s.memory, 0xfffffffeu + s.gp[7], 2), 2), 4, 0);
    s.flags.minus(s.gp[1], r(s.memory, 0x14u + s.gp[4], 4), 4); if (s.flags.zf) goto L15b45a;
L15b3ee:
    s.set(1, 0xffffffffu + s.gp[2], 4, 0); s.flags.logic(s.gp[1], 4); if (s.flags.sf != s.flags.of) goto L15b417;
    s.flags.minus(s.gp[1], 9u, 4); if (s.flags.sf == s.flags.of) goto L15b417;
    s.set(3, r(s.memory, 8u + s.gp[6], 2), 4, 0); s.set(5, s.flags.shift(1u, s.reg(1, 1, 0), 4), 4, 0);
    s.flags.logic(s.gp[5] & s.gp[3], 4); s.set(1, !s.flags.zf, 1, 0); s.flags.logic(s.reg(1, 1, 0), 1);
    if (s.flags.zf) goto L15b417;
    s.set(1, sext(r(s.memory, s.gp[7], 2), 2), 4, 0);
    s.flags.minus(s.gp[1], r(s.memory, 0x14u + s.gp[4], 4), 4); if (s.flags.zf) goto L15b454;
L15b417:
    s.flags.logic(s.gp[2], 4); if (s.flags.sf != s.flags.of) goto L15b440;
    s.flags.minus(s.gp[2], 9u, 4); if (s.flags.sf == s.flags.of) goto L15b440;
    s.set(3, r(s.memory, 8u + s.gp[6], 2), 4, 0); s.set(1, s.gp[2], 4, 0);
    s.set(5, s.flags.shift(1u, s.reg(1, 1, 0), 4), 4, 0); s.flags.logic(s.gp[5] & s.gp[3], 4);
    s.set(1, !s.flags.zf, 1, 0); s.flags.logic(s.reg(1, 1, 0), 1); if (s.flags.zf) goto L15b440;
    s.set(1, sext(r(s.memory, 2u + s.gp[7], 2), 2), 4, 0);
    s.flags.minus(s.gp[1], r(s.memory, 0x14u + s.gp[4], 4), 4); if (s.flags.zf) goto L15b457;
L15b440:
    s.set(2, s.flags.plus(s.gp[2], 3u, 4), 4, 0); s.set(0, s.flags.plus(s.gp[0], 3u, 4), 4, 0);
    s.set(7, s.flags.plus(s.gp[7], 6u, 4), 4, 0); s.flags.minus(s.gp[2], 0xbu, 4);
    if (s.flags.sf != s.flags.of) goto L15b3c4;
    goto L15b45a;
L15b454: s.set(0, s.flags.increment(s.gp[0], 4, false), 4, 0); goto L15b45a;
L15b457: s.set(0, s.flags.plus(s.gp[0], 2u, 4), 4, 0);
L15b45a:
    s.flags.minus(s.gp[0], 9u, 4);
    s.set(7, s.pop(), 4, 0); s.set(6, s.pop(), 4, 0); s.set(5, s.pop(), 4, 0); s.set(3, s.pop(), 4, 0);
    if (s.flags.zf) s.set(0, s.flags.logic(s.gp[0] | 0xffffffffu, 4), 4, 0);
    if (s.services.instruction) s.services.instruction(0x15b466u);
    s.pop(); s.gp[4] += 4u;
}

void ref_244d00(WState &s) {
    s.set(1, r(s.memory, s.gp[2], 4), 4, 0); s.flags.minus(s.gp[1], 0x80u, 4);
    s.xmm[1] = _mm_set_ss(f(r(s.memory, 0x50ed34u, 4))); s.xmm[2] = _mm_set_ss(f(r(s.memory, 0x50ed30u, 4)));
    s.set(0, s.gp[0] + s.gp[0] * 2u, 4, 0);
    s.xmm[0] = _mm_set_ss(f(r(s.memory, 0x50ed40u + s.gp[0] * 4u, 4)));
    s.xmm[3] = _mm_set_ss(f(r(s.memory, 0x50ed3cu + s.gp[0] * 4u, 4)));
    s.xmm[4] = _mm_set_ss(f(r(s.memory, 0x50ed38u + s.gp[0] * 4u, 4)));
    s.set(0, 0x50ed38u + s.gp[0] * 4u, 4, 0);
    if (s.flags.sf != s.flags.of) {
        s.set(0, s.flags.shift(s.gp[1], 5u, 4), 4, 0);
        s.set(0, 4u + s.gp[0] + s.gp[2], 4, 0);
        s.set(1, s.flags.increment(s.gp[1], 4, false), 4, 0);
        w(s.memory, s.observe, 0x244d49u, s.gp[2], 4, s.gp[1]);
        s.set(1, s.gp[0], 4, 0);
        s.set(2, r(s.memory, s.gp[6], 4), 4, 0); w(s.memory, s.observe, 0x244d4fu, s.gp[1], 4, s.gp[2]);
        s.set(2, r(s.memory, 4u + s.gp[6], 4), 4, 0); w(s.memory, s.observe, 0x244d54u, 4u + s.gp[1], 4, s.gp[2]);
        s.set(2, r(s.memory, 8u + s.gp[6], 4), 4, 0); w(s.memory, s.observe, 0x244d5au, 8u + s.gp[1], 4, s.gp[2]);
        w(s.memory, s.observe, 0x244d5du, 0xcu + s.gp[0], 4, u(_mm_cvtss_f32(s.xmm[4])));
        w(s.memory, s.observe, 0x244d62u, 0x10u + s.gp[0], 4, u(_mm_cvtss_f32(s.xmm[3])));
        w(s.memory, s.observe, 0x244d67u, 0x14u + s.gp[0], 4, u(_mm_cvtss_f32(s.xmm[2])));
        w(s.memory, s.observe, 0x244d6cu, 0x18u + s.gp[0], 4, u(_mm_cvtss_f32(s.xmm[1])));
        w(s.memory, s.observe, 0x244d71u, 0x1cu + s.gp[0], 4, u(_mm_cvtss_f32(s.xmm[0])));
    }
    if (s.services.instruction) s.services.instruction(0x244d76u);
    s.pop();
}

void ref_2e46e0(WState &s) {
    s.push(0x2e46e0u, s.gp[5]); s.set(5, s.gp[4], 4, 0);
    s.set(4, s.flags.logic(s.gp[4] & 0xfffffff0u, 4), 4, 0);
    s.set(0, r(s.memory, 8u + s.gp[5], 4), 4, 0);
    s.xmm[3] = v(s.memory, 0x20u + s.gp[0]); s.xmm[1] = v(s.memory, 0x30u + s.gp[0]);
    s.set(2, r(s.memory, 0xcu + s.gp[5], 4), 4, 0);
    s.xmm[0] = v(s.memory, s.gp[2]); s.xmm[2] = v(s.memory, s.gp[0]); s.xmm[5] = v(s.memory, 0x10u + s.gp[0]);
    s.xmm[0] = _mm_sub_ps(s.xmm[0], s.xmm[1]);
    s.xmm[4] = _mm_shuffle_ps(s.xmm[3], s.xmm[3], 68); s.xmm[7] = _mm_shuffle_ps(s.xmm[3], s.xmm[3], 238);
    s.xmm[1] = _mm_shuffle_ps(s.xmm[2], s.xmm[5], 68); s.xmm[2] = _mm_shuffle_ps(s.xmm[2], s.xmm[5], 238);
    s.xmm[3] = _mm_shuffle_ps(s.xmm[0], s.xmm[0], 85);
    s.xmm[5] = _mm_mul_ps(_mm_shuffle_ps(s.xmm[1], s.xmm[4], 221), s.xmm[3]);
    s.xmm[1] = _mm_shuffle_ps(s.xmm[1], s.xmm[4], 136);
    s.xmm[3] = _mm_shuffle_ps(s.xmm[0], s.xmm[0], 0); s.xmm[6] = _mm_shuffle_ps(s.xmm[0], s.xmm[0], 170);
    s.xmm[1] = _mm_mul_ps(s.xmm[1], s.xmm[3]);
    s.xmm[2] = _mm_mul_ps(_mm_shuffle_ps(s.xmm[2], s.xmm[7], 136), s.xmm[6]);
    s.xmm[1] = _mm_add_ps(_mm_add_ps(s.xmm[1], s.xmm[5]), s.xmm[2]);
    vw(s.memory, s.observe, 0x2e474du, s.gp[1], s.xmm[1]);
    s.set(4, s.gp[5], 4, 0); s.set(5, s.pop(), 4, 0);
    if (s.services.instruction) s.services.instruction(0x2e4753u);
    s.pop(); s.gp[4] += 8u;
}

void ref_32a970(WState &s) {
    s.set(0, r(s.memory, 4u + s.gp[4], 4), 4, 0);
    do {
        s.set(1, r(s.memory, s.gp[0], 2), 2, 0);
        s.set(0, s.flags.increment(s.gp[0], 4, false), 4, 0);
        s.set(0, s.flags.increment(s.gp[0], 4, false), 4, 0);
        s.flags.logic(s.reg(1, 2, 0), 2);
    } while (!s.flags.zf);
    s.set(0, s.flags.minus(s.gp[0], r(s.memory, 4u + s.gp[4], 4), 4), 4, 0);
    s.set(0, s.flags.right(s.gp[0], 1u, 4, true), 4, 0);
    s.set(0, s.flags.increment(s.gp[0], 4, true), 4, 0);
    if (s.services.instruction) s.services.instruction(0x32a985u);
    s.pop();
}

void ref_1f1950(WState &s) {
    s.set(0, r(s.memory, 0x4ecc1cu, 4), 4, 0); s.flags.logic(s.gp[0], 4);
    s.xmm[0] = _mm_set_ss(f(r(s.memory, 0x46a0d0u, 4))); if (s.flags.zf) goto L1f19aa;
    s.set(2, r(s.memory, 0xf8u + s.gp[0], 4), 4, 0); s.flags.logic(s.gp[2], 4); if (s.flags.zf) goto L1f19aa;
    s.set(0, r(s.memory, 0xfcu + s.gp[0], 4), 4, 0); s.flags.logic(s.gp[0], 4); if (s.flags.zf) goto L1f19aa;
    s.flags.logic(s.reg(1, 2, 0), 2); if (s.flags.sf == s.flags.of) goto L1f198f;
    s.set(2, sext(r(s.memory, 4u + s.gp[4], 2), 2), 4, 0);
    s.set(1, s.flags.logic(0u, 4), 4, 0); s.set(1, sext(s.reg(1, 2, 0), 2), 4, 0);
    s.set(2, s.gp[1] + s.gp[2] * 4u, 4, 0);
    s.xmm[0] = _mm_set_ss(f(r(s.memory, s.gp[0] + s.gp[2] * 4u, 4)));
    if (s.services.instruction) s.services.instruction(0x1f198cu);
    s.pop(); s.gp[4] += 4u; return;
L1f198f:
    s.flags.minus(s.reg(1, 2, 0), 3u, 2);
    if (!s.flags.zf && (s.flags.sf == s.flags.of)) s.set(1, 3u, 4, 0);
    s.set(2, sext(r(s.memory, 4u + s.gp[4], 2), 2), 4, 0);
    s.set(1, sext(s.reg(1, 2, 0), 2), 4, 0);
    s.set(2, s.gp[1] + s.gp[2] * 4u, 4, 0);
    s.xmm[0] = _mm_set_ss(f(r(s.memory, s.gp[0] + s.gp[2] * 4u, 4)));
L1f19aa:
    if (s.services.instruction) s.services.instruction(0x1f19aau);
    s.pop(); s.gp[4] += 4u;
}

void ref_1f19b0(WState &s) {
    s.set(0, r(s.memory, 0x4f3218u, 4), 4, 0);
    s.set(2, r(s.memory, 8u + s.gp[0], 4), 4, 0);
    s.set(1, 1u, 4, 0); s.flags.minus(s.gp[2], s.gp[1], 4);
    if (s.flags.zf) s.set(1, sext(r(s.memory, 0x132u + s.gp[0], 2), 2), 4, 0);
    ref_1f1950(s);
}

void ref_32b3c5(WState &s) {
    s.push(0x32b3c5u, s.gp[1]);
    w(s.memory, s.observe, 0x32b3c6u, s.gp[4], 2, s.fp.word());
    asm volatile("fnclex" ::: "memory");
    s.fp.status &= 0x7f00u;
    const Word arg = r(s.memory, s.gp[4], 4);
    s.push(0x32b3cbu, arg); s.push(0x32b3ceu, 0x32b3d3u);
    s.set(1, r(s.memory, s.gp[4] + 4u, 1), 1, 0);
    s.set(0, s.flags.logic(0u, 4), 4, 0);
    struct Map { Word mask, res; };
    static constexpr Map m[6] = {{1, 0x10}, {4, 8}, {8, 4}, {0x10, 2}, {0x20, 1}, {2, 0x80000}};
    for (const auto &e : m) {
        s.flags.logic(s.gp[1] & e.mask, 1); if (s.flags.zf) continue;
        if (e.res == 0x10u) { s.push(0x32b397u, 0x10u); s.gp[0] = s.pop(); }
        else s.gp[0] = s.flags.logic(s.gp[0] | e.res, 4);
    }
    s.pop(); s.gp[1] = s.pop(); s.gp[1] = s.pop();
    if (s.services.instruction) s.services.instruction(0x32b3d5u);
    s.pop();
}

void ref_32b3d6(WState &s) {
    s.push(0x32b3d6u, s.gp[5]); s.gp[5] = s.gp[4];
    s.push(0x32b3d9u, s.gp[1]); s.push(0x32b3dau, s.gp[3]);
    std::uint16_t cw{}; asm volatile("fwait\n\tfnstcw %0" : "=m"(cw) :: "memory");
    w(s.memory, s.observe, 0x32b3dcu, s.gp[5] - 4u, 2, cw);
    s.gp[3] = r(s.memory, s.gp[5] - 4u, 4);
    s.push(0x32b3e2u, 0x32b3e7u);
    s.gp[0] = s.flags.logic(0u, 4);
    struct Map { Word mask, res; };
    static constexpr Map dec[6] = {{1, 0x10}, {4, 8}, {8, 4}, {0x10, 2}, {0x20, 1}, {2, 0x80000}};
    for (const auto &e : dec) {
        s.flags.logic(s.gp[3] & e.mask, 1); if (s.flags.zf) continue;
        if (e.res == 0x10u) { s.push(0x32b273u, 0x10u); s.gp[0] = s.pop(); }
        else s.gp[0] = s.flags.logic(s.gp[0] | e.res, 4);
    }
    s.push(0x32b2a0u, s.gp[5]); s.gp[2] = s.gp[3] & 0xffffu; s.push(0x32b2a4u, s.gp[6]);
    s.gp[1] = s.flags.logic(s.gp[2] & 0xc00u, 4); s.gp[6] = 0xc00u; s.push(0x32b2aeu, s.gp[7]);
    s.gp[7] = 0x300u; s.gp[5] = 0x200u;
    if (s.gp[1]) s.gp[0] = s.flags.logic(s.gp[0] | (s.gp[1] >> 2u), 4);
    s.gp[2] = s.flags.logic(s.gp[2] & s.gp[7], 4);
    if (s.gp[2] == 0u || s.gp[2] == s.gp[5]) s.gp[0] = s.flags.logic(s.gp[0] | (s.gp[2] ? 0x10000u : 0x20000u), 4);
    s.flags.logic((s.gp[3] >> 8u) & 0x10u, 1);
    s.gp[7] = s.pop(); s.gp[6] = s.pop(); s.gp[5] = s.pop();
    if (!s.flags.zf) s.gp[0] = s.flags.logic(s.gp[0] | 0x40000u, 4);
    s.pop();
    s.gp[3] = s.gp[0];
    s.gp[0] = ~r(s.memory, s.gp[5] + 0xcu, 4);
    s.gp[3] = s.flags.logic(s.gp[3] & s.gp[0], 4);
    s.gp[0] = s.flags.logic(r(s.memory, s.gp[5] + 8u, 4) & r(s.memory, s.gp[5] + 0xcu, 4), 4);
    s.gp[3] = s.flags.logic(s.gp[3] | s.gp[0], 4);
    s.push(0x32b3f8u, 0x32b3fdu);
    s.gp[0] = s.flags.logic(0u, 4);
    static constexpr Map enc[6] = {{0x10, 1}, {8, 4}, {4, 8}, {2, 0x10}, {1, 0x20}, {0x80000, 2}};
    for (const auto &e : enc) {
        s.flags.logic(s.gp[3] & e.mask, e.mask > 0xffu ? 4u : 1u);
        if (!s.flags.zf) s.gp[0] = (e.res == 1u) ? s.flags.increment(s.gp[0], 4, false) : s.flags.logic(s.gp[0] | e.res, 4);
    }
    s.gp[2] = 0x300u; s.gp[1] = s.flags.logic(s.gp[3] & s.gp[2], 4);
    s.push(0x32b33au, s.gp[6]); s.gp[6] = 0x200u;
    if (s.gp[1]) s.gp[0] = s.flags.logic(s.gp[0] | (s.gp[1] << 2u), 4);
    s.gp[1] = s.flags.logic(s.gp[3] & 0x30000u, 4);
    if (s.gp[1] == 0u || s.gp[1] == 0x10000u) s.gp[0] = s.flags.logic(s.gp[0] | (s.gp[1] ? s.gp[6] : s.gp[2]), 4);
    s.flags.logic(s.gp[3] & 0x40000u, 4); s.gp[6] = s.pop();
    if (!s.flags.zf) s.gp[0] = s.flags.logic(s.gp[0] | 0x1000u, 4);
    s.pop();
    w(s.memory, s.observe, 0x32b3fdu, s.gp[5] + 0xcu, 4, s.gp[0]);
    cw = static_cast<std::uint16_t>(r(s.memory, s.gp[5] + 0xcu, 2));
    asm volatile("fldcw %0" :: "m"(cw) : "memory");
    s.gp[0] = s.gp[3]; s.gp[3] = s.pop(); s.gp[4] = s.gp[5]; s.gp[5] = s.pop();
    if (s.services.instruction) s.services.instruction(0x32b407u);
    s.pop();
}
} // namespace

int main() {
    std::mt19937 rng(0x22261222u);
    int diff = 0, ref_tests = 0;

    // 1. 0x1ce720 (anim_channel_init)
    for (int t = 0; t < 150; ++t) {
        Harness hr, hd; hr.init_services(); hd.init_services();
        const Word dst = 0x300100u;
        const Word graph = (t % 5 == 0) ? 0xffffffffu : Word(rng());
        const Word a0 = (t % 5 == 1) ? 0xffff1234u : Word(rng());
        const Word a1 = Word(rng()), a2 = Word(rng()), a3 = Word(rng()), a4 = Word(rng());
        for (auto *h : {&hr, &hd}) {
            h->mount_page(stack, 0x2000u); h->mount_page(0x300000u); h->mount_page(0x46a000u);
            h->putf(0x46a0d0u, 1.0f);
        }
        const Word sp = stack + 0x1000u + (Word(rng()) & 0xfcu), site = 0x1ce000u + Word(t), resume = site + 5u;
        for (auto *h : {&hr, &hd}) {
            h->put32(sp, a0); h->put32(sp + 4u, a1); h->put32(sp + 8u, a2);
            h->put32(sp + 12u, a3); h->put32(sp + 16u, a4);
        }
        Abi abi = make_abi(rng, sp, t % 8); abi.gp[0] = dst; abi.gp[1] = graph;
        WState sr(hr.bank, hr.empty_obs, hr.services, Image::TitleUpdate15); sr.load(abi);
        WState sd(hd.bank, hd.empty_obs, hd.services, Image::TitleUpdate15); sd.load(abi);
        sr.push(site, resume); ref_1ce720(sr);
        halo2::native_frame_anim_channel_init::Scope<Harness> sc(hd.owner(), hd.services, hd);
        MockPort p{sd, sd.gp, sd.flags, &hd.pc};
        if (!halo2::native_frame_anim_channel_init::transfer_port(p, site, resume)) return 1;
        assert_eq("0x1ce720", sr.save(), sd.save(), hr.pc, hd.pc, hr, hd, {{stack, 0x2000u}, {dst, 0x20u}});
        ++diff;
    }

    // 2. 0x123210 (vector3_dominant_axis)
    for (int t = 0; t < 150; ++t) {
        Harness hr, hd; hr.init_services(); hd.init_services();
        const Word vec = 0x300100u;
        const float x = rand_f(rng), y = rand_f(rng), z = rand_f(rng);
        for (auto *h : {&hr, &hd}) {
            h->mount_page(stack, 0x2000u); h->mount_page(0x300000u);
            h->putf(vec, x); h->putf(vec + 4u, y); h->putf(vec + 8u, z);
        }
        const Word sp = stack + 0x1000u + (Word(rng()) & 0xfcu), site = 0x123000u + Word(t), resume = site + 5u;
        Abi abi = make_abi(rng, sp, t % 7); abi.gp[0] = vec;
        WState sr(hr.bank, hr.empty_obs, hr.services, Image::TitleUpdate15); sr.load(abi);
        WState sd(hd.bank, hd.empty_obs, hd.services, Image::TitleUpdate15); sd.load(abi);
        sr.push(site, resume); ref_123210(sr);
        halo2::native_frame_vector3_dominant_axis::Scope<Harness> sc(hd.owner(), hd.services, hd);
        MockPort p{sd, sd.gp, sd.flags, &hd.pc};
        if (!halo2::native_frame_vector3_dominant_axis::transfer_port(p, site, resume)) return 1;
        assert_eq("0x123210", sr.save(), sd.save(), hr.pc, hd.pc, hr, hd, {{stack, 0x2000u}});
        ++diff;
    }

    // 3. 0x228220 (sound_class_definition)
    for (int t = 0; t < 150; ++t) {
        Harness hr, hd; hr.init_services(); hd.init_services();
        const Word globals = 0x300000u, blk = 0x300200u, tags = 0x301000u, tag_def = 0x302000u, base = 0x303000u;
        const Word tag_h = 0x00010000u | Word(t % 8);
        const std::uint16_t cls = std::uint16_t(rng() % 50u);
        for (auto *h : {&hr, &hd}) {
            h->mount_page(stack, 0x2000u); h->mount_page(0x4ec000u); h->mount_page(0x4f0000u); h->mount_page(0x300000u, 0x4000u);
            h->put32(0x4ecc1cu, globals); h->put32(globals + 0xc0u, 1u); h->put32(globals + 0xc4u, blk);
            h->put32(blk + 4u, tag_h); h->put32(0x4f0414u, tags);
            h->put32(tags + ((tag_h & 0xffffu) << 4u) + 8u, tag_def); h->put32(tag_def + 4u, base);
        }
        const Word sp = stack + 0x1000u + (Word(rng()) & 0xfcu), site = 0x228000u + Word(t), resume = site + 5u;
        hr.put32(sp, cls); hd.put32(sp, cls);
        Abi abi = make_abi(rng, sp, t % 8);
        WState sr(hr.bank, hr.empty_obs, hr.services, Image::TitleUpdate15); sr.load(abi);
        WState sd(hd.bank, hd.empty_obs, hd.services, Image::TitleUpdate15); sd.load(abi);
        sr.push(site, resume); ref_228220(sr);
        halo2::native_frame_sound_class_definition::Scope<Harness> sc(hd.owner(), hd.services, hd);
        MockPort p{sd, sd.gp, sd.flags, &hd.pc};
        if (!halo2::native_frame_sound_class_definition::transfer_port(p, site, resume)) return 1;
        assert_eq("0x228220", sr.save(), sd.save(), hr.pc, hd.pc, hr, hd, {{stack, 0x2000u}});
        ++diff;
    }

    // 4. 0x0de8c0 (havok_body_property_pair)
    for (int t = 0; t < 200; ++t) {
        Harness hr, hd; hr.init_services(); hd.init_services();
        const Word comp = 0x300000u, arr = 0x300100u, ent = 0x300200u, b1 = 0x300300u, b2 = 0x300400u;
        const Word p1 = 0x300500u, p2 = 0x300600u, out1 = 0x300700u, out2 = 0x300710u;
        const Word idx = Word(t % 4);
        const Word n1 = Word(t % 5), n2 = Word((t / 5) % 5);
        std::vector<std::pair<Word, Word>> kv1(n1), kv2(n2);
        for (Word i = 0; i < n1; ++i) kv1[i] = {(rng() % 3 == 0) ? 0x2002u : (0x2000u + i), Word(rng())};
        for (Word i = 0; i < n2; ++i) {
            const Word k = (rng() % 3 == 0) ? 0x2001u : (rng() % 2 == 0) ? 0x2002u : (0x2000u + i);
            const Word val = (k == 0x2001u && (t & 1)) ? 0xffffffffu : Word(rng());
            kv2[i] = {k, val};
        }
        for (auto *h : {&hr, &hd}) {
            h->mount_page(stack, 0x2000u); h->mount_page(0x300000u);
            h->put32(comp + 0x7cu, arr); h->put32(arr + idx * 12u + 8u, ent);
            h->put32(ent + 0xcu, b1); h->put32(ent + 0x10u, b2);
            h->put32(b1 + 0x30u, p1); h->put32(b1 + 0x34u, n1);
            h->put32(b2 + 0x30u, p2); h->put32(b2 + 0x34u, n2);
            for (Word i = 0; i < n1; ++i) { h->put32(p1 + i * 8u, kv1[i].first); h->put32(p1 + i * 8u + 4u, kv1[i].second); }
            for (Word i = 0; i < n2; ++i) { h->put32(p2 + i * 8u, kv2[i].first); h->put32(p2 + i * 8u + 4u, kv2[i].second); }
        }
        const Word sp = stack + 0x1000u + (Word(rng()) & 0xfcu), site = 0xde000u + Word(t), resume = site + 5u;
        hr.put32(sp, out1); hd.put32(sp, out1);
        Abi abi = make_abi(rng, sp, t % 8); abi.gp[0] = idx; abi.gp[1] = comp; abi.gp[3] = out2;
        WState sr(hr.bank, hr.empty_obs, hr.services, Image::TitleUpdate15); sr.load(abi);
        WState sd(hd.bank, hd.empty_obs, hd.services, Image::TitleUpdate15); sd.load(abi);
        sr.push(site, resume); ref_de8c0(sr);
        halo2::native_frame_havok_body_property_pair::Scope<Harness> sc(hd.owner(), hd.services, hd);
        MockPort p{sd, sd.gp, sd.flags, &hd.pc};
        if (!halo2::native_frame_havok_body_property_pair::transfer_port(p, site, resume)) return 1;
        assert_eq("0x0de8c0", sr.save(), sd.save(), hr.pc, hd.pc, hr, hd, {{stack, 0x2000u}, {out1, 0x20u}});
        ++diff;
    }

    // 5. 0x19b2b0 (game_stat_dual_set)
    for (int t = 0; t < 200; ++t) {
        Harness hr, hd; hr.init_services(); hd.init_services();
        const std::uint8_t en = (t % 7 == 0) ? 0u : 1u, dis = (t % 7 == 1) ? 1u : 0u;
        const Word stat_id = Word(rng() % 32u);
        const Word p_id = (t % 4 == 0) ? 0xffffffffu : Word(rng() % 4u);
        const Word t_id = (t % 5 == 0) ? 0xffffffffu : Word(rng() % 4u);
        const std::uint16_t lo = std::uint16_t(rng() % 100u), hi = std::uint16_t(lo + (rng() % 500u));
        const std::uint16_t cur_p = std::uint16_t(rng()), cur_t = std::uint16_t(rng());
        const Word val = Word(int(rng() % 801) - 100);
        for (auto *h : {&hr, &hd}) {
            h->mount_page(stack, 0x2000u); h->mount_page(0x51d000u, 0x7000u); h->mount_page(0x47a000u, 0x2000u);
            h->put8(0x51dfa0u, en); h->put8(0x51dfa1u, dis);
            h->put16(0x47a388u + stat_id * 16u, lo); h->put16(0x47a38au + stat_id * 16u, hi);
            if (p_id != 0xffffffffu) h->put16(0x51eef4u + (p_id * 0x1b5u + stat_id) * 2u, cur_p);
            if (t_id != 0xffffffffu) h->put16(0x522994u + (t_id * 0x2du + stat_id) * 2u, cur_t);
        }
        const Word sp = stack + 0x1000u + (Word(rng()) & 0xfcu), site = 0x19b200u + Word(t), resume = site + 5u;
        Abi abi = make_abi(rng, sp, t % 8); abi.gp[0] = t_id; abi.gp[1] = p_id; abi.gp[3] = val; abi.gp[6] = stat_id;
        WState sr(hr.bank, hr.empty_obs, hr.services, Image::TitleUpdate15); sr.load(abi);
        WState sd(hd.bank, hd.empty_obs, hd.services, Image::TitleUpdate15); sd.load(abi);
        sr.push(site, resume); ref_19b2b0(sr);
        halo2::native_frame_game_stat_dual_set::Scope<Harness> sc(hd.owner(), hd.services, hd);
        MockPort p{sd, sd.gp, sd.flags, &hd.pc};
        if (!halo2::native_frame_game_stat_dual_set::transfer_port(p, site, resume)) return 1;
        assert_eq("0x19b2b0", sr.save(), sd.save(), hr.pc, hd.pc, hr, hd, {{stack, 0x2000u}, {0x51e000u, 0x6000u}});
        ++diff;
    }

    // 6. 0x15b3b0 (mp_team_index_by_flag)
    for (int t = 0; t < 150; ++t) {
        Harness hr, hd; hr.init_services(); hd.init_services();
        const Word globals = 0x300000u;
        const std::uint16_t mask = std::uint16_t(rng() & 0x1ffu);
        std::array<std::int16_t, 9> vals{};
        for (int i = 0; i < 9; ++i) vals[i] = std::int16_t(int(rng() % 12) - 2);
        const Word needle = Word(int(rng() % 12) - 2);
        for (auto *h : {&hr, &hd}) {
            h->mount_page(stack, 0x2000u); h->mount_page(0x4f6000u); h->mount_page(0x300000u);
            h->put32(0x4f63b8u, globals); h->put16(globals + 8u, mask);
            for (int i = 0; i < 9; ++i) h->put16(globals + 0x10u + Word(i * 2), std::uint16_t(vals[i]));
        }
        const Word sp = stack + 0x1000u + (Word(rng()) & 0xfcu), site = 0x15b000u + Word(t), resume = site + 5u;
        hr.put32(sp, needle); hd.put32(sp, needle);
        Abi abi = make_abi(rng, sp, t % 8);
        WState sr(hr.bank, hr.empty_obs, hr.services, Image::TitleUpdate15); sr.load(abi);
        WState sd(hd.bank, hd.empty_obs, hd.services, Image::TitleUpdate15); sd.load(abi);
        sr.push(site, resume); ref_15b3b0(sr);
        halo2::native_frame_mp_team_index_by_flag::Scope<Harness> sc(hd.owner(), hd.services, hd);
        MockPort p{sd, sd.gp, sd.flags, &hd.pc};
        if (!halo2::native_frame_mp_team_index_by_flag::transfer_port(p, site, resume)) return 1;
        assert_eq("0x15b3b0", sr.save(), sd.save(), hr.pc, hd.pc, hr, hd, {{stack, 0x2000u}});
        ++diff;
    }

    // 7. 0x244d00 (camera_sample_push)
    for (int t = 0; t < 150; ++t) {
        Harness hr, hd; hr.init_services(); hd.init_services();
        const Word buf = 0x300000u, src = 0x302000u;
        const Word count = (t % 5 == 0) ? 0x80u : Word(rng() % 64u);
        const Word idx = Word(t % 8);
        const float g0 = rand_f(rng), g1 = rand_f(rng), c0 = rand_f(rng), c1 = rand_f(rng), c2 = rand_f(rng);
        const Word s0 = Word(rng()), s1 = Word(rng()), s2 = Word(rng());
        for (auto *h : {&hr, &hd}) {
            h->mount_page(stack, 0x2000u); h->mount_page(0x50e000u, 0x2000u); h->mount_page(0x300000u, 0x3000u);
            h->putf(0x50ed30u, g0); h->putf(0x50ed34u, g1);
            h->putf(0x50ed38u + idx * 12u, c0); h->putf(0x50ed3cu + idx * 12u, c1); h->putf(0x50ed40u + idx * 12u, c2);
            h->put32(buf, count);
            h->put32(src, s0); h->put32(src + 4u, s1); h->put32(src + 8u, s2);
        }
        const Word sp = stack + 0x1000u + (Word(rng()) & 0xfcu), site = 0x244000u + Word(t), resume = site + 5u;
        Abi abi = make_abi(rng, sp, t % 8); abi.gp[0] = idx; abi.gp[2] = buf; abi.gp[6] = src;
        WState sr(hr.bank, hr.empty_obs, hr.services, Image::TitleUpdate15); sr.load(abi);
        WState sd(hd.bank, hd.empty_obs, hd.services, Image::TitleUpdate15); sd.load(abi);
        sr.push(site, resume); ref_244d00(sr);
        halo2::native_frame_camera_sample_push::Scope<Harness> sc(hd.owner(), hd.services, hd);
        MockPort p{sd, sd.gp, sd.flags, &hd.pc};
        if (!halo2::native_frame_camera_sample_push::transfer_port(p, site, resume)) return 1;
        assert_eq("0x244d00", sr.save(), sd.save(), hr.pc, hd.pc, hr, hd, {{stack, 0x2000u}, {buf, 0x1000u}});
        ++diff;
    }

    // 8. 0x2e46e0 (havok_inv_transform_vec)
    for (int t = 0; t < 150; ++t) {
        Harness hr, hd; hr.init_services(); hd.init_services();
        const Word xf = 0x300100u, vec = 0x300200u, dst = 0x300300u;
        float xfd[16], vd[4];
        for (auto &x : xfd) x = rand_f(rng);
        for (auto &x : vd) x = rand_f(rng);
        for (auto *h : {&hr, &hd}) {
            h->mount_page(stack, 0x2000u); h->mount_page(0x300000u);
            for (int i = 0; i < 16; ++i) h->putf(xf + Word(i * 4), xfd[i]);
            for (int i = 0; i < 4; ++i) h->putf(vec + Word(i * 4), vd[i]);
        }
        const Word sp = stack + 0x1000u + (Word(rng()) & 0xfcu), site = 0x2e4000u + Word(t), resume = site + 5u;
        hr.put32(sp, xf); hr.put32(sp + 4u, vec);
        hd.put32(sp, xf); hd.put32(sp + 4u, vec);
        Abi abi = make_abi(rng, sp, t % 8); abi.gp[1] = dst;
        WState sr(hr.bank, hr.empty_obs, hr.services, Image::TitleUpdate15); sr.load(abi);
        WState sd(hd.bank, hd.empty_obs, hd.services, Image::TitleUpdate15); sd.load(abi);
        sr.push(site, resume); ref_2e46e0(sr);
        halo2::native_frame_havok_inv_transform_vec::Scope<Harness> sc(hd.owner(), hd.services, hd);
        MockPort p{sd, sd.gp, sd.flags, &hd.pc};
        if (!halo2::native_frame_havok_inv_transform_vec::transfer_port(p, site, resume)) return 1;
        assert_eq("0x2e46e0", sr.save(), sd.save(), hr.pc, hd.pc, hr, hd, {{stack, 0x2000u}, {dst, 0x10u}});
        ++diff;
    }

    // 9. 0x32a970 (wcslen_crt)
    for (int t = 0; t < 150; ++t) {
        Harness hr, hd; hr.init_services(); hd.init_services();
        const Word str = 0x300100u, len = rng() % 40u;
        for (auto *h : {&hr, &hd}) {
            h->mount_page(stack, 0x2000u); h->mount_page(0x300000u);
            for (Word i = 0; i < len; ++i) h->put16(str + i * 2u, std::uint16_t(0x41u + (i % 26u)));
            h->put16(str + len * 2u, 0u);
        }
        const Word sp = stack + 0x1000u + (Word(rng()) & 0xfcu), site = 0x32a900u + Word(t), resume = site + 5u;
        hr.put32(sp, str); hd.put32(sp, str);
        Abi abi = make_abi(rng, sp, t % 8);
        WState sr(hr.bank, hr.empty_obs, hr.services, Image::TitleUpdate15); sr.load(abi);
        WState sd(hd.bank, hd.empty_obs, hd.services, Image::TitleUpdate15); sd.load(abi);
        sr.push(site, resume); ref_32a970(sr);
        halo2::native_frame_wcslen_crt::Scope<Harness> sc(hd.owner(), hd.services, hd);
        MockPort p{sd, sd.gp, sd.flags, &hd.pc};
        if (!halo2::native_frame_wcslen_crt::transfer_port(p, site, resume)) return 1;
        assert_eq("0x32a970", sr.save(), sd.save(), hr.pc, hd.pc, hr, hd, {{stack, 0x2000u}});
        ++diff;
    }

    // 10. 0x1f1950 (difficulty_parameter) & 11. 0x1f19b0 (current_difficulty_parameter)
    for (int t = 0; t < 150; ++t) {
        Harness hr, hd; hr.init_services(); hd.init_services();
        const Word globals = (t % 7 == 0) ? 0u : 0x300000u;
        const Word cnt = (t % 7 == 1) ? 0u : 1u;
        const Word tbl = (t % 7 == 2) ? 0u : 0x301000u;
        const std::int16_t diff_arg = std::int16_t(int(t % 7) - 2);
        const std::uint16_t param = std::uint16_t(rng() % 16u);
        std::vector<float> vals(64);
        for (auto &v : vals) v = rand_f(rng);
        for (auto *h : {&hr, &hd}) {
            h->mount_page(stack, 0x2000u); h->mount_page(0x4ec000u); h->mount_page(0x46a000u); h->mount_page(0x300000u, 0x2000u);
            h->putf(0x46a0d0u, 1.0f); h->put32(0x4ecc1cu, globals);
            if (globals) { h->put32(globals + 0xf8u, cnt); h->put32(globals + 0xfcu, tbl); }
            if (tbl) for (int i = 0; i < 64; ++i) h->putf(tbl + Word(i * 4), vals[i]);
        }
        const Word sp = stack + 0x1000u + (Word(rng()) & 0xfcu), site = 0x1f1000u + Word(t), resume = site + 5u;
        hr.put32(sp, param); hd.put32(sp, param);
        Abi abi = make_abi(rng, sp, t % 8); abi.gp[1] = (abi.gp[1] & 0xffff0000u) | std::uint16_t(diff_arg);
        WState sr(hr.bank, hr.empty_obs, hr.services, Image::TitleUpdate15); sr.load(abi);
        WState sd(hd.bank, hd.empty_obs, hd.services, Image::TitleUpdate15); sd.load(abi);
        sr.push(site, resume); ref_1f1950(sr);
        halo2::native_frame_difficulty_parameter::Scope<Harness> sc(hd.owner(), hd.services, hd);
        MockPort p{sd, sd.gp, sd.flags, &hd.pc};
        if (!halo2::native_frame_difficulty_parameter::transfer_port(p, site, resume)) return 1;
        assert_eq("0x1f1950", sr.save(), sd.save(), hr.pc, hd.pc, hr, hd, {{stack, 0x2000u}});
        ++diff;
    }
    for (int t = 0; t < 150; ++t) {
        Harness hr, hd; hr.init_services(); hd.init_services();
        const Word gopts = 0x300200u, globals = 0x300000u, tbl = 0x301000u;
        const Word gtype = (t & 1) ? 1u : 2u;
        const std::int16_t diff_v = std::int16_t(int(t % 6) - 1);
        const std::uint16_t param = std::uint16_t(rng() % 16u);
        std::vector<float> vals(64);
        for (auto &v : vals) v = rand_f(rng);
        for (auto *h : {&hr, &hd}) {
            h->mount_page(stack, 0x2000u); h->mount_page(0x4f3000u); h->mount_page(0x4ec000u);
            h->mount_page(0x46a000u); h->mount_page(0x300000u, 0x2000u);
            h->putf(0x46a0d0u, 1.0f); h->put32(0x4f3218u, gopts);
            h->put32(gopts + 8u, gtype); h->put16(gopts + 0x132u, std::uint16_t(diff_v));
            h->put32(0x4ecc1cu, globals); h->put32(globals + 0xf8u, 1u); h->put32(globals + 0xfcu, tbl);
            for (int i = 0; i < 64; ++i) h->putf(tbl + Word(i * 4), vals[i]);
        }
        const Word sp = stack + 0x1000u + (Word(rng()) & 0xfcu), site = 0x1f1500u + Word(t), resume = site + 5u;
        hr.put32(sp, param); hd.put32(sp, param);
        Abi abi = make_abi(rng, sp, t % 8);
        WState sr(hr.bank, hr.empty_obs, hr.services, Image::TitleUpdate15); sr.load(abi);
        WState sd(hd.bank, hd.empty_obs, hd.services, Image::TitleUpdate15); sd.load(abi);
        sr.push(site, resume); ref_1f19b0(sr);
        halo2::native_frame_current_difficulty_parameter::Scope<Harness> sc(hd.owner(), hd.services, hd);
        MockPort p{sd, sd.gp, sd.flags, &hd.pc};
        if (!halo2::native_frame_current_difficulty_parameter::transfer_port(p, site, resume)) return 1;
        assert_eq("0x1f19b0", sr.save(), sd.save(), hr.pc, hd.pc, hr, hd, {{stack, 0x2000u}});
        ++diff;
    }

    // 12. 0x32b3c5 (crt_clearfp)
    auto set_hw_x87_exc = [](int kind) {
        asm volatile("fnclex" ::: "memory");
        volatile float a = 1.0f, b = 0.0f, c = 3.0f, r{};
        if (kind == 1) { asm volatile("flds %1\n\tfdivs %2\n\tfstps %0" : "=m"(r) : "m"(a), "m"(b)); } // ZE
        else if (kind == 2) { asm volatile("flds %1\n\tfdivs %2\n\tfstps %0" : "=m"(r) : "m"(b), "m"(b)); } // IE
        else if (kind == 3) { asm volatile("flds %1\n\tfdivs %2\n\tfstps %0" : "=m"(r) : "m"(a), "m"(c)); } // PE
    };
    for (int t = 0; t < 150; ++t) {
        Harness hr, hd; hr.init_services(); hd.init_services();
        for (auto *h : {&hr, &hd}) h->mount_page(stack, 0x2000u);
        const Word sp = stack + 0x1000u + (Word(rng()) & 0xfcu), site = 0x32b000u + Word(t), resume = site + 5u;
        Abi abi = make_abi(rng, sp, t % 8);
        WState sr(hr.bank, hr.empty_obs, hr.services, Image::TitleUpdate15); sr.load(abi);
        WState sd(hd.bank, hd.empty_obs, hd.services, Image::TitleUpdate15); sd.load(abi);
        set_hw_x87_exc(t % 4);
        sr.push(site, resume); ref_32b3c5(sr);
        set_hw_x87_exc(t % 4);
        halo2::native_frame_crt_clearfp::Scope<Harness> sc(hd.owner(), hd.services, hd);
        MockPort p{sd, sd.gp, sd.flags, &hd.pc};
        if (!halo2::native_frame_crt_clearfp::transfer_port(p, site, resume)) return 1;
        assert_eq("0x32b3c5", sr.save(), sd.save(), hr.pc, hd.pc, hr, hd, {{stack, 0x2000u}});
        ++diff;
    }

    // 13. 0x32b3d6 (crt_controlfp)
    std::uint16_t orig_cw{};
    asm volatile("fnstcw %0" : "=m"(orig_cw));
    for (int t = 0; t < 150; ++t) {
        Harness hr, hd; hr.init_services(); hd.init_services();
        for (auto *h : {&hr, &hd}) h->mount_page(stack, 0x2000u);
        static constexpr std::uint16_t init_cws[] = {0x027fu, 0x037fu, 0x023fu, 0x127fu, 0x067fu, 0x0a7fu, 0x0e7fu, 0x007fu};
        const std::uint16_t start_cw = init_cws[t % 8];
        static constexpr Word masks[] = {0u, 0x8001fu, 0x9001fu, 0xfffffu, 0x30000u, 0x300u, 0x40000u};
        const Word new_v = (t % 3 == 0) ? 0x9001fu : (t % 3 == 1) ? 0x8001fu : (Word(rng()) & 0xfffffu);
        const Word mask = masks[t % 7];
        const Word sp = stack + 0x1000u + (Word(rng()) & 0xfcu), site = 0x32b100u + Word(t), resume = site + 5u;
        for (auto *h : {&hr, &hd}) { h->put32(sp, new_v); h->put32(sp + 4u, mask); }
        Abi abi = make_abi(rng, sp, t % 8);
        WState sr(hr.bank, hr.empty_obs, hr.services, Image::TitleUpdate15); sr.load(abi);
        WState sd(hd.bank, hd.empty_obs, hd.services, Image::TitleUpdate15); sd.load(abi);
        asm volatile("fldcw %0" :: "m"(start_cw) : "memory");
        sr.push(site, resume); ref_32b3d6(sr);
        std::uint16_t cw_ref{}; asm volatile("fnstcw %0" : "=m"(cw_ref));
        asm volatile("fldcw %0" :: "m"(start_cw) : "memory");
        halo2::native_frame_crt_controlfp::Scope<Harness> sc(hd.owner(), hd.services, hd);
        MockPort p{sd, sd.gp, sd.flags, &hd.pc};
        if (!halo2::native_frame_crt_controlfp::transfer_port(p, site, resume)) return 1;
        std::uint16_t cw_dir{}; asm volatile("fnstcw %0" : "=m"(cw_dir));
        if (cw_ref != cw_dir) {
            std::fprintf(stderr, "FAIL 0x32b3d6: x87 CW ref=%04x dir=%04x\n", cw_ref, cw_dir);
            return 1;
        }
        assert_eq("0x32b3d6", sr.save(), sd.save(), hr.pc, hd.pc, hr, hd, {{stack, 0x2000u}});
        ++diff;
    }
    asm volatile("fldcw %0" :: "m"(orig_cw) : "memory");

    // Refusal tests (x87 depth overflow + watching)
    {
        // 0x123210 refuses when x87 depth > 6
        Harness h; h.init_services(); h.mount_page(stack, 0x2000u); h.mount_page(0x300000u);
        Abi abi = make_abi(rng, stack + 0x1000u, 7); abi.gp[0] = 0x300100u;
        WState s(h.bank, h.empty_obs, h.services, Image::TitleUpdate15); s.load(abi);
        halo2::native_frame_vector3_dominant_axis::Scope<Harness> sc(h.owner(), h.services, h);
        MockPort p{s, s.gp, s.flags, &h.pc};
        if (halo2::native_frame_vector3_dominant_axis::transfer_port(p, 0x123000u, 0x123005u)) return 1;
        ++ref_tests;
    }
    {
        // watching refusal on 0x32b3c5, 0x32b3d6, 0x1ce720, 0x244d00
        Harness h; h.init_services(); h.mount_page(stack, 0x2000u); h.mount_page(0x300000u);
        h.watching = true;
        Abi abi = make_abi(rng, stack + 0x1000u); abi.gp[0] = 0x300100u; abi.gp[2] = 0x300200u;
        WState s(h.bank, h.empty_obs, h.services, Image::TitleUpdate15); s.load(abi);
        halo2::native_frame_crt_clearfp::Scope<Harness> sc1(h.owner(), h.services, h);
        halo2::native_frame_crt_controlfp::Scope<Harness> sc2(h.owner(), h.services, h);
        halo2::native_frame_anim_channel_init::Scope<Harness> sc3(h.owner(), h.services, h);
        halo2::native_frame_camera_sample_push::Scope<Harness> sc4(h.owner(), h.services, h);
        MockPort p{s, s.gp, s.flags, &h.pc};
        if (halo2::native_frame_crt_clearfp::transfer_port(p, 0x32b000u, 0x32b005u)) return 1;
        if (halo2::native_frame_crt_controlfp::transfer_port(p, 0x32b100u, 0x32b105u)) return 1;
        if (halo2::native_frame_anim_channel_init::transfer_port(p, 0x1ce000u, 0x1ce005u)) return 1;
        if (halo2::native_frame_camera_sample_push::transfer_port(p, 0x244000u, 0x244005u)) return 1;
        ref_tests += 4;
    }

    std::printf("PASS wave22: %d differential, %d refusal\n", diff, ref_tests);
    return 0;
}
