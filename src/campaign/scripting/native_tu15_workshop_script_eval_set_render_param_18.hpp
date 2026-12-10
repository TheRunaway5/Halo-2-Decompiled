#pragma once
// Boundary adapter for HS script builtin render param setter, 2B6550
// (native_tu15_workshop_script_eval_set_render_param_18_systems.hpp).
// ABI: stdcall(op, thread, eval_flag) -> void, children 212010, 211DA0, RET 12.
// HALO2_REFERENCE_WORKSHOP_SCRIPT_EVAL_SET_RENDER_PARAM_18=1 restores translated body.
// HALO2_VERIFY_WORKSHOP_SCRIPT_EVAL_SET_RENDER_PARAM_18=1 verifies against reference.
#include "campaign/scripting/native_tu15_workshop_script_eval_set_render_param_18_systems.hpp"
#include "gameplay/native_tu15_small_queries_common.hpp"
#include <bit>

namespace halo2::native_workshop_script_eval_set_render_param_18_detail {
using native_object_tick_detail::Trace;
using namespace native_object_tick_detail::boundary;
using native_small_queries_detail::flag;
using native_small_queries_detail::VerifySummary;
using native_small_queries_detail::run_owner;
namespace logic = halo2::native_workshop_script_eval_set_render_param_18;
using Access = logic::workshop_script_eval_set_render_param_18::Access;
using Outcome = logic::workshop_script_eval_set_render_param_18::Outcome;

inline bool reference_mode() { static const bool v = flag("HALO2_REFERENCE_WORKSHOP_SCRIPT_EVAL_SET_RENDER_PARAM_18"); return v; }
inline bool verify_mode() { static const bool v = flag("HALO2_VERIFY_WORKSHOP_SCRIPT_EVAL_SET_RENDER_PARAM_18"); return v; }
enum Branch : unsigned { eval_failed, param_written, branch_count };
static_assert(unsigned(Outcome::param_written) + 1u == Branch::branch_count);
inline std::atomic<std::uint64_t> &coverage() { static std::atomic<std::uint64_t> v{0}; return v; }
inline VerifySummary &summary() { static VerifySummary v{"Workshop script eval set render param 18"}; return v; }

inline constexpr std::uint32_t sites[]{
    0x2b6550u, 0x2b6555u, 0x2b655cu, 0x2b6561u, 0x2b6569u,
    0x2b6579u, 0x2b657bu, 0x2b6581u,
};
static_assert(sizeof(sites) / sizeof(sites[0]) == unsigned(Access::param_w) + 1u);

template<class State, class Route>
struct Adapter : Port<State> {
    Route &route;
    Adapter(State &s, std::uint32_t *c, Trace<State> *t, Route &r) : Port<State>(s, c, t, {}), route(r) {}

    std::uint32_t instruction(Access a, std::uint32_t) const { return sites[unsigned(a)]; }
    std::uint32_t esp() const { return this->gp[Register::esp]; }
    void loaded(Access a, std::uint32_t, std::uint32_t v) {
        switch (a) {
        case Access::op_r:
        case Access::pcnt_r:
            this->gp[eax] = std::uint32_t(std::int32_t(std::bit_cast<std::int16_t>(std::uint16_t(v))));
            break;
        case Access::def_r: this->gp[eax] = v; break;
        case Access::arg3_r: this->gp[ecx] = v; break;
        case Access::arg2_r: this->gp[esi] = v; break;
        case Access::ev_val_r: this->gp[ecx] = (this->gp[ecx] & ~0xffu) | (v & 0xffu); break;
        case Access::state_ptr_r: this->gp[edx] = v; break;
        default: break;
        }
    }
    void stored(Access, std::uint32_t, std::uint32_t) {}

    std::uint32_t sext_op(std::uint16_t) const { return this->gp[eax]; }
    void save_esi() { this->push(0x2b6560u, this->gp[esi]); }
    void push_eval_prefix(std::uint32_t a3, std::uint32_t def) {
        this->push(0x2b6565u, a3);
        this->gp[edx] = def + 0xeu;
    }
    std::uint32_t call_eval_args(std::uint16_t, std::uint32_t thread) {
        this->push(0x2b656du, this->gp[edx]);
        this->push(0x2b656eu, this->gp[eax]);
        this->push(0x2b656fu, thread);
        this->call_routed(route, 0x2b6570u, 0x2b6575u, logic::kEvalArgsTarget);
        return this->gp[eax];
    }
    bool check_nonnull(std::uint32_t v) { this->flags.logic(v & v, 4); return !this->flags.zf; }
    void call_return(std::uint32_t thread) {
        this->gp[eax] = this->flags.logic(this->gp[eax] ^ this->gp[eax], 4);
        this->gp[ecx] = thread;
        this->call_routed(route, 0x2b6588u, 0x2b658du, logic::kHsReturnTarget);
    }
    void epilog() {
        this->gp[esi] = this->pop(0x2b658du);
        this->ret(0x2b658eu, 12u);
        this->publish(0x2b658eu);
    }

    void run() {
        Memory<Adapter> memory{*this};
        const auto outcome = logic::workshop_script_eval_set_render_param_18::run(memory, *this);
        this->reached(unsigned(outcome));
    }
};

template<class State, class Reference, class Route>
bool bridge(State &s, Reference reference, Route route) {
    return run_owner(s, 0x2b6550u, 0x2b658eu, reference_mode(), verify_mode(), coverage(), summary(), reference,
        [&](State &v, std::uint32_t *c, Trace<State> *t) { return Adapter<State, Route>(v, c, t, route); });
}
} // namespace halo2::native_workshop_script_eval_set_render_param_18_detail
