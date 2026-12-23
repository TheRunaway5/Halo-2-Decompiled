#pragma once
// Boundary adapter for saved-game metadata widget constructor, 23C17A
// (native_tu15_ui_script_startup_construct_saved_game_metadata_widget_systems.hpp).
// ABI: edx = widget -> constructs base, sets vtable 0x465C74, zeroes [edx+0x38..0x3F], returns widget, RET 0.
#include "ui/native_tu15_ui_script_startup_construct_saved_game_metadata_widget_systems.hpp"
#include "gameplay/native_tu15_small_queries_common.hpp"

namespace halo2::native_ui_script_startup_construct_saved_game_metadata_widget_detail {
using native_object_tick_detail::Trace;
using namespace native_object_tick_detail::boundary;
using native_small_queries_detail::flag;
using native_small_queries_detail::VerifySummary;
using native_small_queries_detail::run_owner;
namespace logic = halo2::native_ui_script_startup_construct_saved_game_metadata_widget;
using Access = logic::ui_script_startup_construct_saved_game_metadata_widget::Access;
using Outcome = logic::ui_script_startup_construct_saved_game_metadata_widget::Outcome;

inline bool reference_mode() { static const bool v = flag("HALO2_REFERENCE_UI_SCRIPT_STARTUP_CONSTRUCT_SAVED_GAME_METADATA_WIDGET"); return v; }
inline bool verify_mode() { static const bool v = flag("HALO2_VERIFY_UI_SCRIPT_STARTUP_CONSTRUCT_SAVED_GAME_METADATA_WIDGET"); return v; }
enum Branch : unsigned { constructed_forward, constructed_backward, branch_count };
static_assert(unsigned(Outcome::constructed_backward) + 1u == Branch::branch_count);
inline std::atomic<std::uint64_t> &coverage() { static std::atomic<std::uint64_t> v{0}; return v; }
inline VerifySummary &summary() { static VerifySummary v{"UI script startup construct saved game metadata widget"}; return v; }

inline constexpr std::uint32_t sites[]{0x23c187u, 0x23c18fu, 0x23c190u, 0x23c195u, 0x23c196u};
static_assert(sizeof(sites) / sizeof(sites[0]) == unsigned(Access::pass2_hi_w) + 1u);

template<class State, class Route>
struct Adapter : Port<State> {
    Route &route;
    Adapter(State &s, std::uint32_t *c, Trace<State> *t, Route &rt)
        : Port<State>(s, c, t, {}), route(rt) {}

    std::uint32_t instruction(Access a, std::uint32_t) const { return sites[unsigned(a)]; }
    void loaded(Access, std::uint32_t, std::uint32_t) {}
    void stored(Access, std::uint32_t, std::uint32_t) {}

    std::uint32_t enter_and_construct_base() {
        this->push(0x23c17au, this->gp[edi]);
        this->at(0x23c17bu);
        this->gp[ecx] = this->gp[edx];
        this->call(0x23c17du, 0x23c182u, logic::kBaseWidgetCtorTarget,
                   [&](State &v) { route(v, logic::kBaseWidgetCtorTarget, 0x23c17du, false); });
        return this->gp[edx];
    }

    std::uint32_t prepare_meta_clear(std::uint32_t addr) {
        this->at(0x23c182u);
        this->gp[ecx] = addr;
        this->at(0x23c185u);
        this->gp[eax] = this->flags.logic(this->gp[eax] ^ this->gp[eax], 4);
        return addr;
    }

    bool direction_backward() const { return (this->s.other_flags & 1024u) != 0u; }

    std::uint32_t set_edi_return(std::uint32_t addr) {
        this->at(0x23c18du);
        this->gp[edi] = addr;
        return addr;
    }

    std::uint32_t reset_pass2(std::uint32_t addr) {
        this->at(0x23c191u);
        this->gp[eax] = this->flags.logic(this->gp[eax] ^ this->gp[eax], 4);
        this->at(0x23c193u);
        this->gp[edi] = addr;
        return addr;
    }

    void set_edi(std::uint32_t addr) { this->gp[edi] = addr; }

    void finish(std::uint32_t widget) {
        this->at(0x23c197u);
        this->gp[eax] = widget;
        this->gp[edi] = this->pop(0x23c199u);
        this->ret(0x23c19au, 0u);
        this->publish(0x23c19au);
    }

    void run() {
        Memory<Adapter> memory{*this};
        const auto outcome = logic::ui_script_startup_construct_saved_game_metadata_widget::run(memory, *this);
        this->reached(unsigned(outcome));
    }
};

template<class State, class Reference, class Route>
bool bridge(State &s, Reference reference, Route route) {
    return run_owner(s, 0x23c17au, 0x23c19au, reference_mode(), verify_mode(), coverage(), summary(), reference,
        [&](State &v, std::uint32_t *c, Trace<State> *t) { return Adapter<State, Route>(v, c, t, route); });
}
} // namespace halo2::native_ui_script_startup_construct_saved_game_metadata_widget_detail
