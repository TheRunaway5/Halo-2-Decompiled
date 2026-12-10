#pragma once
// Boundary adapter for clamped scalar range normalizer, 12DB00
// (native_tu15_sound_range_normalize_systems.hpp).
// ABI: CL = invert_step, stack (float lo, float hi, float val) -> XMM0 (RET 12).
// HALO2_REFERENCE_SOUND_RANGE_NORMALIZE=1 restores the translated body.
// HALO2_VERIFY_SOUND_RANGE_NORMALIZE=1 records the native run and replays
// the unmodified translated body against it.
#include "audio/native_tu15_sound_range_normalize_systems.hpp"
#include "gameplay/native_tu15_small_queries_common.hpp"
#include <bit>
#include <cmath>
#include <xmmintrin.h>

namespace halo2::native_sound_range_normalize_detail {
using native_object_tick_detail::Trace;
using namespace native_object_tick_detail::boundary;
using native_small_queries_detail::flag;
using native_small_queries_detail::VerifySummary;
using native_small_queries_detail::run_owner;
namespace logic = halo2::native_sound_range_normalize;
using Access = logic::sound_range_normalize::Access;
using Outcome = logic::sound_range_normalize::Outcome;

inline bool reference_mode() { static const bool v = flag("HALO2_REFERENCE_SOUND_RANGE_NORMALIZE"); return v; }
inline bool verify_mode() { static const bool v = flag("HALO2_VERIFY_SOUND_RANGE_NORMALIZE"); return v; }
enum Branch : unsigned {
    clamped_zero,
    normalized_in_range,
    clamped_one,
    degenerate_zero,
    degenerate_one,
    branch_count,
};
static_assert(unsigned(Outcome::degenerate_one) == Branch::degenerate_one);
inline std::atomic<std::uint64_t> &coverage() { static std::atomic<std::uint64_t> v{0}; return v; }
inline VerifySummary &summary() { static VerifySummary v{"Sound range normalize"}; return v; }

inline constexpr std::uint32_t sites[]{
    0x12db00u, 0x12db04u, 0x12db0au, 0x12db16u, 0x12db1cu,
    0x12db22u, 0x12db3cu, 0x12db4fu, 0x12db55u, 0x12db72u,
};
static_assert(sizeof(sites) / sizeof(sites[0]) == unsigned(Access::unit_one_degen_read) + 1u);

inline __m128 scalar(std::uint32_t bits) { return _mm_set_ss(std::bit_cast<float>(bits)); }

template<class State> struct Adapter : Port<State> {
    Adapter(State &s, std::uint32_t *c, Trace<State> *t) : Port<State>(s, c, t, {}) {}

    std::uint32_t instruction(Access a, std::uint32_t) const { return sites[unsigned(a)]; }
    std::uint32_t arg_addr(std::uint32_t off) const { return this->gp[esp] + off; }
    std::uint32_t epsilon_addr() const { return logic::epsilon_global; }

    void push_x87_lo(std::uint32_t lo_bits) {
        this->s.fp.push(physics_step_detail::ext(physics_step_detail::f(lo_bits)));
        this->s.fp.status &= ~0x200u;
    }

    void sub_abs_x87_hi(std::uint32_t hi_bits) {
        this->s.fp.st(0) = physics_step_detail::sub(
            this->s.fp.st(0), physics_step_detail::ext(physics_step_detail::f(hi_bits)));
        this->s.fp.st(0) = std::fabs(this->s.fp.st(0));
        this->s.fp.status &= ~0x200u;
    }

    bool is_degenerate_span(std::uint32_t eps_bits) {
        this->s.fp.push(physics_step_detail::ext(physics_step_detail::f(eps_bits)));
        this->s.fp.status &= ~0x200u;
        this->s.compare_and_pop(this->s.fp.st(1));
        this->flags = this->s.flags;
        this->s.fp.st(0) = this->s.fp.st(0);
        this->s.fp.status &= ~0x200u;
        this->s.fp.pop();
        return !this->flags.cf && !this->flags.zf;
    }

    bool compute_t_below_zero(std::uint32_t lo_bits, std::uint32_t val_bits, std::uint32_t hi_bits) {
        auto &x = this->s.xmm;
        x[1] = scalar(lo_bits);
        x[0] = scalar(val_bits);
        x[2] = scalar(hi_bits);
        x[0] = _mm_sub_ss(x[0], x[1]);
        x[2] = _mm_sub_ss(x[2], x[1]);
        x[1] = _mm_xor_ps(x[1], x[1]);
        x[0] = _mm_div_ss(x[0], x[2]);
        this->flags.scalar_compare(x[1], x[0], false);
        return !this->flags.cf && !this->flags.zf;
    }

    bool t_at_or_below_one(std::uint32_t one_bits) {
        this->s.xmm[1] = scalar(one_bits);
        this->flags.scalar_compare(this->s.xmm[0], this->s.xmm[1], false);
        return this->flags.cf || this->flags.zf;
    }

    void clamp_xmm0_from_xmm1() { this->s.xmm[0] = this->s.xmm[1]; }

    bool degenerate_selects_zero(std::uint32_t lo_bits, std::uint32_t val_bits) {
        auto &gp = this->gp;
        this->s.xmm[0] = scalar(lo_bits);
        this->flags.scalar_compare(this->s.xmm[0], scalar(val_bits), false);
        if (this->flags.cf || this->flags.zf) {
            gp[eax] = this->flags.logic(gp[eax] ^ gp[eax], 4);
        } else {
            gp[eax] = 1u;
        }
        gp[ecx] = gp[ecx] & 0xffu;
        this->flags.minus(gp[eax], gp[ecx], 4);
        return this->flags.zf;
    }

    void finish_zero() {
        this->s.xmm[0] = _mm_xor_ps(this->s.xmm[0], this->s.xmm[0]);
        this->ret(0x12db6fu, logic::stack_cleanup_bytes);
        this->publish(0x12db6fu);
    }

    void finish_degen_one() {
        this->ret(0x12db7au, logic::stack_cleanup_bytes);
        this->publish(0x12db7au);
    }

    void finish_ret() {
        this->ret(0x12db4cu, logic::stack_cleanup_bytes);
        this->publish(0x12db4cu);
    }

    void loaded(Access a, std::uint32_t, std::uint32_t v) {
        using enum Access;
        if (a == lo_sse_read || a == unit_one_clamp_read) this->s.xmm[1] = scalar(v);
        else if (a == val_sse_read || a == degen_lo_read || a == unit_one_degen_read) this->s.xmm[0] = scalar(v);
        else if (a == hi_sse_read) this->s.xmm[2] = scalar(v);
    }

    void stored(Access, std::uint32_t, std::uint32_t) {}

    void run() {
        Memory<Adapter> memory{*this};
        const auto outcome = logic::sound_range_normalize::run(memory, *this);
        this->reached(unsigned(outcome));
    }
};

template<class State, class Reference>
bool bridge(State &s, Reference reference) {
    return run_owner(s, 0x12db00u, 0x12db7au, reference_mode(), verify_mode(), coverage(), summary(), reference,
        [](State &v, std::uint32_t *c, Trace<State> *t) { return Adapter<State>(v, c, t); });
}
} // namespace halo2::native_sound_range_normalize_detail
