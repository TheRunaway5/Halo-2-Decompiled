#pragma once
// Boundary adapter for workshop unit controls active query builtin, 2B2DA0
// (native_tu15_workshop_unit_controls_active_systems.hpp).
// ABI: stdcall(fn_index, thread_index, eval_flag) (RET 12); dispatches 0x211DA0.
// HALO2_REFERENCE_WORKSHOP_UNIT_CONTROLS_ACTIVE=1 restores the translated body.
// HALO2_VERIFY_WORKSHOP_UNIT_CONTROLS_ACTIVE=1 records the native run and replays
// the unmodified translated body against it.
#include "campaign/scripting/native_tu15_workshop_unit_controls_active_systems.hpp"
#include "gameplay/native_tu15_small_queries_common.hpp"

namespace halo2::native_workshop_unit_controls_active_detail {
using native_object_tick_detail::Trace;
using namespace native_object_tick_detail::boundary;
using native_small_queries_detail::flag;
using native_small_queries_detail::VerifySummary;
using native_small_queries_detail::run_owner;
namespace logic = halo2::native_workshop_unit_controls_active;
using Access = logic::workshop_unit_controls_active::Access;
using Outcome = logic::workshop_unit_controls_active::Outcome;

inline bool reference_mode() { static const bool v = flag("HALO2_REFERENCE_WORKSHOP_UNIT_CONTROLS_ACTIVE"); return v; }
inline bool verify_mode() { static const bool v = flag("HALO2_VERIFY_WORKSHOP_UNIT_CONTROLS_ACTIVE"); return v; }
enum Branch : unsigned { inactive, active, branch_count };
static_assert(unsigned(Outcome::active) == Branch::active);
inline std::atomic<std::uint64_t> &coverage() { static std::atomic<std::uint64_t> v{0}; return v; }
inline VerifySummary &summary() { static VerifySummary v{"Workshop unit controls active"}; return v; }

inline constexpr std::uint32_t sites[]{
    0x2b2da1u, 0x2b2da6u, 0x2b2daeu, 0x2b2db5u, 0x2b2db8u, 0x2b2dbbu,
};
static_assert(sizeof(sites) / sizeof(sites[0]) == unsigned(Access::thread_index_arg) + 1u);

template<class State, class Dispatch> struct Adapter : Port<State> {
    Dispatch &dispatch_child;
    Adapter(State &s, std::uint32_t *c, Trace<State> *t, Dispatch &d)
        : Port<State>(s, c, t, {}), dispatch_child(d) {}

    std::uint32_t instruction(Access a, std::uint32_t) const { return sites[unsigned(a)]; }

    void push_local_slot() { this->push(0x2b2da0u, this->gp[ecx]); }
    std::uint32_t local_slot_addr() const { return this->gp[esp]; }
    std::uint32_t thread_index_arg_addr() const { return this->gp[esp] + 0xcu; }

    std::uint8_t extract_active_bit(std::uint32_t fl) {
        auto &gp = this->gp;
        gp[ecx] = this->flags.right(fl, logic::active_flag_shift, 4, false);
        const std::uint32_t cl = this->flags.logic((gp[ecx] & 0xffu) & logic::active_flag_mask, 1);
        set_low_byte(gp[ecx], cl);
        return static_cast<std::uint8_t>(cl & 0xffu);
    }

    void call_hs_return_and_finish() {
        this->call(0x2b2dbfu, 0x2b2dc4u, logic::hs_return_target,
                   [&](State &st) { dispatch_child(st, logic::hs_return_target, 0x2b2dbfu, false); });
        this->gp[ecx] = this->pop(0x2b2dc4u);
        this->ret(0x2b2dc5u, 12u);
        this->publish(0x2b2dc5u);
    }

    void loaded(Access a, std::uint32_t, std::uint32_t v) {
        using enum Access;
        if (a == controls_ptr_read || a == local_slot_read) this->gp[eax] = v;
        else if (a == flags_read || a == thread_index_arg) this->gp[ecx] = v;
    }

    void stored(Access, std::uint32_t, std::uint32_t) {}

    void run() {
        Memory<Adapter> memory{*this};
        const auto outcome = logic::workshop_unit_controls_active::run(memory, *this);
        this->reached(unsigned(outcome));
    }
};

template<class State, class Reference, class Dispatch>
bool bridge(State &s, Reference reference, Dispatch dispatch_child) {
    return run_owner(s, 0x2b2da0u, 0x2b2dc5u, reference_mode(), verify_mode(), coverage(), summary(), reference,
        [&](State &v, std::uint32_t *c, Trace<State> *t) { return Adapter<State, Dispatch>(v, c, t, dispatch_child); });
}
} // namespace halo2::native_workshop_unit_controls_active_detail
