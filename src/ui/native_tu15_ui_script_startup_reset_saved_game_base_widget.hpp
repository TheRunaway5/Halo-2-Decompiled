#pragma once
// Boundary adapter for saved-game base widget state reset, 23B844
// (native_tu15_ui_script_startup_reset_saved_game_base_widget_systems.hpp).
// ABI: ecx = widget -> clears widget fields 0x8..0x37, RET 0.
#include "ui/native_tu15_ui_script_startup_reset_saved_game_base_widget_systems.hpp"
#include "gameplay/native_tu15_small_queries_common.hpp"

namespace halo2::native_ui_script_startup_reset_saved_game_base_widget_detail {
using native_object_tick_detail::Trace;
using namespace native_object_tick_detail::boundary;
using native_small_queries_detail::flag;
using native_small_queries_detail::VerifySummary;
using native_small_queries_detail::run_owner;
namespace logic = halo2::native_ui_script_startup_reset_saved_game_base_widget;
using Access = logic::ui_script_startup_reset_saved_game_base_widget::Access;
using Outcome = logic::ui_script_startup_reset_saved_game_base_widget::Outcome;

inline bool reference_mode() { static const bool v = flag("HALO2_REFERENCE_UI_SCRIPT_STARTUP_RESET_SAVED_GAME_BASE_WIDGET"); return v; }
inline bool verify_mode() { static const bool v = flag("HALO2_VERIFY_UI_SCRIPT_STARTUP_RESET_SAVED_GAME_BASE_WIDGET"); return v; }
enum Branch : unsigned { reset_forward, reset_backward, branch_count };
static_assert(unsigned(Outcome::reset_backward) + 1u == Branch::branch_count);
inline std::atomic<std::uint64_t> &coverage() { static std::atomic<std::uint64_t> v{0}; return v; }
inline VerifySummary &summary() { static VerifySummary v{"UI script startup reset saved game base widget"}; return v; }

inline constexpr std::uint32_t sites[]{
    0x23b847u, 0x23b847u, 0x23b84bu, 0x23b84bu, 0x23b857u, 0x23b859u, 0x23b859u, 0x23b85cu, 0x23b85cu,
};
static_assert(sizeof(sites) / sizeof(sites[0]) == unsigned(Access::flags_34_w) + 1u);

template<class State>
struct Adapter : Port<State> {
    Adapter(State &s, std::uint32_t *c, Trace<State> *t)
        : Port<State>(s, c, t, {}) {}

    std::uint32_t instruction(Access a, std::uint32_t) const { return sites[unsigned(a)]; }
    void loaded(Access, std::uint32_t, std::uint32_t) {}
    void stored(Access, std::uint32_t, std::uint32_t) {}

    std::uint32_t enter() {
        this->push(0x23b844u, this->gp[edi]);
        this->at(0x23b845u);
        this->gp[edx] = this->gp[ecx];
        return this->gp[edx];
    }

    std::uint32_t and_zero(std::uint32_t prev) {
        return this->flags.logic(prev & 0u, 4);
    }

    bool direction_backward() const { return (this->s.other_flags & 1024u) != 0u; }

    std::uint32_t prepare_buffer_clear(std::uint32_t dst) {
        this->push(0x23b84fu, logic::kClearBufferDwords);
        this->at(0x23b851u);
        this->gp[eax] = this->flags.logic(this->gp[eax] ^ this->gp[eax], 4);
        this->gp[ecx] = this->pop(0x23b853u);
        this->at(0x23b854u);
        this->gp[edi] = dst;
        return dst;
    }

    void step_clear(std::uint32_t next_edi, std::uint32_t next_ecx) {
        this->gp[edi] = next_edi;
        this->gp[ecx] = next_ecx;
    }

    void finish() {
        this->gp[edi] = this->pop(0x23b85fu);
        this->ret(0x23b860u, 0u);
        this->publish(0x23b860u);
    }

    void run() {
        Memory<Adapter> memory{*this};
        const auto outcome = logic::ui_script_startup_reset_saved_game_base_widget::run(memory, *this);
        this->reached(unsigned(outcome));
    }
};

template<class State, class Reference>
bool bridge(State &s, Reference reference) {
    return run_owner(s, 0x23b844u, 0x23b860u, reference_mode(), verify_mode(), coverage(), summary(), reference,
        [&](State &v, std::uint32_t *c, Trace<State> *t) { return Adapter<State>(v, c, t); });
}
} // namespace halo2::native_ui_script_startup_reset_saved_game_base_widget_detail
