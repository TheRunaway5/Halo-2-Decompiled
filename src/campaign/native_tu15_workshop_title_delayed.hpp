#pragma once
// Boundary adapter for workshop script builtin cinematic_set_title_delayed, 2B3620
// (native_tu15_workshop_title_delayed_systems.hpp).
// ABI: stdcall(int16 fn_index, uint32 thread_index, uint32 eval_flag) (RET 12).
// Dispatches 0x212010 and 0x211DA0, and calls direct run_13ecc0.
// HALO2_REFERENCE_WORKSHOP_TITLE_DELAYED=1 restores the translated body.
// HALO2_VERIFY_WORKSHOP_TITLE_DELAYED=1 records the native run and replays
// the unmodified translated body against it.
#include "campaign/native_tu15_workshop_title_delayed_systems.hpp"
#include "gameplay/native_tu15_small_queries_common.hpp"

namespace halo2::native_workshop_title_delayed_detail {
using native_object_tick_detail::Trace;
using namespace native_object_tick_detail::boundary;
using native_small_queries_detail::flag;
using native_small_queries_detail::VerifySummary;
using native_small_queries_detail::run_owner;
namespace logic = halo2::native_workshop_title_delayed;
using Access = logic::workshop_title_delayed::Access;
using Outcome = logic::workshop_title_delayed::Outcome;

inline bool reference_mode() { static const bool v = flag("HALO2_REFERENCE_WORKSHOP_TITLE_DELAYED"); return v; }
inline bool verify_mode() { static const bool v = flag("HALO2_VERIFY_WORKSHOP_TITLE_DELAYED"); return v; }
enum Branch : unsigned { eval_null, title_dispatched, branch_count };
static_assert(unsigned(Outcome::title_dispatched) == Branch::title_dispatched);
inline std::atomic<std::uint64_t> &coverage() { static std::atomic<std::uint64_t> v{0}; return v; }
inline VerifySummary &summary() { static VerifySummary v{"Workshop title delayed"}; return v; }

inline constexpr std::uint32_t sites[]{
    0x2b3620u, 0x2b3625u, 0x2b362cu, 0x2b3631u, 0x2b3639u, 0x2b3649u, 0x2b364eu,
};
static_assert(sizeof(sites) / sizeof(sites[0]) == unsigned(Access::title_param_read) + 1u);

template<class State, class Dispatch, class ActivateChild> struct Adapter : Port<State> {
    Dispatch &dispatch_child;
    ActivateChild &activate_child;
    Adapter(State &s, std::uint32_t *c, Trace<State> *t, Dispatch &d, ActivateChild &ac)
        : Port<State>(s, c, t, {}), dispatch_child(d), activate_child(ac) {}

    std::uint32_t instruction(Access a, std::uint32_t) const { return sites[unsigned(a)]; }

    std::uint32_t fn_index_arg_addr() const { return this->gp[esp] + 0x4u; }
    std::uint32_t eval_flag_arg_addr() const { return this->gp[esp] + 0xcu; }
    std::uint32_t thread_index_arg_addr() const { return this->gp[esp] + 0xcu; }

    void push_esi() { this->push(0x2b3630u, this->gp[esi]); }
    void push_eval_flag(std::uint32_t eval_flag) { this->push(0x2b3635u, eval_flag); }

    std::uint32_t compute_param_types(std::uint32_t addr) {
        this->gp[edx] = addr;
        return addr;
    }

    std::uint32_t call_eval_args(std::uint32_t param_types, std::uint32_t param_count, std::uint32_t thread_idx) {
        this->push(0x2b363du, param_types);
        this->push(0x2b363eu, param_count);
        this->push(0x2b363fu, thread_idx);
        this->call(0x2b3640u, 0x2b3645u, logic::hs_eval_args_target,
                   [&](State &st) { dispatch_child(st, logic::hs_eval_args_target, 0x2b3640u, false); });
        return this->gp[eax];
    }

    bool test_params_nonnull(std::uint32_t params) {
        this->flags.logic(params & params, 4);
        return !this->flags.zf;
    }

    void zero_edx() {
        this->gp[edx] = this->flags.logic(this->gp[edx] ^ this->gp[edx], 4);
    }

    void call_title_activate(std::uint32_t delay_bits, std::uint32_t title_word) {
        this->push(0x2b3651u, delay_bits);
        this->push(0x2b3652u, title_word & 0xffffu);
        this->call(0x2b3653u, 0x2b3658u, logic::title_activate_target, activate_child);
    }

    void call_hs_return(std::uint32_t thread_idx) {
        this->gp[eax] = this->flags.logic(this->gp[eax] ^ this->gp[eax], 4);
        this->gp[ecx] = thread_idx;
        this->call(0x2b365cu, 0x2b3661u, logic::hs_return_target,
                   [&](State &st) { dispatch_child(st, logic::hs_return_target, 0x2b365cu, false); });
    }

    void finish() {
        this->gp[esi] = this->pop(0x2b3661u);
        this->ret(0x2b3662u, logic::stack_cleanup_bytes);
        this->publish(0x2b3662u);
    }

    void loaded(Access a, std::uint32_t, std::uint32_t v) {
        auto &gp = this->gp;
        using enum Access;
        switch (a) {
        case fn_index_arg:
        case param_count_read:
            gp[eax] = logic::widen16(v);
            break;
        case fn_def_ptr_read:
            gp[eax] = v;
            break;
        case eval_flag_arg:
        case delay_param_read:
            gp[ecx] = v;
            break;
        case thread_index_arg:
            gp[esi] = v;
            break;
        case title_param_read:
            gp[edx] = (gp[edx] & 0xffff0000u) | (v & 0xffffu);
            break;
        }
    }

    void stored(Access, std::uint32_t, std::uint32_t) {}

    void run() {
        Memory<Adapter> memory{*this};
        const auto outcome = logic::workshop_title_delayed::run(memory, *this);
        this->reached(unsigned(outcome));
    }
};

template<class State, class Reference, class Dispatch, class ActivateChild>
bool bridge(State &s, Reference reference, Dispatch dispatch_child, ActivateChild activate_child) {
    return run_owner(s, 0x2b3620u, 0x2b3662u, reference_mode(), verify_mode(), coverage(), summary(), reference,
        [&](State &v, std::uint32_t *c, Trace<State> *t) {
            return Adapter<State, Dispatch, ActivateChild>(v, c, t, dispatch_child, activate_child);
        });
}
} // namespace halo2::native_workshop_title_delayed_detail
