#pragma once
// Boundary adapter for workshop unit controls reset builtin, 2B2D80
// (native_tu15_workshop_unit_controls_reset_systems.hpp).
// ABI: stdcall(fn_index, thread_index, eval_flag) (RET 12); dispatches 0x211DA0.
// HALO2_REFERENCE_WORKSHOP_UNIT_CONTROLS_RESET=1 restores the translated body.
// HALO2_VERIFY_WORKSHOP_UNIT_CONTROLS_RESET=1 records the native run and replays
// the unmodified translated body against it.
#include "campaign/scripting/native_tu15_workshop_unit_controls_reset_systems.hpp"
#include "gameplay/native_tu15_small_queries_common.hpp"

namespace halo2::native_workshop_unit_controls_reset_detail {
using native_object_tick_detail::Trace;
using namespace native_object_tick_detail::boundary;
using native_small_queries_detail::flag;
using native_small_queries_detail::VerifySummary;
using native_small_queries_detail::run_owner;
namespace logic = halo2::native_workshop_unit_controls_reset;
using Access = logic::workshop_unit_controls_reset::Access;
using Outcome = logic::workshop_unit_controls_reset::Outcome;

inline bool reference_mode() { static const bool v = flag("HALO2_REFERENCE_WORKSHOP_UNIT_CONTROLS_RESET"); return v; }
inline bool verify_mode() { static const bool v = flag("HALO2_VERIFY_WORKSHOP_UNIT_CONTROLS_RESET"); return v; }
enum Branch : unsigned { reset_controls, branch_count };
static_assert(unsigned(Outcome::reset_controls) == Branch::reset_controls);
inline std::atomic<std::uint64_t> &coverage() { static std::atomic<std::uint64_t> v{0}; return v; }
inline VerifySummary &summary() { static VerifySummary v{"Workshop unit controls reset"}; return v; }

inline constexpr std::uint32_t sites[]{
    0x2b2d80u, 0x2b2d87u, 0x2b2d8au, 0x2b2d8du,
};
static_assert(sizeof(sites) / sizeof(sites[0]) == unsigned(Access::thread_index_arg) + 1u);

template<class State, class Dispatch> struct Adapter : Port<State> {
    Dispatch &dispatch_child;
    Adapter(State &s, std::uint32_t *c, Trace<State> *t, Dispatch &d)
        : Port<State>(s, c, t, {}), dispatch_child(d) {}

    std::uint32_t instruction(Access a, std::uint32_t) const { return sites[unsigned(a)]; }

    std::uint32_t zero_ecx() {
        this->gp[ecx] = this->flags.logic(this->gp[ecx] ^ this->gp[ecx], 4);
        return this->gp[ecx];
    }

    std::uint32_t thread_index_arg_addr() const { return this->gp[esp] + 8u; }

    void call_hs_return_and_finish() {
        this->gp[eax] = this->flags.logic(this->gp[eax] ^ this->gp[eax], 4);
        this->call(0x2b2d93u, 0x2b2d98u, logic::hs_return_target,
                   [&](State &st) { dispatch_child(st, logic::hs_return_target, 0x2b2d93u, false); });
        this->ret(0x2b2d98u, 12u);
        this->publish(0x2b2d98u);
    }

    void loaded(Access a, std::uint32_t, std::uint32_t v) {
        if (a == Access::controls_ptr_read) this->gp[eax] = v;
        else if (a == Access::thread_index_arg) this->gp[ecx] = v;
    }

    void stored(Access, std::uint32_t, std::uint32_t) {}

    void run() {
        Memory<Adapter> memory{*this};
        const auto outcome = logic::workshop_unit_controls_reset::run(memory, *this);
        this->reached(unsigned(outcome));
    }
};

template<class State, class Reference, class Dispatch>
bool bridge(State &s, Reference reference, Dispatch dispatch_child) {
    return run_owner(s, 0x2b2d80u, 0x2b2d98u, reference_mode(), verify_mode(), coverage(), summary(), reference,
        [&](State &v, std::uint32_t *c, Trace<State> *t) { return Adapter<State, Dispatch>(v, c, t, dispatch_child); });
}
} // namespace halo2::native_workshop_unit_controls_reset_detail
