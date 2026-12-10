#pragma once
// Boundary adapter for AI actor contact selector, 272200
// (native_tu15_ai_actor_contact_selector_systems.hpp).
// ABI: EAX = actor_ptr; dispatches 267410; returns uint16 selector in AX.
// HALO2_REFERENCE_AI_ACTOR_CONTACT_SELECTOR=1 restores the translated body.
// HALO2_VERIFY_AI_ACTOR_CONTACT_SELECTOR=1 records the native run and replays
// the unmodified translated body against it.
#include "campaign/ai/native_tu15_ai_actor_contact_selector_systems.hpp"
#include "gameplay/native_tu15_small_queries_common.hpp"

namespace halo2::native_ai_actor_contact_selector_detail {
using native_object_tick_detail::Trace;
using namespace native_object_tick_detail::boundary;
using native_small_queries_detail::flag;
using native_small_queries_detail::VerifySummary;
using native_small_queries_detail::run_owner;
namespace logic = halo2::native_ai_actor_contact_selector;
using Access = logic::ai_actor_contact_selector::Access;
using Outcome = logic::ai_actor_contact_selector::Outcome;

inline bool reference_mode() { static const bool v = flag("HALO2_REFERENCE_AI_ACTOR_CONTACT_SELECTOR"); return v; }
inline bool verify_mode() { static const bool v = flag("HALO2_VERIFY_AI_ACTOR_CONTACT_SELECTOR"); return v; }
enum Branch : unsigned { no_contact, null_record, selected, branch_count };
static_assert(unsigned(Outcome::selected) == Branch::selected);
inline std::atomic<std::uint64_t> &coverage() { static std::atomic<std::uint64_t> v{0}; return v; }
inline VerifySummary &summary() { static VerifySummary v{"AI actor contact selector"}; return v; }

inline void set_low_word(std::uint32_t &reg, std::uint32_t v) {
    reg = (reg & 0xffff0000u) | (v & 0xffffu);
}

template<class State, class Dispatch> struct Adapter : Port<State> {
    Dispatch &dispatch;
    Adapter(State &s, std::uint32_t *c, Trace<State> *t, Dispatch &d)
        : Port<State>(s, c, t, {}), dispatch(d) {}

    std::uint32_t instruction(Access a, std::uint32_t) {
        return a == Access::contact_handle ? 0x272200u : 0x272214u;
    }

    std::uint32_t lookup_contact() {
        auto child = [&](State &v) { dispatch(v, logic::lookup_contact_target, 0x27220bu, false); };
        this->call(0x27220bu, 0x272210u, logic::lookup_contact_target, child);
        this->flags.logic(this->gp[eax] & this->gp[eax], 4);
        return this->gp[eax];
    }

    void clear_ax() { set_low_word(this->gp[eax], this->flags.logic(0u, 2)); }

    void loaded(Access a, std::uint32_t, std::uint32_t v) {
        if (a == Access::contact_handle) {
            this->gp[ecx] = v;
            this->flags.minus(v, logic::invalid_handle, 4);
        } else {
            set_low_word(this->gp[eax], v);
        }
    }

    void stored(Access, std::uint32_t, std::uint32_t) {}

    void run() {
        Memory<Adapter> memory{*this};
        const auto outcome = logic::ai_actor_contact_selector::select(memory, *this, this->gp[eax]);
        this->reached(unsigned(outcome));
        const std::uint32_t exit = (outcome == Outcome::selected) ? 0x272217u : 0x27221bu;
        this->ret(exit, 0u);
        this->publish(exit);
    }
};

template<class State, class Reference, class Dispatch>
bool bridge(State &s, Reference reference, Dispatch dispatch) {
    return run_owner(s, 0x272200u, 0x27221bu, reference_mode(), verify_mode(), coverage(), summary(), reference,
        [&](State &v, std::uint32_t *c, Trace<State> *t) { return Adapter<State, Dispatch>(v, c, t, dispatch); });
}
} // namespace halo2::native_ai_actor_contact_selector_detail
