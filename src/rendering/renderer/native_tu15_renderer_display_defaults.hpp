#pragma once
// Boundary adapter for renderer display defaults initializer, 169D0
// (native_tu15_renderer_display_defaults_systems.hpp).
// ABI: void(void) (RET 0).
// HALO2_REFERENCE_RENDERER_DISPLAY_DEFAULTS=1 restores the translated body.
// HALO2_VERIFY_RENDERER_DISPLAY_DEFAULTS=1 records the native run and replays
// the unmodified translated body against it.
#include "gameplay/native_tu15_small_queries_common.hpp"
#include "rendering/renderer/native_tu15_renderer_display_defaults_systems.hpp"

namespace halo2::native_renderer_display_defaults_detail {
using native_object_tick_detail::Trace;
using namespace native_object_tick_detail::boundary;
using native_small_queries_detail::flag;
using native_small_queries_detail::VerifySummary;
using native_small_queries_detail::run_owner;
namespace logic = halo2::native_renderer_display_defaults;
using Access = logic::renderer_display_defaults::Access;
using Outcome = logic::renderer_display_defaults::Outcome;

inline bool reference_mode() { static const bool v = flag("HALO2_REFERENCE_RENDERER_DISPLAY_DEFAULTS"); return v; }
inline bool verify_mode() { static const bool v = flag("HALO2_VERIFY_RENDERER_DISPLAY_DEFAULTS"); return v; }
enum Branch : unsigned { refresh_rate_kept, refresh_rate_defaulted, branch_count };
static_assert(unsigned(Outcome::refresh_rate_defaulted) == Branch::refresh_rate_defaulted);
inline std::atomic<std::uint64_t> &coverage() { static std::atomic<std::uint64_t> v{0}; return v; }
inline VerifySummary &summary() { static VerifySummary v{"Renderer display defaults"}; return v; }

inline constexpr std::uint32_t sites[]{
    0x169d0u, 0x169d8u, 0x169ddu, 0x169e3u, 0x169edu, 0x169f7u, 0x169fcu, 0x16a04u,
};
static_assert(sizeof(sites) / sizeof(sites[0]) == unsigned(Access::refresh_rate_write) + 1u);

template<class State> struct Adapter : Port<State> {
    Adapter(State &s, std::uint32_t *c, Trace<State> *t) : Port<State>(s, c, t, {}) {}

    std::uint32_t instruction(Access a, std::uint32_t) const { return sites[unsigned(a)]; }

    bool test_rate_zero(std::uint32_t rate) {
        this->flags.minus(rate & 0xffffu, 0u, 2);
        return this->flags.zf;
    }

    void finish() {
        this->ret(0x16a0du, 0u);
        this->publish(0x16a0du);
    }

    void loaded(Access a, std::uint32_t, std::uint32_t v) {
        using enum Access;
        if (a == default_param_a_read) this->gp[eax] = v;
        else if (a == default_param_b_read) this->gp[ecx] = v;
    }

    void stored(Access, std::uint32_t, std::uint32_t) {}

    void run() {
        Memory<Adapter> memory{*this};
        const auto outcome = logic::renderer_display_defaults::run(memory, *this);
        this->reached(unsigned(outcome));
    }
};

template<class State, class Reference>
bool bridge(State &s, Reference reference) {
    return run_owner(s, 0x169d0u, 0x16a0du, reference_mode(), verify_mode(), coverage(), summary(), reference,
        [](State &v, std::uint32_t *c, Trace<State> *t) { return Adapter<State>(v, c, t); });
}
} // namespace halo2::native_renderer_display_defaults_detail
