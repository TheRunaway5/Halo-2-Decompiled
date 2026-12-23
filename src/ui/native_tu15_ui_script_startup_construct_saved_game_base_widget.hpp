#pragma once
// Boundary adapter for saved-game base widget constructor, 23B823
// (native_tu15_ui_script_startup_construct_saved_game_base_widget_systems.hpp).
// ABI: ecx = widget -> returns widget in eax, RET 0.
#include "ui/native_tu15_ui_script_startup_construct_saved_game_base_widget_systems.hpp"
#include "gameplay/native_tu15_small_queries_common.hpp"

namespace halo2::native_ui_script_startup_construct_saved_game_base_widget_detail {
using native_object_tick_detail::Trace;
using namespace native_object_tick_detail::boundary;
using native_small_queries_detail::flag;
using native_small_queries_detail::VerifySummary;
using native_small_queries_detail::run_owner;
namespace logic = halo2::native_ui_script_startup_construct_saved_game_base_widget;
using Access = logic::ui_script_startup_construct_saved_game_base_widget::Access;
using Outcome = logic::ui_script_startup_construct_saved_game_base_widget::Outcome;

inline bool reference_mode() { static const bool v = flag("HALO2_REFERENCE_UI_SCRIPT_STARTUP_CONSTRUCT_SAVED_GAME_BASE_WIDGET"); return v; }
inline bool verify_mode() { static const bool v = flag("HALO2_VERIFY_UI_SCRIPT_STARTUP_CONSTRUCT_SAVED_GAME_BASE_WIDGET"); return v; }
enum Branch : unsigned { constructed, branch_count };
static_assert(unsigned(Outcome::constructed) + 1u == Branch::branch_count);
inline std::atomic<std::uint64_t> &coverage() { static std::atomic<std::uint64_t> v{0}; return v; }
inline VerifySummary &summary() { static VerifySummary v{"UI script startup construct saved game base widget"}; return v; }

inline constexpr std::uint32_t sites[]{0x23b827u, 0x23b82du, 0x23b834u, 0x23b837u, 0x23b83au, 0x23b83du, 0x23b840u};
static_assert(sizeof(sites) / sizeof(sites[0]) == unsigned(Access::field_34_w) + 1u);

template<class State>
struct Adapter : Port<State> {
    Adapter(State &s, std::uint32_t *c, Trace<State> *t)
        : Port<State>(s, c, t, {}) {}

    std::uint32_t instruction(Access a, std::uint32_t) const { return sites[unsigned(a)]; }
    void loaded(Access, std::uint32_t, std::uint32_t) {}
    void stored(Access, std::uint32_t, std::uint32_t) {}

    std::uint32_t prepare_this() {
        this->at(0x23b823u);
        this->gp[eax] = this->gp[ecx];
        this->at(0x23b825u);
        this->gp[ecx] = this->flags.logic(this->gp[ecx] ^ this->gp[ecx], 4);
        return this->gp[eax];
    }

    void finish() {
        this->ret(0x23b843u, 0u);
        this->publish(0x23b843u);
    }

    void run() {
        Memory<Adapter> memory{*this};
        const auto outcome = logic::ui_script_startup_construct_saved_game_base_widget::run(memory, *this);
        this->reached(unsigned(outcome));
    }
};

template<class State, class Reference>
bool bridge(State &s, Reference reference) {
    return run_owner(s, 0x23b823u, 0x23b843u, reference_mode(), verify_mode(), coverage(), summary(), reference,
        [&](State &v, std::uint32_t *c, Trace<State> *t) { return Adapter<State>(v, c, t); });
}
} // namespace halo2::native_ui_script_startup_construct_saved_game_base_widget_detail
