#pragma once
// Boundary adapter for saved-game file streams table initialization, 25D841
// (native_tu15_ui_script_startup_init_saved_game_file_streams_systems.hpp).
// ABI: edi = table -> initializes 4 player streams + global stream, sets [edi+0xC28]=1, RET 0.
#include "ui/native_tu15_ui_script_startup_init_saved_game_file_streams_systems.hpp"
#include "gameplay/native_tu15_small_queries_common.hpp"

namespace halo2::native_ui_script_startup_init_saved_game_file_streams_detail {
using native_object_tick_detail::Trace;
using namespace native_object_tick_detail::boundary;
using native_small_queries_detail::flag;
using native_small_queries_detail::VerifySummary;
using native_small_queries_detail::run_owner;
namespace logic = halo2::native_ui_script_startup_init_saved_game_file_streams;
using Access = logic::ui_script_startup_init_saved_game_file_streams::Access;
using Outcome = logic::ui_script_startup_init_saved_game_file_streams::Outcome;

inline bool reference_mode() { static const bool v = flag("HALO2_REFERENCE_UI_SCRIPT_STARTUP_INIT_SAVED_GAME_FILE_STREAMS"); return v; }
inline bool verify_mode() { static const bool v = flag("HALO2_VERIFY_UI_SCRIPT_STARTUP_INIT_SAVED_GAME_FILE_STREAMS"); return v; }
enum Branch : unsigned { initialized, branch_count };
static_assert(unsigned(Outcome::initialized) + 1u == Branch::branch_count);
inline std::atomic<std::uint64_t> &coverage() { static std::atomic<std::uint64_t> v{0}; return v; }
inline VerifySummary &summary() { static VerifySummary v{"UI script startup init saved game file streams"}; return v; }

inline constexpr std::uint32_t sites[]{0x25d853u, 0x25d873u, 0x25d87du};
static_assert(sizeof(sites) / sizeof(sites[0]) == unsigned(Access::initialized_flag_w) + 1u);

template<class State, class Route>
struct Adapter : Port<State> {
    Route &route;
    Adapter(State &s, std::uint32_t *c, Trace<State> *t, Route &rt)
        : Port<State>(s, c, t, {}), route(rt) {}

    std::uint32_t instruction(Access a, std::uint32_t) const { return sites[unsigned(a)]; }
    void loaded(Access, std::uint32_t, std::uint32_t) {}
    void stored(Access, std::uint32_t, std::uint32_t) {}

    std::uint32_t enter() {
        this->push(0x25d841u, this->gp[esi]);
        this->at(0x25d842u);
        this->gp[esi] = this->flags.logic(this->gp[esi] ^ this->gp[esi], 4);
        return this->gp[edi];
    }

    std::uint32_t call_init_player_stream(std::uint32_t table, std::uint32_t slot) {
        this->at(0x25d844u);
        this->gp[eax] = slot;
        this->at(0x25d846u);
        this->gp[eax] = this->flags.product(this->gp[eax], logic::kStreamSlotStrideBytes);
        this->at(0x25d84cu);
        this->gp[eax] = this->flags.plus(this->gp[eax], table, 4);
        this->call(0x25d84eu, 0x25d853u, logic::kInitStreamSlotTarget,
                   [&](State &v) { route(v, logic::kInitStreamSlotTarget, 0x25d84eu, false); });
        return this->gp[eax];
    }

    bool next_slot_and_continue(std::uint32_t &slot) {
        this->at(0x25d85au);
        this->gp[eax] = this->gp[esi];
        this->call(0x25d85cu, 0x25d861u, logic::kNextControllerSlotTarget,
                   [&](State &v) { route(v, logic::kNextControllerSlotTarget, 0x25d85cu, false); });
        this->at(0x25d861u);
        this->gp[esi] = this->gp[eax];
        slot = this->gp[esi];
        this->at(0x25d863u);
        this->flags.minus(slot, logic::kNoSlot, 4);
        this->at(0x25d866u);
        return !this->flags.zf;
    }

    void call_init_global_stream(std::uint32_t global_addr) {
        this->at(0x25d868u);
        this->gp[eax] = global_addr;
        this->call(0x25d86eu, 0x25d873u, logic::kInitStreamSlotTarget,
                   [&](State &v) { route(v, logic::kInitStreamSlotTarget, 0x25d86eu, false); });
    }

    void finish() {
        this->gp[esi] = this->pop(0x25d884u);
        this->ret(0x25d885u, 0u);
        this->publish(0x25d885u);
    }

    void run() {
        Memory<Adapter> memory{*this};
        const auto outcome = logic::ui_script_startup_init_saved_game_file_streams::run(memory, *this);
        this->reached(unsigned(outcome));
    }
};

template<class State, class Reference, class Route>
bool bridge(State &s, Reference reference, Route route) {
    return run_owner(s, 0x25d841u, 0x25d885u, reference_mode(), verify_mode(), coverage(), summary(), reference,
        [&](State &v, std::uint32_t *c, Trace<State> *t) { return Adapter<State, Route>(v, c, t, route); });
}
} // namespace halo2::native_ui_script_startup_init_saved_game_file_streams_detail
