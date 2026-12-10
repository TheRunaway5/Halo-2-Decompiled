#pragma once
// Boundary adapter for renderer display bounds initializer, 16A10
// (native_tu15_renderer_display_bounds_systems.hpp).
// ABI: XMM0 = scale, ECX = vertical_margin, EDX = horizontal_margin (RET 0).
// HALO2_REFERENCE_RENDERER_DISPLAY_BOUNDS=1 restores the translated body.
// HALO2_VERIFY_RENDERER_DISPLAY_BOUNDS=1 records the native run and replays
// the unmodified translated body against it.
#include "gameplay/native_tu15_small_queries_common.hpp"
#include "physics/runtime/native_tu15_matrix_leaves.hpp"
#include "rendering/renderer/native_tu15_renderer_display_bounds_systems.hpp"
#include <bit>
#include <xmmintrin.h>

namespace halo2::native_renderer_display_bounds_detail {
using native_object_tick_detail::Trace;
using namespace native_object_tick_detail::boundary;
using native_small_queries_detail::flag;
using native_small_queries_detail::VerifySummary;
using native_small_queries_detail::run_owner;
namespace logic = halo2::native_renderer_display_bounds;
using Access = logic::renderer_display_bounds::Access;
using Outcome = logic::renderer_display_bounds::Outcome;

inline bool reference_mode() { static const bool v = flag("HALO2_REFERENCE_RENDERER_DISPLAY_BOUNDS"); return v; }
inline bool verify_mode() { static const bool v = flag("HALO2_VERIFY_RENDERER_DISPLAY_BOUNDS"); return v; }
enum Branch : unsigned { initialized, branch_count };
static_assert(unsigned(Outcome::initialized) == Branch::initialized);
inline std::atomic<std::uint64_t> &coverage() { static std::atomic<std::uint64_t> v{0}; return v; }
inline VerifySummary &summary() { static VerifySummary v{"Renderer display bounds"}; return v; }

inline constexpr std::uint32_t sites[]{
    0x16a12u, 0x16a18u, 0x16a21u, 0x16a29u, 0x16a36u, 0x16a3cu,
    0x16a48u, 0x16a51u, 0x16a58u, 0x16a5fu, 0x16a66u,
};
static_assert(sizeof(sites) / sizeof(sites[0]) == unsigned(Access::safe_bottom_write) + 1u);

inline __m128 scalar(std::uint32_t bits) { return _mm_set_ss(std::bit_cast<float>(bits)); }

template<class State> struct Adapter : Port<State> {
    Adapter(State &s, std::uint32_t *c, Trace<State> *t) : Port<State>(s, c, t, {}) {}

    std::uint32_t instruction(Access a, std::uint32_t) const { return sites[unsigned(a)]; }

    void zero_eax() {
        this->gp[eax] = this->flags.logic(this->gp[eax] ^ this->gp[eax], 4);
    }

    void copy_scale_to_xmm1() { this->s.xmm[1] = this->s.xmm[0]; }

    void mul_width(std::uint32_t bits) {
        this->s.xmm[1] = native_tu15_leaves::ordered_mul_ss(this->s.xmm[1], scalar(bits));
    }

    void mul_height(std::uint32_t bits) {
        this->s.xmm[0] = native_tu15_leaves::ordered_mul_ss(this->s.xmm[0], scalar(bits));
    }

    void push_esi() { this->push(0x16a31u, this->gp[esi]); }

    std::uint32_t trunc_width() {
        this->gp[eax] = static_cast<std::uint32_t>(_mm_cvttss_si32(this->s.xmm[1]));
        return this->gp[eax];
    }

    std::uint32_t trunc_height() {
        this->gp[eax] = static_cast<std::uint32_t>(_mm_cvttss_si32(this->s.xmm[0]));
        return this->gp[eax];
    }

    std::uint32_t sub_horizontal(std::uint32_t right_dw, std::uint32_t h_margin) {
        this->gp[esi] = this->flags.minus(right_dw, h_margin, 4);
        return this->gp[esi];
    }

    std::uint32_t sub_vertical(std::uint32_t bottom_i, std::uint32_t v_margin) {
        const std::uint32_t r16 = this->flags.minus(bottom_i & 0xffffu, v_margin & 0xffffu, 2);
        this->gp[eax] = (this->gp[eax] & 0xffff0000u) | (r16 & 0xffffu);
        return r16 & 0xffffu;
    }

    void finish() {
        this->gp[esi] = this->pop(0x16a6cu);
        this->ret(0x16a6du, 0u);
        this->publish(0x16a6du);
    }

    void loaded(Access a, std::uint32_t, std::uint32_t v) {
        if (a == Access::bounds_right_reload) this->gp[esi] = v;
    }

    void stored(Access, std::uint32_t, std::uint32_t) {}

    void run() {
        Memory<Adapter> memory{*this};
        const auto outcome = logic::renderer_display_bounds::run(memory, *this, this->gp[ecx], this->gp[edx]);
        this->reached(unsigned(outcome));
    }
};

template<class State, class Reference>
bool bridge(State &s, Reference reference) {
    return run_owner(s, 0x16a10u, 0x16a6du, reference_mode(), verify_mode(), coverage(), summary(), reference,
        [](State &v, std::uint32_t *c, Trace<State> *t) { return Adapter<State>(v, c, t); });
}
} // namespace halo2::native_renderer_display_bounds_detail
