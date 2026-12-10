#pragma once
// Boundary adapter for sound random scalar range evaluator, 127D70
// (native_tu15_sound_random_scalar_systems.hpp).
// ABI: EAX = sound_def_ptr; returns float bits in EAX.
// HALO2_REFERENCE_SOUND_RANDOM_SCALAR=1 restores the translated body.
// HALO2_VERIFY_SOUND_RANDOM_SCALAR=1 records the native run and replays the
// unmodified translated body against it.
#include "audio/native_tu15_sound_random_scalar_systems.hpp"
#include "gameplay/native_tu15_small_queries_common.hpp"
#include "physics/runtime/native_tu15_matrix_leaves.hpp"
#include "physics/runtime/native_tu15_world_leaves.hpp"
#include "physics/runtime/physics_solver_internal.hpp"
#include <bit>
#include <stdexcept>

namespace halo2::native_sound_random_scalar_detail {
using native_object_tick_detail::Trace;
using namespace native_object_tick_detail::boundary;
using native_small_queries_detail::flag;
using native_small_queries_detail::VerifySummary;
using native_small_queries_detail::run_owner;
using native_tu15_leaves::ordered_mul_ss;
using native_world_leaves_detail::ordered_add_ss;
namespace logic = halo2::native_sound_random_scalar;
namespace fp_math = halo2::physics_step_detail;
using Access = logic::sound_random_scalar::Access;
using Outcome = logic::sound_random_scalar::Outcome;

inline bool reference_mode() { static const bool v = flag("HALO2_REFERENCE_SOUND_RANDOM_SCALAR"); return v; }
inline bool verify_mode() { static const bool v = flag("HALO2_VERIFY_SOUND_RANDOM_SCALAR"); return v; }
enum Branch : unsigned { sampled, signed_fixup, branch_count };
static_assert(unsigned(Outcome::signed_fixup) == Branch::signed_fixup);
inline std::atomic<std::uint64_t> &coverage() { static std::atomic<std::uint64_t> v{0}; return v; }
inline VerifySummary &summary() { static VerifySummary v{"Sound random scalar"}; return v; }

inline std::uint32_t x87_single_spill(long double x, std::uint16_t &status) {
#if (defined(__i386__) || defined(__x86_64__)) && !defined(_MSC_VER)
    float result;
    std::uint16_t actual;
    asm volatile("fldt %2\n\tfstps %0\n\tfnstsw %1"
                 : "=m"(result), "=m"(actual)
                 : "m"(x)
                 : "st");
    status = static_cast<std::uint16_t>((status & ~0x200u) | (actual & 0x200u));
    return std::bit_cast<std::uint32_t>(result);
#else
    (void)x;
    (void)status;
    throw std::runtime_error("Required TU1.5 FSTP32 backend unavailable");
#endif
}

inline constexpr std::uint32_t sites[]{
    0x127d73u, 0x127d77u, 0x127d80u, 0x127d83u, 0x127d89u,
    0x127d98u, 0x127da0u, 0x127da4u, 0x127daau, 0x127db0u,
    0x127db6u, 0x127db9u, 0x127dbcu, 0x127dbfu, 0x127dc4u,
    0x127dc8u, 0x127dd0u, 0x127ddau, 0x127de0u, 0x127de7u,
    0x127decu, 0x127df1u,
};
static_assert(sizeof(sites) / sizeof(sites[0]) == unsigned(Access::result_load) + 1u);

template<class State> struct Adapter : Port<State> {
    Adapter(State &s, std::uint32_t *c, Trace<State> *t) : Port<State>(s, c, t, {}) {}

    std::uint32_t instruction(Access a, std::uint32_t) { return sites[unsigned(a)]; }

    void open_frame() {
        this->gp[esp] = this->flags.minus(this->gp[esp], logic::stack_frame_bytes, 4);
    }

    std::uint32_t slot_addr(std::uint32_t off) const { return this->gp[esp] + off; }

    std::uint32_t scale_offset(std::uint32_t idx) {
        this->gp[eax] = this->flags.product(idx, logic::scale_entry_stride);
        return this->gp[eax];
    }

    std::uint32_t add_scales_base(std::uint32_t idx_off, std::uint32_t scales_base) {
        this->gp[eax] = this->flags.plus(idx_off, scales_base, 4);
        return this->gp[eax];
    }

    std::uint32_t advance_seed(std::uint32_t seed) {
        auto &gp = this->gp;
        gp[ecx] = this->flags.product(seed, logic::lcg_multiplier);
        gp[ecx] = this->flags.plus(gp[ecx], logic::lcg_increment, 4);
        return gp[ecx];
    }

    std::uint32_t extract_u16(std::uint32_t seed) {
        auto &gp = this->gp;
        gp[ecx] = this->flags.right(seed, 0x10u, 4, false);
        this->flags.logic(gp[ecx] & gp[ecx], 4);
        return gp[ecx];
    }

    void push_i32_x87(std::uint32_t bits) {
        this->s.fp.push(static_cast<long double>(std::bit_cast<std::int32_t>(bits)));
        this->s.fp.status &= ~0x200u;
    }

    bool needs_signed_fixup() const { return this->flags.sf != this->flags.of; }

    void add_x87_f32(std::uint32_t bits) {
        this->s.fp.st(0) = fp_math::add(this->s.fp.st(0), fp_math::ext(std::bit_cast<float>(bits)));
    }

    void mul_x87_f32(std::uint32_t bits) {
        this->s.fp.st(0) = fp_math::mul(this->s.fp.st(0), fp_math::ext(std::bit_cast<float>(bits)));
    }

    std::uint32_t spill_pop_x87_f32() {
        const std::uint32_t bits = x87_single_spill(this->s.fp.st(0), this->s.fp.status);
        this->s.fp.pop();
        return bits;
    }

    void load_xmm0_ss(std::uint32_t bits) { this->s.xmm[0] = _mm_set_ss(std::bit_cast<float>(bits)); }
    void load_xmm1_ss(std::uint32_t bits) { this->s.xmm[1] = _mm_set_ss(std::bit_cast<float>(bits)); }
    void sub_xmm0_xmm1() { this->s.xmm[0] = _mm_sub_ss(this->s.xmm[0], this->s.xmm[1]); }
    void mul_xmm0_ss(std::uint32_t bits) {
        this->s.xmm[0] = ordered_mul_ss(this->s.xmm[0], _mm_set_ss(std::bit_cast<float>(bits)));
    }
    void add_xmm0_xmm1() { this->s.xmm[0] = ordered_add_ss(this->s.xmm[0], this->s.xmm[1]); }
    void add_xmm0_ss(std::uint32_t bits) {
        this->s.xmm[0] = ordered_add_ss(this->s.xmm[0], _mm_set_ss(std::bit_cast<float>(bits)));
    }
    std::uint32_t xmm0_low_bits() const { return std::bit_cast<std::uint32_t>(_mm_cvtss_f32(this->s.xmm[0])); }

    void close_frame() {
        this->gp[esp] = this->flags.plus(this->gp[esp], logic::stack_frame_bytes, 4);
        this->ret(0x127df7u, 0u);
        this->publish(0x127df7u);
    }

    void loaded(Access a, std::uint32_t, std::uint32_t v) {
        auto &gp = this->gp;
        using enum Access;
        switch (a) {
        case scale_index:
            gp[eax] = logic::widen16(v);
            break;
        case sound_gestalt_ptr:
        case rng_seed_load:
            gp[ecx] = v;
            break;
        case rng_state_ptr:
        case range_max_load:
            gp[edx] = v;
            break;
        case range_base_load:
        case result_load:
            gp[eax] = v;
            break;
        default:
            break;
        }
    }

    void stored(Access, std::uint32_t, std::uint32_t) {}

    void run() {
        Memory<Adapter> memory{*this};
        const auto outcome = logic::sound_random_scalar::sample(memory, *this, this->gp[eax]);
        this->reached(unsigned(outcome));
    }
};

template<class State, class Reference> bool bridge(State &s, Reference reference) {
    return run_owner(s, 0x127d70u, 0x127df7u, reference_mode(), verify_mode(), coverage(), summary(), reference,
        [&](State &v, std::uint32_t *c, Trace<State> *t) { return Adapter<State>(v, c, t); });
}
} // namespace halo2::native_sound_random_scalar_detail
