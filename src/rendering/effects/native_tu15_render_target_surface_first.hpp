#pragma once
// Boundary adapter for render-target primary surface descriptor getter, 1DCD0
// (native_tu15_render_target_surface_first_systems.hpp).
// ABI: EAX = target_index -> EAX = entry + 0x18 or 0 (RET 0).
// HALO2_REFERENCE_RENDER_TARGET_SURFACE_FIRST=1 restores the translated body.
// HALO2_VERIFY_RENDER_TARGET_SURFACE_FIRST=1 records the native run and replays
// the unmodified translated body against it.
#include "gameplay/native_tu15_small_queries_common.hpp"
#include "rendering/effects/native_tu15_render_target_surface_first_systems.hpp"

namespace halo2::native_render_target_surface_first_detail {
using native_object_tick_detail::Trace;
using namespace native_object_tick_detail::boundary;
using native_small_queries_detail::flag;
using native_small_queries_detail::VerifySummary;
using native_small_queries_detail::run_owner;
namespace logic = halo2::native_render_target_surface_first;
using Access = logic::render_target_surface_first::Access;
using Outcome = logic::render_target_surface_first::Outcome;

inline bool reference_mode() { static const bool v = flag("HALO2_REFERENCE_RENDER_TARGET_SURFACE_FIRST"); return v; }
inline bool verify_mode() { static const bool v = flag("HALO2_VERIFY_RENDER_TARGET_SURFACE_FIRST"); return v; }
enum Branch : unsigned { null_handle, disabled, nonpositive_count, surface_found, branch_count };
static_assert(unsigned(Outcome::surface_found) == Branch::surface_found);
inline std::atomic<std::uint64_t> &coverage() { static std::atomic<std::uint64_t> v{0}; return v; }
inline VerifySummary &summary() { static VerifySummary v{"Render target surface first"}; return v; }

inline constexpr std::uint32_t sites[]{
    0x1dcddu, 0x1dce9u, 0x1dcf3u,
};
static_assert(sizeof(sites) / sizeof(sites[0]) == unsigned(Access::surface_count_read) + 1u);

template<class State> struct Adapter : Port<State> {
    Adapter(State &s, std::uint32_t *c, Trace<State> *t) : Port<State>(s, c, t, {}) {}

    std::uint32_t instruction(Access a, std::uint32_t) const { return sites[unsigned(a)]; }

    std::uint32_t compute_entry(std::uint32_t index) {
        auto &gp = this->gp;
        gp[eax] = this->flags.product(index, logic::target_entry_stride);
        gp[eax] = this->flags.plus(gp[eax], logic::target_table_base, 4);
        gp[ecx] = gp[eax];
        return gp[ecx];
    }

    void zero_eax() {
        this->gp[eax] = this->flags.logic(this->gp[eax] ^ this->gp[eax], 4);
    }

    bool test_handle_nonzero(std::uint32_t h) {
        this->flags.logic(h & h, 4);
        return !this->flags.zf;
    }

    bool test_disabled_zero(std::uint32_t d) {
        const std::uint32_t lo = d & 0xffu;
        this->flags.logic(lo & lo, 1);
        return this->flags.zf;
    }

    bool test_count_positive(std::uint32_t c) {
        this->flags.logic(c & c, 4);
        return !(this->flags.zf || (this->flags.sf != this->flags.of));
    }

    void finish_null() {
        this->ret(0x1dcfdu, 0u);
        this->publish(0x1dcfdu);
    }

    void finish_found(std::uint32_t surface_ptr) {
        this->gp[eax] = surface_ptr;
        this->ret(0x1dcfdu, 0u);
        this->publish(0x1dcfdu);
    }

    void loaded(Access a, std::uint32_t, std::uint32_t v) {
        using enum Access;
        if (a == disabled_read) set_low_byte(this->gp[edx], v);
        else this->gp[edx] = v;
    }

    void stored(Access, std::uint32_t, std::uint32_t) {}

    void run() {
        Memory<Adapter> memory{*this};
        const auto outcome = logic::render_target_surface_first::run(memory, *this, this->gp[eax]);
        this->reached(unsigned(outcome));
    }
};

template<class State, class Reference>
bool bridge(State &s, Reference reference) {
    return run_owner(s, 0x1dcd0u, 0x1dcfdu, reference_mode(), verify_mode(), coverage(), summary(), reference,
        [](State &v, std::uint32_t *c, Trace<State> *t) { return Adapter<State>(v, c, t); });
}
} // namespace halo2::native_render_target_surface_first_detail
