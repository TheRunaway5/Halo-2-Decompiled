#pragma once
// Boundary adapter for saved-game stream slot initialization, 25D886
// (native_tu15_ui_script_startup_init_saved_game_stream_slot_systems.hpp).
// ABI: eax = slot -> initializes slot fields, calls 84890, RET 0.
#include "ui/native_tu15_ui_script_startup_init_saved_game_stream_slot_systems.hpp"
#include "gameplay/native_tu15_small_queries_common.hpp"

namespace halo2::native_ui_script_startup_init_saved_game_stream_slot_detail {
using native_object_tick_detail::Trace;
using namespace native_object_tick_detail::boundary;
using native_small_queries_detail::flag;
using native_small_queries_detail::VerifySummary;
using native_small_queries_detail::run_owner;
namespace logic = halo2::native_ui_script_startup_init_saved_game_stream_slot;
using Access = logic::ui_script_startup_init_saved_game_stream_slot::Access;
using Outcome = logic::ui_script_startup_init_saved_game_stream_slot::Outcome;

inline bool reference_mode() { static const bool v = flag("HALO2_REFERENCE_UI_SCRIPT_STARTUP_INIT_SAVED_GAME_STREAM_SLOT"); return v; }
inline bool verify_mode() { static const bool v = flag("HALO2_VERIFY_UI_SCRIPT_STARTUP_INIT_SAVED_GAME_STREAM_SLOT"); return v; }
enum Branch : unsigned { initialized, branch_count };
static_assert(unsigned(Outcome::initialized) + 1u == Branch::branch_count);
inline std::atomic<std::uint64_t> &coverage() { static std::atomic<std::uint64_t> v{0}; return v; }
inline VerifySummary &summary() { static VerifySummary v{"UI script startup init saved game stream slot"}; return v; }

inline constexpr std::uint32_t sites[]{
    0x25d89bu, 0x25d89eu, 0x25d8a5u, 0x25d8a8u, 0x25d8abu,
    0x25d8adu, 0x25d8b0u, 0x25d8b7u, 0x25d8bau, 0x25d8bdu,
};
static_assert(sizeof(sites) / sizeof(sites[0]) == unsigned(Access::field_50_w) + 1u);

template<class State, class Route>
struct Adapter : Port<State> {
    Route &route;
    Adapter(State &s, std::uint32_t *c, Trace<State> *t, Route &rt)
        : Port<State>(s, c, t, {}), route(rt) {}

    std::uint32_t instruction(Access a, std::uint32_t) const { return sites[unsigned(a)]; }
    void loaded(Access, std::uint32_t, std::uint32_t) {}
    void stored(Access, std::uint32_t, std::uint32_t) {}

    std::uint32_t enter_and_prepare() {
        const std::uint32_t slot = this->gp[eax];
        this->push(0x25d886u, this->gp[ebx]);
        this->at(0x25d887u);
        this->gp[ebx] = this->flags.logic(this->gp[ebx] ^ this->gp[ebx], 4);
        this->push(0x25d889u, this->gp[esi]);
        this->at(0x25d88au);
        this->gp[edx] = slot + std::uint32_t(offsetof(logic::SavedGameStreamSlot, path_head));
        this->push(0x25d88du, this->gp[edi]);
        this->at(0x25d88eu);
        this->gp[ecx] = slot + std::uint32_t(offsetof(logic::SavedGameStreamSlot, backing_field_3c));
        this->at(0x25d891u);
        this->gp[esi] = logic::kDefaultSecondarySize;
        this->at(0x25d896u);
        this->gp[edi] = logic::kDefaultPrimarySize;
        return slot;
    }

    void call_init_dynamic_stream_and_finish() {
        this->call(0x25d8c0u, 0x25d8c5u, logic::kInitDynamicStreamTarget,
                   [&](State &v) { route(v, logic::kInitDynamicStreamTarget, 0x25d8c0u, false); });
        this->gp[edi] = this->pop(0x25d8c5u);
        this->gp[esi] = this->pop(0x25d8c6u);
        this->gp[ebx] = this->pop(0x25d8c7u);
        this->ret(0x25d8c8u, 0u);
        this->publish(0x25d8c8u);
    }

    void run() {
        Memory<Adapter> memory{*this};
        const auto outcome = logic::ui_script_startup_init_saved_game_stream_slot::run(memory, *this);
        this->reached(unsigned(outcome));
    }
};

template<class State, class Reference, class Route>
bool bridge(State &s, Reference reference, Route route) {
    return run_owner(s, 0x25d886u, 0x25d8c8u, reference_mode(), verify_mode(), coverage(), summary(), reference,
        [&](State &v, std::uint32_t *c, Trace<State> *t) { return Adapter<State, Route>(v, c, t, route); });
}
} // namespace halo2::native_ui_script_startup_init_saved_game_stream_slot_detail
