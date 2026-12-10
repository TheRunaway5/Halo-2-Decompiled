#pragma once
// Boundary adapter for render-target indexed surface descriptor getter, 1DD00
// (native_tu15_render_target_surface_at_systems.hpp).
// ABI: EAX = target_index, EDX = surface_index -> EAX = surface_ptr or 0 (RET 0).
// HALO2_REFERENCE_RENDER_TARGET_SURFACE_AT=1 restores the translated body.
// HALO2_VERIFY_RENDER_TARGET_SURFACE_AT=1 records the native run and replays
// the unmodified translated body against it.
#include "gameplay/native_tu15_small_queries_common.hpp"
#include "rendering/effects/native_tu15_render_target_surface_at_systems.hpp"

namespace halo2::native_render_target_surface_at_detail {
using native_object_tick_detail::Trace;
using namespace native_object_tick_detail::boundary;
using native_small_queries_detail::flag;
using native_small_queries_detail::VerifySummary;
using native_small_queries_detail::run_owner;
namespace logic = halo2::native_render_target_surface_at;
using Access = logic::render_target_surface_at::Access;
using Outcome = logic::render_target_surface_at::Outcome;

inline bool reference_mode() { static const bool v = flag("HALO2_REFERENCE_RENDER_TARGET_SURFACE_AT"); return v; }
inline bool verify_mode() { static const bool v = flag("HALO2_VERIFY_RENDER_TARGET_SURFACE_AT"); return v; }
enum Branch : unsigned { null_handle, disabled, negative_index, index_out_of_range, surface_found, branch_count };
static_assert(unsigned(Outcome::surface_found) == Branch::surface_found);
inline std::atomic<std::uint64_t> &coverage() { static std::atomic<std::uint64_t> v{0}; return v; }
inline VerifySummary &summary() { static VerifySummary v{"Render target surface at"}; return v; }

inline constexpr std::uint32_t sites[]{
    0x1dd0eu, 0x1dd1bu, 0x1dd2au,
};
static_assert(sizeof(sites) / sizeof(sites[0]) == unsigned(Access::surface_count_read) + 1u);

template<class State> struct Adapter : Port<State> {
    Adapter(State &s, std::uint32_t *c, Trace<State> *t) : Port<State>(s, c, t, {}) {}

    std::uint32_t instruction(Access a, std::uint32_t) const { return sites[unsigned(a)]; }

    std::uint32_t compute_entry_and_push_esi(std::uint32_t index) {
        auto &gp = this->gp;
        gp[eax] = this->flags.product(index, logic::target_entry_stride);
        gp[eax] = this->flags.plus(gp[eax], logic::target_table_base, 4);
        gp[ecx] = gp[eax];
        this->push(0x1dd0du, gp[esi]);
        return gp[ecx];
    }

    void zero_eax() {
        this->gp[eax] = this->flags.logic(this->gp[eax] ^ this->gp[eax], 4);
    }

    bool test_handle_nonzero(std::uint32_t h) {
        this->flags.logic(h & h, 4);
        return !this->flags.zf;
    }

    void push_ebx() { this->push(0x1dd1au, this->gp[ebx]); }

    bool test_disabled_zero_and_pop_ebx(std::uint32_t d) {
        const std::uint32_t lo = d & 0xffu;
        this->flags.logic(lo & lo, 1);
        this->gp[ebx] = this->pop(0x1dd23u);
        return this->flags.zf;
    }

    bool is_negative_index(std::uint32_t idx) {
        this->flags.logic(idx & idx, 4);
        return this->flags.sf != this->flags.of;
    }

    bool index_below_count(std::uint32_t idx, std::uint32_t cnt) {
        this->flags.minus(idx, cnt, 4);
        return this->flags.sf != this->flags.of;
    }

    void finish_null() {
        this->gp[esi] = this->pop(0x1dd36u);
        this->ret(0x1dd37u, 0u);
        this->publish(0x1dd37u);
    }

    void finish_found(std::uint32_t entry, std::uint32_t idx) {
        auto &gp = this->gp;
        gp[eax] = 3u + idx + idx * 2u;
        gp[eax] = entry + gp[eax] * 8u;
        gp[esi] = this->pop(0x1dd36u);
        this->ret(0x1dd37u, 0u);
        this->publish(0x1dd37u);
    }

    void loaded(Access a, std::uint32_t, std::uint32_t v) {
        using enum Access;
        if (a == handle_read) this->gp[esi] = v;
        else if (a == disabled_read) set_low_byte(this->gp[ebx], v);
    }

    void stored(Access, std::uint32_t, std::uint32_t) {}

    void run() {
        Memory<Adapter> memory{*this};
        const auto outcome = logic::render_target_surface_at::run(memory, *this, this->gp[eax], this->gp[edx]);
        this->reached(unsigned(outcome));
    }
};

template<class State, class Reference>
bool bridge(State &s, Reference reference) {
    return run_owner(s, 0x1dd00u, 0x1dd37u, reference_mode(), verify_mode(), coverage(), summary(), reference,
        [](State &v, std::uint32_t *c, Trace<State> *t) { return Adapter<State>(v, c, t); });
}
} // namespace halo2::native_render_target_surface_at_detail
