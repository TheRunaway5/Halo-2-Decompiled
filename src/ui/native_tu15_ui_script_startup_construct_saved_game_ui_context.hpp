#pragma once
// Boundary adapter for saved-game UI context constructor, 14A17D
// (native_tu15_ui_script_startup_construct_saved_game_ui_context_systems.hpp).
// ABI: esi = context_ptr -> returns context_ptr in eax, RET 0.
#include "ui/native_tu15_ui_script_startup_construct_saved_game_ui_context_systems.hpp"
#include "gameplay/native_tu15_small_queries_common.hpp"

namespace halo2::native_ui_script_startup_construct_saved_game_ui_context_detail {
using native_object_tick_detail::Trace;
using namespace native_object_tick_detail::boundary;
using native_small_queries_detail::flag;
using native_small_queries_detail::VerifySummary;
using native_small_queries_detail::run_owner;
namespace logic = halo2::native_ui_script_startup_construct_saved_game_ui_context;
using Access = logic::ui_script_startup_construct_saved_game_ui_context::Access;
using Outcome = logic::ui_script_startup_construct_saved_game_ui_context::Outcome;

inline bool reference_mode() { static const bool v = flag("HALO2_REFERENCE_UI_SCRIPT_STARTUP_CONSTRUCT_SAVED_GAME_UI_CONTEXT"); return v; }
inline bool verify_mode() { static const bool v = flag("HALO2_VERIFY_UI_SCRIPT_STARTUP_CONSTRUCT_SAVED_GAME_UI_CONTEXT"); return v; }
enum Branch : unsigned { constructed, branch_count };
static_assert(unsigned(Outcome::constructed) + 1u == Branch::branch_count);
inline std::atomic<std::uint64_t> &coverage() { static std::atomic<std::uint64_t> v{0}; return v; }
inline VerifySummary &summary() { static VerifySummary v{"UI script startup construct saved game UI context"}; return v; }

inline constexpr std::uint32_t sites[]{0x14a1ebu, 0x14a1ebu, 0x14a1f1u, 0x14a1f3u, 0x14a1f6u, 0x14a1f9u};
static_assert(sizeof(sites) / sizeof(sites[0]) == unsigned(Access::footer_08_w) + 1u);

template<class State, class Route>
struct Adapter : Port<State> {
    Route &route;
    Adapter(State &s, std::uint32_t *c, Trace<State> *t, Route &rt)
        : Port<State>(s, c, t, {}), route(rt) {}

    std::uint32_t instruction(Access a, std::uint32_t) const { return sites[unsigned(a)]; }
    void loaded(Access, std::uint32_t, std::uint32_t) {}
    void stored(Access, std::uint32_t, std::uint32_t) {}

    std::uint32_t context_ptr() const { return this->gp[esi]; }

    void construct_members(std::uint32_t ctx) {
        this->at(0x14a17du);
        this->gp[edx] = ctx + std::uint32_t(offsetof(logic::SavedGameUiContext, header_widget));
        this->call(0x14a180u, 0x14a185u, logic::kCtorHeaderWidgetTarget,
                   [&](State &v) { route(v, logic::kCtorHeaderWidgetTarget, 0x14a180u, false); });

        this->push(0x14a185u, logic::kSlotWidgetCtorAddr);
        this->push(0x14a18au, logic::kArraySlotCount);
        this->push(0x14a18cu, 0x40u);
        this->at(0x14a18eu);
        this->gp[eax] = this->gp[esi] + std::uint32_t(offsetof(logic::SavedGameUiContext, slot_widgets));
        this->push(0x14a194u, this->gp[eax]);
        this->call(0x14a195u, 0x14a19au, logic::kVectorCtorTarget,
                   [&](State &v) { route(v, logic::kVectorCtorTarget, 0x14a195u, false); });

        this->push(0x14a19au, logic::kBaseWidgetCtorAddr);
        this->push(0x14a19fu, logic::kArraySlotCount);
        this->push(0x14a1a1u, 0x38u);
        this->at(0x14a1a3u);
        this->gp[eax] = this->gp[esi] + std::uint32_t(offsetof(logic::SavedGameUiContext, base_widgets));
        this->push(0x14a1a9u, this->gp[eax]);
        this->call(0x14a1aau, 0x14a1afu, logic::kVectorCtorTarget,
                   [&](State &v) { route(v, logic::kVectorCtorTarget, 0x14a1aau, false); });

        this->push(0x14a1afu, logic::kItemWidgetCtorAddr);
        this->push(0x14a1b4u, logic::kArraySlotCount);
        this->push(0x14a1b6u, 0x38u);
        this->at(0x14a1b8u);
        this->gp[eax] = this->gp[esi] + std::uint32_t(offsetof(logic::SavedGameUiContext, item_widgets));
        this->push(0x14a1beu, this->gp[eax]);
        this->call(0x14a1bfu, 0x14a1c4u, logic::kVectorCtorTarget,
                   [&](State &v) { route(v, logic::kVectorCtorTarget, 0x14a1bfu, false); });

        this->at(0x14a1c4u);
        this->gp[edx] = this->gp[esi] + std::uint32_t(offsetof(logic::SavedGameUiContext, metadata_widget));
        this->call(0x14a1cau, 0x14a1cfu, logic::kCtorMetadataWidgetTarget,
                   [&](State &v) { route(v, logic::kCtorMetadataWidgetTarget, 0x14a1cau, false); });

        this->at(0x14a1cfu);
        this->gp[edx] = this->gp[esi] + std::uint32_t(offsetof(logic::SavedGameUiContext, list_widget));
        this->call(0x14a1d5u, 0x14a1dau, logic::kCtorListWidgetTarget,
                   [&](State &v) { route(v, logic::kCtorListWidgetTarget, 0x14a1d5u, false); });

        this->at(0x14a1dau);
        this->gp[ecx] = this->gp[esi] + std::uint32_t(offsetof(logic::SavedGameUiContext, primary_widget));
        this->call(0x14a1e0u, 0x14a1e5u, logic::kBaseWidgetCtorAddr,
                   [&](State &v) { route(v, logic::kBaseWidgetCtorAddr, 0x14a1e0u, false); });
    }

    std::uint32_t select_footer(std::uint32_t addr) {
        this->at(0x14a1e5u);
        this->gp[eax] = addr;
        return addr;
    }

    std::uint32_t or_invalid_flags(std::uint32_t prev) {
        return this->flags.logic(prev | 0xffffffffu, 4);
    }

    void clear_zero_reg() {
        this->at(0x14a1efu);
        this->gp[ecx] = this->flags.logic(this->gp[ecx] ^ this->gp[ecx], 4);
    }

    void finish(std::uint32_t) {
        this->at(0x14a1fcu);
        this->gp[eax] = this->gp[esi];
        this->ret(0x14a1feu, 0u);
        this->publish(0x14a1feu);
    }

    void run() {
        Memory<Adapter> memory{*this};
        const auto outcome = logic::ui_script_startup_construct_saved_game_ui_context::run(memory, *this);
        this->reached(unsigned(outcome));
    }
};

template<class State, class Reference, class Route>
bool bridge(State &s, Reference reference, Route route) {
    return run_owner(s, 0x14a17du, 0x14a1feu, reference_mode(), verify_mode(), coverage(), summary(), reference,
        [&](State &v, std::uint32_t *c, Trace<State> *t) { return Adapter<State, Route>(v, c, t, route); });
}
} // namespace halo2::native_ui_script_startup_construct_saved_game_ui_context_detail
