#pragma once
// Boundary adapter for sound APU hardware register initialization, 38E8C9
// (native_tu15_sound_apu_hw_init_systems.hpp).
// ABI: ECX = this (RET 0, returns 0 in EAX); calls direct run_38e75b and dispatches 38E574/38E5AB/38E606.
// HALO2_REFERENCE_SOUND_APU_HW_INIT=1 restores the translated body.
// HALO2_VERIFY_SOUND_APU_HW_INIT=1 records the native run and replays
// the unmodified translated body against it.
#include "audio/native_tu15_sound_apu_hw_init_systems.hpp"
#include "gameplay/native_tu15_small_queries_common.hpp"

namespace halo2::native_sound_apu_hw_init_detail {
using native_object_tick_detail::Trace;
using namespace native_object_tick_detail::boundary;
using native_small_queries_detail::flag;
using native_small_queries_detail::VerifySummary;
using native_small_queries_detail::run_owner;
namespace logic = halo2::native_sound_apu_hw_init;
using Access = logic::sound_apu_hw_init::Access;
using Outcome = logic::sound_apu_hw_init::Outcome;

inline bool reference_mode() { static const bool v = flag("HALO2_REFERENCE_SOUND_APU_HW_INIT"); return v; }
inline bool verify_mode() { static const bool v = flag("HALO2_VERIFY_SOUND_APU_HW_INIT"); return v; }
enum Branch : unsigned { initialized, branch_count };
static_assert(unsigned(Outcome::initialized) == Branch::initialized);
inline std::atomic<std::uint64_t> &coverage() { static std::atomic<std::uint64_t> v{0}; return v; }
inline VerifySummary &summary() { static VerifySummary v{"Sound APU hw init"}; return v; }

inline constexpr std::uint32_t sites[]{
    0x38e8c9u, 0x38e8d3u, 0x38e8dfu, 0x38e8e5u, 0x38e8ebu, 0x38e8f6u, 0x38e900u,
    0x38e90du, 0x38e917u, 0x38e921u, 0x38e92bu, 0x38e935u, 0x38e93fu,
    0x38e949u, 0x38e954u, 0x38e959u, 0x38e95fu, 0x38e964u, 0x38e96du,
};
static_assert(sizeof(sites) / sizeof(sites[0]) == unsigned(Access::w_1154) + 1u);

template<class State, class Dispatch, class FifoChild> struct Adapter : Port<State> {
    Dispatch &dispatch_child;
    FifoChild &fifo_child;
    Adapter(State &s, std::uint32_t *c, Trace<State> *t, Dispatch &d, FifoChild &fc)
        : Port<State>(s, c, t, {}), dispatch_child(d), fifo_child(fc) {}

    std::uint32_t instruction(Access a, std::uint32_t) const { return sites[unsigned(a)]; }

    std::uint32_t zero_edx() {
        this->gp[edx] = this->flags.logic(this->gp[edx] ^ this->gp[edx], 4);
        return this->gp[edx];
    }

    void push_esi() { this->push(0x38e8f5u, this->gp[esi]); }

    std::uint32_t call_fifo_config(std::uint32_t self_in) {
        this->gp[esi] = self_in;
        this->call(0x38e908u, 0x38e90du, logic::apu_fifo_config_target, fifo_child);
        return this->gp[edx];
    }

    std::uint32_t load_eax_base() {
        this->gp[eax] = logic::val_base_addr;
        return this->gp[eax];
    }

    void prepare_574(std::uint32_t live_edx, std::uint32_t self_in) {
        this->push(0x38e96au, live_edx);
        this->gp[ecx] = self_in;
    }

    void call_helpers_and_finish(std::uint32_t self_in) {
        this->call(0x38e972u, 0x38e977u, logic::apu_helper_574_target,
                   [&](State &st) { dispatch_child(st, logic::apu_helper_574_target, 0x38e972u, false); });
        this->push(0x38e977u, 1u);
        this->gp[ecx] = self_in;
        this->call(0x38e97bu, 0x38e980u, logic::apu_helper_5ab_target,
                   [&](State &st) { dispatch_child(st, logic::apu_helper_5ab_target, 0x38e97bu, false); });
        this->push(0x38e980u, 2u);
        this->gp[ecx] = self_in;
        this->call(0x38e984u, 0x38e989u, logic::apu_helper_5ab_target,
                   [&](State &st) { dispatch_child(st, logic::apu_helper_5ab_target, 0x38e984u, false); });
        this->push(0x38e989u, 4u);
        this->gp[ecx] = self_in;
        this->call(0x38e98du, 0x38e992u, logic::apu_state_ctrl_target,
                   [&](State &st) { dispatch_child(st, logic::apu_state_ctrl_target, 0x38e98du, false); });
        this->gp[eax] = this->flags.logic(this->gp[eax] ^ this->gp[eax], 4);
        this->gp[esi] = this->pop(0x38e994u);
        this->ret(0x38e995u, 0u);
        this->publish(0x38e995u);
    }

    void loaded(Access, std::uint32_t, std::uint32_t) {}
    void stored(Access, std::uint32_t, std::uint32_t) {}

    void run() {
        Memory<Adapter> memory{*this};
        const auto outcome = logic::sound_apu_hw_init::run(memory, *this, this->gp[ecx]);
        this->reached(unsigned(outcome));
    }
};

template<class State, class Reference, class Dispatch, class FifoChild>
bool bridge(State &s, Reference reference, Dispatch dispatch_child, FifoChild fifo_child) {
    return run_owner(s, 0x38e8c9u, 0x38e995u, reference_mode(), verify_mode(), coverage(), summary(), reference,
        [&](State &v, std::uint32_t *c, Trace<State> *t) {
            return Adapter<State, Dispatch, FifoChild>(v, c, t, dispatch_child, fifo_child);
        });
}
} // namespace halo2::native_sound_apu_hw_init_detail
