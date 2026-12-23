#pragma once
// Boundary adapter for releasing profile custom bitmap handles, 193B22
// (native_tu15_ui_script_startup_release_profile_custom_bitmaps_systems.hpp).
// ABI: eax = slot_index, RET 0.
#include "ui/native_tu15_ui_script_startup_release_profile_custom_bitmaps_systems.hpp"
#include "gameplay/native_tu15_small_queries_common.hpp"

namespace halo2::native_ui_script_startup_release_profile_custom_bitmaps_detail {
using native_object_tick_detail::Trace;
using namespace native_object_tick_detail::boundary;
using native_small_queries_detail::flag;
using native_small_queries_detail::VerifySummary;
using native_small_queries_detail::run_owner;
namespace logic = halo2::native_ui_script_startup_release_profile_custom_bitmaps;
using Access = logic::ui_script_startup_release_profile_custom_bitmaps::Access;
using Outcome = logic::ui_script_startup_release_profile_custom_bitmaps::Outcome;

inline bool reference_mode() { static const bool v = flag("HALO2_REFERENCE_UI_SCRIPT_STARTUP_RELEASE_PROFILE_CUSTOM_BITMAPS"); return v; }
inline bool verify_mode() { static const bool v = flag("HALO2_VERIFY_UI_SCRIPT_STARTUP_RELEASE_PROFILE_CUSTOM_BITMAPS"); return v; }
enum Branch : unsigned { null_slot, neither_valid, primary_only, secondary_only, both_valid, branch_count };
static_assert(unsigned(Outcome::both_valid) + 1u == Branch::branch_count);
inline std::atomic<std::uint64_t> &coverage() { static std::atomic<std::uint64_t> v{0}; return v; }
inline VerifySummary &summary() { static VerifySummary v{"UI script startup release profile custom bitmaps"}; return v; }

inline constexpr std::uint32_t sites[]{0x193b3bu, 0x193b47u, 0x193b47u, 0x193b50u, 0x193b5cu, 0x193b5cu};
static_assert(sizeof(sites) / sizeof(sites[0]) == unsigned(Access::secondary_rmw_w) + 1u);

template<class State, class Route>
struct Adapter : Port<State> {
    Route &route;
    Adapter(State &s, std::uint32_t *c, Trace<State> *t, Route &rt)
        : Port<State>(s, c, t, {}), route(rt) {}

    std::uint32_t instruction(Access a, std::uint32_t) const { return sites[unsigned(a)]; }
    void loaded(Access a, std::uint32_t, std::uint32_t v) {
        if (a == Access::primary_handle_r || a == Access::secondary_handle_r) this->gp[edi] = v;
    }
    void stored(Access, std::uint32_t, std::uint32_t) {}

    bool enter_and_resolve_slot(std::uint32_t &slot) {
        this->push(0x193b22u, this->gp[ebx]);
        this->at(0x193b23u);
        this->gp[ebx] = this->gp[eax];
        this->at(0x193b25u);
        this->gp[ebx] = this->flags.product(this->gp[ebx], logic::kProfileStrideBytes);
        this->at(0x193b2bu);
        this->gp[ebx] = this->flags.plus(this->gp[ebx], logic::kProfileTableBaseAddr, 4);
        slot = this->gp[ebx];
        this->at(0x193b31u);
        return !this->flags.zf;
    }

    std::uint32_t select_primary_slot(std::uint32_t addr) {
        this->push(0x193b33u, this->gp[esi]);
        this->at(0x193b34u);
        this->gp[esi] = addr;
        this->push(0x193b3au, this->gp[edi]);
        return addr;
    }

    bool compare_primary_valid(std::uint32_t val) {
        this->at(0x193b3du);
        this->flags.minus(val, logic::kInvalidHandle, 4);
        this->at(0x193b40u);
        return !this->flags.zf;
    }

    void call_release_primary() {
        this->call(0x193b42u, 0x193b47u, logic::kReleaseBitmapTarget,
                   [&](State &v) { route(v, logic::kReleaseBitmapTarget, 0x193b42u, false); });
    }

    std::uint32_t select_secondary_slot(std::uint32_t addr) {
        this->at(0x193b4au);
        this->gp[esi] = addr;
        return addr;
    }

    bool compare_secondary_valid(std::uint32_t val) {
        this->at(0x193b52u);
        this->flags.minus(val, logic::kInvalidHandle, 4);
        this->at(0x193b55u);
        return !this->flags.zf;
    }

    void call_release_secondary() {
        this->call(0x193b57u, 0x193b5cu, logic::kReleaseBitmapTarget,
                   [&](State &v) { route(v, logic::kReleaseBitmapTarget, 0x193b57u, false); });
    }

    std::uint32_t or_invalid(std::uint32_t cur) {
        return this->flags.logic(cur | logic::kInvalidHandle, 4);
    }

    void finish_released() {
        this->gp[edi] = this->pop(0x193b5fu);
        this->gp[esi] = this->pop(0x193b60u);
        this->gp[ebx] = this->pop(0x193b61u);
        this->ret(0x193b62u, 0u);
        this->publish(0x193b62u);
    }

    void finish_null() {
        this->gp[ebx] = this->pop(0x193b61u);
        this->ret(0x193b62u, 0u);
        this->publish(0x193b62u);
    }

    void run() {
        Memory<Adapter> memory{*this};
        const auto outcome = logic::ui_script_startup_release_profile_custom_bitmaps::run(memory, *this);
        this->reached(unsigned(outcome));
    }
};

template<class State, class Reference, class Route>
bool bridge(State &s, Reference reference, Route route) {
    return run_owner(s, 0x193b22u, 0x193b62u, reference_mode(), verify_mode(), coverage(), summary(), reference,
        [&](State &v, std::uint32_t *c, Trace<State> *t) { return Adapter<State, Route>(v, c, t, route); });
}
} // namespace halo2::native_ui_script_startup_release_profile_custom_bitmaps_detail
