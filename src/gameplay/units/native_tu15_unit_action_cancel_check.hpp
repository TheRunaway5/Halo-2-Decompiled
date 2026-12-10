#pragma once
// Boundary adapter for unit action type-10 cancel helper, 105420
// (native_tu15_unit_action_cancel_check_systems.hpp).
// ABI: EDX = unit_datum (RET 0); returns bool in AL.
// HALO2_REFERENCE_UNIT_ACTION_CANCEL_CHECK=1 restores the translated body.
// HALO2_VERIFY_UNIT_ACTION_CANCEL_CHECK=1 records the native run and replays
// the unmodified translated body against it.
#include "gameplay/units/native_tu15_unit_action_cancel_check_systems.hpp"
#include "gameplay/native_tu15_small_queries_common.hpp"

namespace halo2::native_unit_action_cancel_check_detail {
using native_object_tick_detail::Trace;
using namespace native_object_tick_detail::boundary;
using native_small_queries_detail::flag;
using native_small_queries_detail::VerifySummary;
using native_small_queries_detail::run_owner;
namespace logic = halo2::native_unit_action_cancel_check;
using Access = logic::unit_action_cancel_check::Access;
using Outcome = logic::unit_action_cancel_check::Outcome;

inline bool reference_mode() { static const bool v = flag("HALO2_REFERENCE_UNIT_ACTION_CANCEL_CHECK"); return v; }
inline bool verify_mode() { static const bool v = flag("HALO2_VERIFY_UNIT_ACTION_CANCEL_CHECK"); return v; }
enum Branch : unsigned { action_not_matching, canceled_action, branch_count };
static_assert(unsigned(Outcome::canceled_action) == Branch::canceled_action);
inline std::atomic<std::uint64_t> &coverage() { static std::atomic<std::uint64_t> v{0}; return v; }
inline VerifySummary &summary() { static VerifySummary v{"Unit action cancel check"}; return v; }

inline constexpr std::uint32_t sites[]{
    0x105421u, 0x105427u, 0x105435u, 0x105439u,
};
static_assert(sizeof(sites) / sizeof(sites[0]) == unsigned(Access::unit_action_type) + 1u);

template<class State, class Dispatch> struct Adapter : Port<State> {
    Dispatch &dispatch;
    Adapter(State &s, std::uint32_t *c, Trace<State> *t, Dispatch &d)
        : Port<State>(s, c, t, {}), dispatch(d) {}

    std::uint32_t instruction(Access a, std::uint32_t) { return sites[unsigned(a)]; }

    void push_esi() { this->push(0x105420u, this->gp[esi]); }

    std::uint32_t slot_triple_index(std::uint32_t datum) {
        auto &gp = this->gp;
        gp[ecx] = this->flags.logic(datum & 0xffffu, 4);
        gp[ecx] = gp[ecx] + gp[ecx] * 2u;
        return gp[ecx];
    }

    bool clear_al_cmp_action_and_pop_esi(std::uint32_t action_type) {
        set_low_byte(this->gp[eax], this->flags.logic(0u, 1));
        this->flags.minus(action_type, logic::cancelable_action_type, 4);
        this->gp[esi] = this->pop(0x105444u);
        return this->flags.zf != 0;
    }

    void call_cancel_and_set_al_one(std::uint32_t unit_datum) {
        this->push(0x105447u, 1u);
        this->push(0x105449u, 0u);
        this->push(0x10544bu, unit_datum);
        auto child = [&](State &v) { dispatch(v, logic::cancel_action_target, 0x10544cu, false); };
        this->call(0x10544cu, 0x105451u, logic::cancel_action_target, child);
        set_low_byte(this->gp[eax], 1u);
    }

    void return_result() {
        this->ret(0x105453u, 0u);
        this->publish(0x105453u);
    }

    void loaded(Access a, std::uint32_t, std::uint32_t v) {
        auto &gp = this->gp;
        using enum Access;
        switch (a) {
        case object_array_ptr:
        case object_headers_ptr:
        case unit_action_type:
            gp[esi] = v;
            break;
        case unit_object_ptr:
            gp[ecx] = v;
            break;
        }
    }

    void stored(Access, std::uint32_t, std::uint32_t) {}

    void run() {
        Memory<Adapter> memory{*this};
        const auto outcome = logic::unit_action_cancel_check::try_cancel(memory, *this, this->gp[edx]);
        this->reached(unsigned(outcome));
    }
};

template<class State, class Reference, class Dispatch>
bool bridge(State &s, Reference reference, Dispatch dispatch) {
    return run_owner(s, 0x105420u, 0x105453u, reference_mode(), verify_mode(), coverage(), summary(), reference,
        [&](State &v, std::uint32_t *c, Trace<State> *t) { return Adapter<State, Dispatch>(v, c, t, dispatch); });
}
} // namespace halo2::native_unit_action_cancel_check_detail
