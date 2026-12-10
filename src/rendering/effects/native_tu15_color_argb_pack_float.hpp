#pragma once
// Boundary adapter for ARGB float-to-byte color packer, 134A50
// (native_tu15_color_argb_pack_float_systems.hpp).
// ABI: [ESP+4] = alpha_float, [ESP+8] = rgb_ptr -> EAX = packed ARGB (RET 0).
// HALO2_REFERENCE_COLOR_ARGB_PACK_FLOAT=1 restores the translated body.
// HALO2_VERIFY_COLOR_ARGB_PACK_FLOAT=1 records the native run and replays
// the unmodified translated body against it.
#include "rendering/effects/native_tu15_color_argb_pack_float_systems.hpp"
#include "gameplay/native_tu15_small_queries_common.hpp"
#include "physics/runtime/physics_contact_runtime_internal.hpp"
#include <bit>
#include <xmmintrin.h>

namespace halo2::native_color_argb_pack_float_detail {
using native_object_tick_detail::Trace;
using namespace native_object_tick_detail::boundary;
using native_small_queries_detail::flag;
using native_small_queries_detail::VerifySummary;
using native_small_queries_detail::run_owner;
namespace logic = halo2::native_color_argb_pack_float;
using Access = logic::color_argb_pack_float::Access;
using Outcome = logic::color_argb_pack_float::Outcome;

inline bool reference_mode() { static const bool v = flag("HALO2_REFERENCE_COLOR_ARGB_PACK_FLOAT"); return v; }
inline bool verify_mode() { static const bool v = flag("HALO2_VERIFY_COLOR_ARGB_PACK_FLOAT"); return v; }
enum Branch : unsigned { packed, branch_count };
static_assert(unsigned(Outcome::packed) + 1u == Branch::branch_count);
inline std::atomic<std::uint64_t> &coverage() { static std::atomic<std::uint64_t> v{0}; return v; }
inline VerifySummary &summary() { static VerifySummary v{"Color ARGB pack float"}; return v; }

inline constexpr std::uint32_t sites[]{
    0x134a53u, // scale_255_read
    0x134a5bu, // local_scale_write
    0x134a61u, // local_accum_zero_write
    0x134a68u, // arg_rgb_ptr_read
    0x134a6cu, // arg_alpha_read
    0x134a70u, // rgb_r_read
    0x134a72u, // rgb_g_read
    0x134a75u, // rgb_b_read
    0x134a78u, // local_scale_x87_read
    0x134a84u, // spill_b_write
    0x134a87u, // spill_b_mask_read
    0x134a87u, // spill_b_mask_write
    0x134a8eu, // spill_b_load_read
    0x134a91u, // spill_g_write
    0x134a94u, // spill_g_mask_read
    0x134a94u, // spill_g_mask_write
    0x134a9bu, // spill_g_shl_read
    0x134a9bu, // spill_g_shl_write
    0x134a9fu, // spill_g_or_read
    0x134aa2u, // spill_r_write
    0x134aa5u, // spill_r_mask_read
    0x134aa5u, // spill_r_mask_write
    0x134aacu, // spill_r_shl_read
    0x134aacu, // spill_r_shl_write
    0x134ab0u, // spill_r_or_read
    0x134ab3u, // spill_a_write
    0x134ab6u, // spill_a_shl_read
    0x134ab6u, // spill_a_shl_write
    0x134abau, // spill_a_or_read
    0x134abdu, // local_result_write
    0x134ac0u, // local_result_read
};
static_assert(sizeof(sites) / sizeof(sites[0]) == unsigned(Access::local_result_read) + 1u);

template<class State> struct Adapter : Port<State> {
    Adapter(State &s, std::uint32_t *c, Trace<State> *t) : Port<State>(s, c, t, {}) {}

    std::uint32_t instruction(Access a, std::uint32_t) const { return sites[unsigned(a)]; }
    std::uint32_t esp_off(std::uint32_t off) const { return this->gp[esp] + off; }

    void sub_esp() {
        this->gp[esp] = this->flags.minus(this->gp[esp], logic::stack_frame_bytes, 4);
    }

    void set_xmm0(std::uint32_t bits) {
        this->s.xmm[0] = _mm_set_ss(std::bit_cast<float>(bits));
    }

    void x87_push(std::uint32_t bits) {
        this->s.fp.push(physics_step_detail::ext(physics_step_detail::f(bits)));
    }

    void x87_push_and_scale_all(std::uint32_t scale_bits) {
        this->s.fp.push(physics_step_detail::ext(physics_step_detail::f(scale_bits)));
        this->s.fp.st(4) = physics_step_detail::mul(this->s.fp.st(4), this->s.fp.st(0));
        this->s.fp.st(3) = physics_step_detail::mul(this->s.fp.st(3), this->s.fp.st(0));
        this->s.fp.st(2) = physics_step_detail::mul(this->s.fp.st(2), this->s.fp.st(0));
        this->s.fp.st(1) = physics_step_detail::mul(this->s.fp.st(1), this->s.fp.st(0));
        this->s.fp.pop();
    }

    std::uint32_t x87_integer_spill() {
        return physics_contact_runtime_detail::integer_spill(this->s.fp.st(0), this->s.fp.status);
    }

    std::uint32_t mask_byte(std::uint32_t v) { return this->flags.logic(v & 0xffu, 4); }
    std::uint32_t shl_bits(std::uint32_t v, std::uint32_t shift) { return this->flags.shift(v, shift, 4); }
    std::uint32_t or_accum(std::uint32_t acc, std::uint32_t v) {
        this->gp[edx] = this->flags.logic(acc | v, 4);
        return this->gp[edx];
    }

    void loaded(Access a, std::uint32_t, std::uint32_t value) {
        using enum Access;
        if (a == arg_rgb_ptr_read || a == spill_b_load_read) this->gp[edx] = value;
        else if (a == local_result_read) this->gp[eax] = value;
    }

    void stored(Access a, std::uint32_t, std::uint32_t) {
        using enum Access;
        if (a == spill_b_write || a == spill_g_write || a == spill_r_write || a == spill_a_write) {
            this->s.fp.pop();
        }
    }

    void finish() {
        this->gp[esp] = this->flags.plus(this->gp[esp], logic::stack_frame_bytes, 4);
        this->ret(0x134ac6u, 0u);
        this->publish(0x134ac6u);
    }

    void run() {
        Memory<Adapter> memory{*this};
        const auto outcome = logic::color_argb_pack_float::run(memory, *this);
        this->reached(unsigned(outcome));
    }
};

template<class State, class Reference>
bool bridge(State &s, Reference reference) {
    return run_owner(s, 0x134a50u, 0x134ac6u, reference_mode(), verify_mode(), coverage(), summary(), reference,
        [&](State &v, std::uint32_t *c, Trace<State> *t) { return Adapter<State>(v, c, t); });
}
} // namespace halo2::native_color_argb_pack_float_detail
