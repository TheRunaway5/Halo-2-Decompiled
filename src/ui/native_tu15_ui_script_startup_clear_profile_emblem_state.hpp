#pragma once
// Boundary adapter for clearing active profile emblem state, 192A05
// (native_tu15_ui_script_startup_clear_profile_emblem_state_systems.hpp).
// ABI: eax = slot_index, RET 0.
#include "ui/native_tu15_ui_script_startup_clear_profile_emblem_state_systems.hpp"
#include "gameplay/native_tu15_small_queries_common.hpp"

namespace halo2::native_ui_script_startup_clear_profile_emblem_state_detail {
using native_object_tick_detail::Trace;
using namespace native_object_tick_detail::boundary;
using native_small_queries_detail::flag;
using native_small_queries_detail::VerifySummary;
using native_small_queries_detail::run_owner;
namespace logic = halo2::native_ui_script_startup_clear_profile_emblem_state;
using Access = logic::ui_script_startup_clear_profile_emblem_state::Access;
using Outcome = logic::ui_script_startup_clear_profile_emblem_state::Outcome;

inline bool reference_mode() { static const bool v = flag("HALO2_REFERENCE_UI_SCRIPT_STARTUP_CLEAR_PROFILE_EMBLEM_STATE"); return v; }
inline bool verify_mode() { static const bool v = flag("HALO2_VERIFY_UI_SCRIPT_STARTUP_CLEAR_PROFILE_EMBLEM_STATE"); return v; }
enum Branch : unsigned { inactive, cleared_no_handle, cleared_released_handle_forward, cleared_released_handle_backward, branch_count };
static_assert(unsigned(Outcome::cleared_released_handle_backward) + 1u == Branch::branch_count);
inline std::atomic<std::uint64_t> &coverage() { static std::atomic<std::uint64_t> v{0}; return v; }
inline VerifySummary &summary() { static VerifySummary v{"UI script startup clear profile emblem state"}; return v; }

inline constexpr std::uint32_t sites[]{0x192a14u, 0x192a19u, 0x192a32u, 0x192a34u, 0x192a34u, 0x192a37u, 0x192a37u};
static_assert(sizeof(sites) / sizeof(sites[0]) == unsigned(Access::emblem_handle_rmw_w) + 1u);

template<class State, class Route>
struct Adapter : Port<State> {
    Route &route;
    Adapter(State &s, std::uint32_t *c, Trace<State> *t, Route &rt)
        : Port<State>(s, c, t, {}), route(rt) {}

    std::uint32_t instruction(Access a, std::uint32_t) const { return sites[unsigned(a)]; }
    void loaded(Access a, std::uint32_t, std::uint32_t v) {
        if (a == Access::emblem_handle_r) this->gp[eax] = v;
    }
    void stored(Access, std::uint32_t, std::uint32_t) {}

    std::uint32_t enter_and_compute_slot() {
        this->push(0x192a05u, this->gp[esi]);
        this->at(0x192a06u);
        this->gp[esi] = this->gp[eax];
        this->at(0x192a08u);
        this->gp[esi] = this->flags.product(this->gp[esi], logic::kProfileStrideBytes);
        this->at(0x192a0eu);
        this->gp[esi] = this->flags.plus(this->gp[esi], logic::kProfileTableBaseAddr, 4);
        return this->gp[esi];
    }

    bool is_emblem_active(std::uint32_t flags_byte) {
        this->flags.logic((flags_byte & 0xffu) & logic::kEmblemActiveMask, 1);
        this->at(0x192a17u);
        return !this->flags.zf;
    }

    bool compare_handle_valid(std::uint32_t handle) {
        this->at(0x192a1fu);
        this->flags.minus(handle, logic::kInvalidHandle, 4);
        this->at(0x192a22u);
        return !this->flags.zf;
    }

    void call_release_handle() {
        this->call(0x192a24u, 0x192a29u, logic::kReleaseEmblemHandleTarget,
                   [&](State &v) { route(v, logic::kReleaseEmblemHandleTarget, 0x192a24u, false); });
    }

    bool direction_backward() const { return (this->s.other_flags & 1024u) != 0u; }

    std::uint32_t begin_emblem_clear(std::uint32_t dst) {
        this->push(0x192a29u, this->gp[edi]);
        this->push(0x192a2au, logic::kEmblemClearDwords);
        this->gp[ecx] = this->pop(0x192a2cu);
        this->at(0x192a2du);
        this->gp[eax] = this->flags.logic(this->gp[eax] ^ this->gp[eax], 4);
        this->at(0x192a2fu);
        this->gp[edi] = dst;
        return dst;
    }

    void step_clear(std::uint32_t next_edi, std::uint32_t next_ecx) {
        this->gp[edi] = next_edi;
        this->gp[ecx] = next_ecx;
    }

    std::uint32_t clear_active_flag(std::uint32_t old_flags) {
        return this->flags.logic(old_flags & logic::kClearEmblemMask, 4);
    }

    std::uint32_t or_invalid_handle(std::uint32_t old_handle) {
        return this->flags.logic(old_handle | logic::kInvalidHandle, 4);
    }

    void finish_cleared() {
        this->gp[edi] = this->pop(0x192a3eu);
        this->gp[esi] = this->pop(0x192a3fu);
        this->ret(0x192a40u, 0u);
        this->publish(0x192a40u);
    }

    void finish_inactive() {
        this->gp[esi] = this->pop(0x192a3fu);
        this->ret(0x192a40u, 0u);
        this->publish(0x192a40u);
    }

    void run() {
        Memory<Adapter> memory{*this};
        const auto outcome = logic::ui_script_startup_clear_profile_emblem_state::run(memory, *this);
        this->reached(unsigned(outcome));
    }
};

template<class State, class Reference, class Route>
bool bridge(State &s, Reference reference, Route route) {
    return run_owner(s, 0x192a05u, 0x192a40u, reference_mode(), verify_mode(), coverage(), summary(), reference,
        [&](State &v, std::uint32_t *c, Trace<State> *t) { return Adapter<State, Route>(v, c, t, route); });
}
} // namespace halo2::native_ui_script_startup_clear_profile_emblem_state_detail
