#pragma once
// Boundary adapter for input controller slot clamp, 193ED6
// (native_tu15_input_controller_slot_clamp_systems.hpp).
// ABI: EAX = controller_slot -> EAX = 0..4, RET 0.
// HALO2_REFERENCE_INPUT_CONTROLLER_SLOT_CLAMP=1 restores the translated body.
// HALO2_VERIFY_INPUT_CONTROLLER_SLOT_CLAMP=1 records the native run and replays
// the unmodified translated body against it.
#include "input/native_tu15_input_controller_slot_clamp_systems.hpp"
#include "gameplay/native_tu15_small_queries_common.hpp"

namespace halo2::native_input_controller_slot_clamp_detail {
using native_object_tick_detail::Trace;
using namespace native_object_tick_detail::boundary;
using native_small_queries_detail::flag;
using native_small_queries_detail::VerifySummary;
using native_small_queries_detail::run_owner;
namespace logic = halo2::native_input_controller_slot_clamp;
using Outcome = logic::input_controller_slot_clamp::Outcome;

inline bool reference_mode() { static const bool v = flag("HALO2_REFERENCE_INPUT_CONTROLLER_SLOT_CLAMP"); return v; }
inline bool verify_mode() { static const bool v = flag("HALO2_VERIFY_INPUT_CONTROLLER_SLOT_CLAMP"); return v; }
enum Branch : unsigned {
    slot_0,
    slot_1,
    slot_2,
    slot_3,
    slot_fallback,
    branch_count,
};
static_assert(unsigned(Outcome::slot_fallback) + 1u == Branch::branch_count);
inline std::atomic<std::uint64_t> &coverage() { static std::atomic<std::uint64_t> v{0}; return v; }
inline VerifySummary &summary() { static VerifySummary v{"Input controller slot clamp"}; return v; }

template<class State, bool PublishInstructions = false>
struct Adapter : Port<State, PublishInstructions> {
    Adapter(State &s, std::uint32_t *c, Trace<State> *t) : Port<State, PublishInstructions>(s, c, t, {}) {}

    bool sub_zero_is_zero() {
        this->at(0x193ed6u);
        this->gp[eax] = this->flags.minus(this->gp[eax], 0u, 4);
        this->at(0x193ed9u);
        return this->flags.zf;
    }
    bool dec_is_zero(std::uint32_t site) {
        this->at(site);
        this->gp[eax] = this->flags.increment(this->gp[eax], 4, true);
        this->at(site + 1);
        return this->flags.zf;
    }
    void finish_slot_0() {
        this->at(0x193ef4u);
        this->gp[eax] = this->flags.logic(this->gp[eax] ^ this->gp[eax], 4);
        this->ret(0x193ef6u, 0u);
        this->publish(0x193ef6u);
    }
    void finish_slot_1() {
        this->at(0x193ef0u);
        this->gp[eax] = this->flags.logic(this->gp[eax] ^ this->gp[eax], 4);
        this->at(0x193ef2u);
        this->gp[eax] = this->flags.increment(this->gp[eax], 4, false);
        this->ret(0x193ef3u, 0u);
        this->publish(0x193ef3u);
    }
    void finish_slot_2(std::uint32_t val) {
        this->push(0x193eecu, val);
        this->gp[eax] = this->pop(0x193eeeu);
        this->ret(0x193eefu, 0u);
        this->publish(0x193eefu);
    }
    void finish_slot_3(std::uint32_t val) {
        this->push(0x193ee8u, val);
        this->gp[eax] = this->pop(0x193eeau);
        this->ret(0x193eebu, 0u);
        this->publish(0x193eebu);
    }
    void finish_fallback(std::uint32_t val) {
        this->push(0x193ee4u, val);
        this->gp[eax] = this->pop(0x193ee6u);
        this->ret(0x193ee7u, 0u);
        this->publish(0x193ee7u);
    }

    void run() {
        const auto outcome = logic::input_controller_slot_clamp::run(*this);
        this->reached(unsigned(outcome));
    }
};

template<class State>
void run_native(State &s) {
    Adapter<State, true> owner(s, nullptr, nullptr);
    owner.run();
}

template<class State, class Reference>
bool bridge(State &s, Reference reference) {
    return run_owner(s, 0x193ed6u, 0x193ef6u, reference_mode(), verify_mode(), coverage(), summary(), reference,
        [&](State &v, std::uint32_t *c, Trace<State> *t) { return Adapter<State>(v, c, t); });
}
} // namespace halo2::native_input_controller_slot_clamp_detail
