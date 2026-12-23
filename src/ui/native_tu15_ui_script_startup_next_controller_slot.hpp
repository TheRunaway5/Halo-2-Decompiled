#pragma once
// Boundary adapter for controller slot enumeration sequence, 19307A
// (native_tu15_ui_script_startup_next_controller_slot_systems.hpp).
// ABI: eax = current slot (-1->0, 0->1, 1->2, 2->3, else->-1), RET 0.
#include "ui/native_tu15_ui_script_startup_next_controller_slot_systems.hpp"
#include "gameplay/native_tu15_small_queries_common.hpp"

namespace halo2::native_ui_script_startup_next_controller_slot_detail {
using native_object_tick_detail::Trace;
using namespace native_object_tick_detail::boundary;
using native_small_queries_detail::flag;
using native_small_queries_detail::VerifySummary;
using native_small_queries_detail::run_owner;
namespace logic = halo2::native_ui_script_startup_next_controller_slot;
using Access = logic::ui_script_startup_next_controller_slot::Access;
using Outcome = logic::ui_script_startup_next_controller_slot::Outcome;

inline bool reference_mode() { static const bool v = flag("HALO2_REFERENCE_UI_SCRIPT_STARTUP_NEXT_CONTROLLER_SLOT"); return v; }
inline bool verify_mode() { static const bool v = flag("HALO2_VERIFY_UI_SCRIPT_STARTUP_NEXT_CONTROLLER_SLOT"); return v; }
enum Branch : unsigned { from_none_to_zero, from_zero_to_one, from_one_to_two, from_two_to_three, from_other_to_none, branch_count };
static_assert(unsigned(Outcome::from_other_to_none) + 1u == Branch::branch_count);
inline std::atomic<std::uint64_t> &coverage() { static std::atomic<std::uint64_t> v{0}; return v; }
inline VerifySummary &summary() { static VerifySummary v{"UI script startup next controller slot"}; return v; }

template<class State>
struct Adapter : Port<State> {
    Adapter(State &s, std::uint32_t *c, Trace<State> *t)
        : Port<State>(s, c, t, {}) {}

    std::uint32_t instruction(Access, std::uint32_t) const { return 0x19307au; }
    void loaded(Access, std::uint32_t, std::uint32_t) {}
    void stored(Access, std::uint32_t, std::uint32_t) {}

    std::uint32_t current_slot() const { return this->gp[eax]; }

    bool compare_is_none(std::uint32_t cur) {
        this->at(0x19307au);
        this->flags.minus(cur, logic::kNoSlot, 4);
        this->at(0x19307du);
        return this->flags.zf;
    }

    bool test_is_zero(std::uint32_t cur) {
        this->at(0x19307fu);
        this->flags.logic(cur & cur, 4);
        this->at(0x193081u);
        return this->flags.zf;
    }

    bool compare_is_one(std::uint32_t cur) {
        this->at(0x193083u);
        this->flags.minus(cur, logic::kSlot1, 4);
        this->at(0x193086u);
        return this->flags.zf;
    }

    void finish_zero() {
        this->at(0x1930a2u);
        this->gp[eax] = this->flags.logic(this->gp[eax] ^ this->gp[eax], 4);
        this->ret(0x1930a4u, 0u);
        this->publish(0x1930a4u);
    }

    void finish_one() {
        this->at(0x19309eu);
        this->gp[eax] = this->flags.logic(this->gp[eax] ^ this->gp[eax], 4);
        this->at(0x1930a0u);
        this->gp[eax] = this->flags.increment(this->gp[eax], 4, false);
        this->ret(0x1930a1u, 0u);
        this->publish(0x1930a1u);
    }

    void finish_two() {
        this->push(0x19309au, logic::kSlot2);
        this->gp[eax] = this->pop(0x19309cu);
        this->ret(0x19309du, 0u);
        this->publish(0x19309du);
    }

    bool finish_two_or_none(std::uint32_t cur) {
        this->at(0x193088u);
        this->gp[ecx] = this->flags.logic(this->gp[ecx] ^ this->gp[ecx], 4);
        this->at(0x19308au);
        this->flags.minus(cur, logic::kSlot2, 4);
        this->at(0x19308du);
        const bool is_two = this->flags.zf;
        this->gp[ecx] = (this->gp[ecx] & 0xffffff00u) | (is_two ? 1u : 0u);
        this->at(0x193090u);
        this->gp[ecx] = 0xffffffffu + this->gp[ecx] * 4u;
        this->at(0x193097u);
        this->gp[eax] = this->gp[ecx];
        this->ret(0x193099u, 0u);
        this->publish(0x193099u);
        return is_two;
    }

    void run() {
        Memory<Adapter> memory{*this};
        const auto outcome = logic::ui_script_startup_next_controller_slot::run(memory, *this);
        this->reached(unsigned(outcome));
    }
};

template<class State, class Reference>
bool bridge(State &s, Reference reference) {
    return run_owner(s, 0x19307au, 0x1930a4u, reference_mode(), verify_mode(), coverage(), summary(), reference,
        [&](State &v, std::uint32_t *c, Trace<State> *t) { return Adapter<State>(v, c, t); });
}
} // namespace halo2::native_ui_script_startup_next_controller_slot_detail
