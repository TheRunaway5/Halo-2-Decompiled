#pragma once
// Boundary adapter for HS script builtin sound group preloader, 2B3E10
// (native_tu15_workshop_script_eval_sound_group_systems.hpp).
// ABI: stdcall(op, thread, eval_flag) -> void, children 212010, 18D1D0, 211DA0, RET 12.
// HALO2_REFERENCE_WORKSHOP_SCRIPT_EVAL_SOUND_GROUP=1 restores translated body.
// HALO2_VERIFY_WORKSHOP_SCRIPT_EVAL_SOUND_GROUP=1 verifies against reference.
#include "campaign/scripting/native_tu15_workshop_script_eval_sound_group_systems.hpp"
#include "gameplay/native_tu15_small_queries_common.hpp"
#include <bit>

namespace halo2::native_workshop_script_eval_sound_group_detail {
using native_object_tick_detail::Trace;
using namespace native_object_tick_detail::boundary;
using native_small_queries_detail::flag;
using native_small_queries_detail::VerifySummary;
using native_small_queries_detail::run_owner;
namespace logic = halo2::native_workshop_script_eval_sound_group;
using Access = logic::workshop_script_eval_sound_group::Access;
using Outcome = logic::workshop_script_eval_sound_group::Outcome;

inline bool reference_mode() { static const bool v = flag("HALO2_REFERENCE_WORKSHOP_SCRIPT_EVAL_SOUND_GROUP"); return v; }
inline bool verify_mode() { static const bool v = flag("HALO2_VERIFY_WORKSHOP_SCRIPT_EVAL_SOUND_GROUP"); return v; }
enum Branch : unsigned { eval_failed, evaluated_and_called, branch_count };
static_assert(unsigned(Outcome::evaluated_and_called) + 1u == Branch::branch_count);
inline std::atomic<std::uint64_t> &coverage() { static std::atomic<std::uint64_t> v{0}; return v; }
inline VerifySummary &summary() { static VerifySummary v{"Workshop script eval sound group"}; return v; }

inline constexpr std::uint32_t sites[]{
    0x2b3e10u, 0x2b3e15u, 0x2b3e1cu, 0x2b3e21u, 0x2b3e29u, 0x2b3e39u,
};
static_assert(sizeof(sites) / sizeof(sites[0]) == unsigned(Access::ev_hdl_r) + 1u);

template<class State, class Route, class DirectChild>
struct Adapter : Port<State> {
    Route &route;
    DirectChild &direct_child;
    Adapter(State &s, std::uint32_t *c, Trace<State> *t, Route &r, DirectChild &dc)
        : Port<State>(s, c, t, {}), route(r), direct_child(dc) {}

    std::uint32_t instruction(Access a, std::uint32_t) const { return sites[unsigned(a)]; }
    std::uint32_t esp() const { return this->gp[Register::esp]; }
    void loaded(Access a, std::uint32_t, std::uint32_t v) {
        switch (a) {
        case Access::op_r:
        case Access::pcnt_r:
            this->gp[eax] = std::uint32_t(std::int32_t(std::bit_cast<std::int16_t>(std::uint16_t(v))));
            break;
        case Access::def_r:
        case Access::ev_hdl_r: this->gp[eax] = v; break;
        case Access::arg3_r: this->gp[ecx] = v; break;
        case Access::arg2_r: this->gp[esi] = v; break;
        }
    }
    void stored(Access, std::uint32_t, std::uint32_t) {}

    std::uint32_t sext_op(std::uint16_t) const { return this->gp[eax]; }
    void save_esi() { this->push(0x2b3e20u, this->gp[esi]); }
    void push_eval_prefix(std::uint32_t a3, std::uint32_t def) {
        this->push(0x2b3e25u, a3);
        this->gp[edx] = def + 0xeu;
    }
    std::uint32_t call_eval_args(std::uint16_t, std::uint32_t thread) {
        this->push(0x2b3e2du, this->gp[edx]);
        this->push(0x2b3e2eu, this->gp[eax]);
        this->push(0x2b3e2fu, thread);
        this->call_routed(route, 0x2b3e30u, 0x2b3e35u, logic::kEvalArgsTarget);
        return this->gp[eax];
    }
    bool check_nonnull(std::uint32_t v) { this->flags.logic(v & v, 4); return !this->flags.zf; }
    void call_child_and_return(std::uint32_t, std::uint32_t thread) {
        this->call(0x2b3e3bu, 0x2b3e40u, 0x18d1d0u, direct_child);
        this->gp[eax] = this->flags.logic(this->gp[eax] ^ this->gp[eax], 4);
        this->gp[ecx] = thread;
        this->call_routed(route, 0x2b3e44u, 0x2b3e49u, logic::kHsReturnTarget);
    }
    void epilog() {
        this->gp[esi] = this->pop(0x2b3e49u);
        this->ret(0x2b3e4au, 12u);
        this->publish(0x2b3e4au);
    }

    void run() {
        Memory<Adapter> memory{*this};
        const auto outcome = logic::workshop_script_eval_sound_group::run(memory, *this);
        this->reached(unsigned(outcome));
    }
};

template<class State, class Reference, class Route, class DirectChild>
bool bridge(State &s, Reference reference, Route route, DirectChild direct_child) {
    return run_owner(s, 0x2b3e10u, 0x2b3e4au, reference_mode(), verify_mode(), coverage(), summary(), reference,
        [&](State &v, std::uint32_t *c, Trace<State> *t) {
            return Adapter<State, Route, DirectChild>(v, c, t, route, direct_child);
        });
}
} // namespace halo2::native_workshop_script_eval_sound_group_detail
