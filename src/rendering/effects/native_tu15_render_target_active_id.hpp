#pragma once
// Boundary adapter for active primary render-target selector, 25940
// (native_tu15_render_target_active_id_systems.hpp).
// ABI: EAX = active target index (0x14, 0x12, or -1) (RET 0).
// HALO2_REFERENCE_RENDER_TARGET_ACTIVE_ID=1 restores the translated body.
// HALO2_VERIFY_RENDER_TARGET_ACTIVE_ID=1 records the native run and replays
// the unmodified translated body against it.
#include "gameplay/native_tu15_small_queries_common.hpp"
#include "rendering/effects/native_tu15_render_target_active_id_systems.hpp"

namespace halo2::native_render_target_active_id_detail {
using native_object_tick_detail::Trace;
using namespace native_object_tick_detail::boundary;
using native_small_queries_detail::flag;
using native_small_queries_detail::VerifySummary;
using native_small_queries_detail::run_owner;
namespace logic = halo2::native_render_target_active_id;
using Access = logic::render_target_active_id::Access;
using Outcome = logic::render_target_active_id::Outcome;

inline bool reference_mode() { static const bool v = flag("HALO2_REFERENCE_RENDER_TARGET_ACTIVE_ID"); return v; }
inline bool verify_mode() { static const bool v = flag("HALO2_VERIFY_RENDER_TARGET_ACTIVE_ID"); return v; }
enum Branch : unsigned { selected_20, selected_18, none_active, branch_count };
static_assert(unsigned(Outcome::none_active) == Branch::none_active);
inline std::atomic<std::uint64_t> &coverage() { static std::atomic<std::uint64_t> v{0}; return v; }
inline VerifySummary &summary() { static VerifySummary v{"Render target active id"}; return v; }

inline constexpr std::uint32_t sites[]{
    0x25940u, 0x2594du, 0x2595du, 0x25967u,
};
static_assert(sizeof(sites) / sizeof(sites[0]) == unsigned(Access::target18_disabled_read) + 1u);

template<class State> struct Adapter : Port<State> {
    Adapter(State &s, std::uint32_t *c, Trace<State> *t) : Port<State>(s, c, t, {}) {}

    std::uint32_t instruction(Access a, std::uint32_t) const { return sites[unsigned(a)]; }

    void init_default_invalid() {
        this->gp[eax] = this->flags.logic(this->gp[eax] | logic::invalid_target_id, 4);
    }

    bool test_dword_nonzero(std::uint32_t v) {
        this->flags.logic(v & v, 4);
        return !this->flags.zf;
    }

    bool test_byte_zero(std::uint32_t v) {
        const std::uint32_t lo = v & 0xffu;
        this->flags.logic(lo & lo, 1);
        return this->flags.zf;
    }

    void finish_selected_20() {
        this->gp[eax] = logic::target_20_index;
        this->ret(0x2595cu, 0u);
        this->publish(0x2595cu);
    }

    void finish_selected_18() {
        this->gp[eax] = logic::target_18_index;
        this->ret(0x25976u, 0u);
        this->publish(0x25976u);
    }

    void finish_none() {
        this->ret(0x25976u, 0u);
        this->publish(0x25976u);
    }

    void loaded(Access a, std::uint32_t, std::uint32_t v) {
        using enum Access;
        if (a == target20_handle_read || a == target18_handle_read) this->gp[ecx] = v;
        else set_low_byte(this->gp[ecx], v);
    }

    void stored(Access, std::uint32_t, std::uint32_t) {}

    void run() {
        Memory<Adapter> memory{*this};
        const auto outcome = logic::render_target_active_id::run(memory, *this);
        this->reached(unsigned(outcome));
    }
};

template<class State, class Reference>
bool bridge(State &s, Reference reference) {
    return run_owner(s, 0x25940u, 0x25976u, reference_mode(), verify_mode(), coverage(), summary(), reference,
        [](State &v, std::uint32_t *c, Trace<State> *t) { return Adapter<State>(v, c, t); });
}
} // namespace halo2::native_render_target_active_id_detail
