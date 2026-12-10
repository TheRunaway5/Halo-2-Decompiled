#pragma once
// Boundary adapter for float-to-ARGB-alpha byte packer, 134AD0
// (native_tu15_float_to_argb_alpha_systems.hpp).
// ABI: cdecl (float alpha) -> EAX = packed alpha << 24 (RET 0).
// HALO2_REFERENCE_FLOAT_TO_ARGB_ALPHA=1 restores the translated body.
// HALO2_VERIFY_FLOAT_TO_ARGB_ALPHA=1 records the native run and replays
// the unmodified translated body against it.
#include "campaign/native_tu15_float_to_argb_alpha_systems.hpp"
#include "gameplay/native_tu15_small_queries_common.hpp"
#include "physics/runtime/physics_contact_runtime_internal.hpp"
#include <bit>
#include <xmmintrin.h>

namespace halo2::native_float_to_argb_alpha_detail {
using native_object_tick_detail::Trace;
using namespace native_object_tick_detail::boundary;
using native_small_queries_detail::flag;
using native_small_queries_detail::VerifySummary;
using native_small_queries_detail::run_owner;
namespace logic = halo2::native_float_to_argb_alpha;
using Access = logic::float_to_argb_alpha::Access;
using Outcome = logic::float_to_argb_alpha::Outcome;

inline bool reference_mode() { static const bool v = flag("HALO2_REFERENCE_FLOAT_TO_ARGB_ALPHA"); return v; }
inline bool verify_mode() { static const bool v = flag("HALO2_VERIFY_FLOAT_TO_ARGB_ALPHA"); return v; }
enum Branch : unsigned { packed_alpha, branch_count };
static_assert(unsigned(Outcome::packed_alpha) == Branch::packed_alpha);
inline std::atomic<std::uint64_t> &coverage() { static std::atomic<std::uint64_t> v{0}; return v; }
inline VerifySummary &summary() { static VerifySummary v{"Float to ARGB alpha"}; return v; }

inline __m128 scalar(std::uint32_t bits) { return _mm_set_ss(std::bit_cast<float>(bits)); }

inline constexpr std::uint32_t sites[]{
    0x134ad3u, 0x134adbu, 0x134ae1u, 0x134ae8u, 0x134aecu,
    0x134af2u, 0x134af5u, 0x134af5u, 0x134af9u,
};
static_assert(sizeof(sites) / sizeof(sites[0]) == unsigned(Access::local_ret_read) + 1u);

template<class State> struct Adapter : Port<State> {
    Adapter(State &s, std::uint32_t *c, Trace<State> *t) : Port<State>(s, c, t, {}) {}

    std::uint32_t instruction(Access a, std::uint32_t) const { return sites[unsigned(a)]; }
    std::uint32_t esp_off(std::uint32_t off) const { return this->gp[esp] + off; }

    void sub_stack() {
        this->gp[esp] = this->flags.minus(this->gp[esp], logic::stack_frame_bytes, 4);
    }

    void x87_push(std::uint32_t bits) {
        this->s.fp.push(physics_step_detail::ext(physics_step_detail::f(bits)));
        this->s.fp.status &= ~0x200u;
    }

    std::uint32_t x87_mul_spill(std::uint32_t sc_bits) {
        this->s.fp.push(physics_step_detail::ext(physics_step_detail::f(sc_bits)));
        this->s.fp.status &= ~0x200u;
        this->s.fp.st(1) = physics_step_detail::mul(this->s.fp.st(1), this->s.fp.st(0));
        this->s.fp.pop();
        const std::uint32_t v = physics_contact_runtime_detail::integer_spill(this->s.fp.st(0), this->s.fp.status);
        this->s.fp.pop();
        return v;
    }

    std::uint32_t shift_alpha(std::uint32_t v) {
        return this->flags.shift(v, logic::alpha_shift_bits, 4);
    }

    void finish() {
        this->gp[esp] = this->flags.plus(this->gp[esp], logic::stack_frame_bytes, 4);
        this->ret(0x134affu, 0u);
        this->publish(0x134affu);
    }

    void loaded(Access a, std::uint32_t, std::uint32_t v) {
        using enum Access;
        if (a == scale_global_read) this->s.xmm[0] = scalar(v);
        else if (a == local_ret_read) this->gp[eax] = v;
    }

    void stored(Access, std::uint32_t, std::uint32_t) {}

    void run() {
        Memory<Adapter> memory{*this};
        const auto outcome = logic::float_to_argb_alpha::run(memory, *this);
        this->reached(unsigned(outcome));
    }
};

template<class State, class Reference>
bool bridge(State &s, Reference reference) {
    return run_owner(s, 0x134ad0u, 0x134affu, reference_mode(), verify_mode(), coverage(), summary(), reference,
        [](State &v, std::uint32_t *c, Trace<State> *t) { return Adapter<State>(v, c, t); });
}
} // namespace halo2::native_float_to_argb_alpha_detail
