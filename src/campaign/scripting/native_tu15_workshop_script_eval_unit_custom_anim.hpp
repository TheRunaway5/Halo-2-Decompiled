#pragma once
// Boundary adapter for HS script builtin unit custom animation, 2ACCF0
// (native_tu15_workshop_script_eval_unit_custom_anim_systems.hpp).
// ABI: stdcall(op, thread, eval_flag) -> void, children 212010, 10F710, 211DA0, RET 12.
// HALO2_REFERENCE_WORKSHOP_SCRIPT_EVAL_UNIT_CUSTOM_ANIM=1 restores translated body.
// HALO2_VERIFY_WORKSHOP_SCRIPT_EVAL_UNIT_CUSTOM_ANIM=1 verifies against reference.
#include "campaign/scripting/native_tu15_workshop_script_eval_unit_custom_anim_systems.hpp"
#include "gameplay/native_tu15_small_queries_common.hpp"
#include <bit>

namespace halo2::native_workshop_script_eval_unit_custom_anim_detail {
using native_object_tick_detail::Trace;
using namespace native_object_tick_detail::boundary;
using native_small_queries_detail::flag;
using native_small_queries_detail::VerifySummary;
using native_small_queries_detail::run_owner;
namespace logic = halo2::native_workshop_script_eval_unit_custom_anim;
using Access = logic::workshop_script_eval_unit_custom_anim::Access;
using Outcome = logic::workshop_script_eval_unit_custom_anim::Outcome;

inline bool reference_mode() { static const bool v = flag("HALO2_REFERENCE_WORKSHOP_SCRIPT_EVAL_UNIT_CUSTOM_ANIM"); return v; }
inline bool verify_mode() { static const bool v = flag("HALO2_VERIFY_WORKSHOP_SCRIPT_EVAL_UNIT_CUSTOM_ANIM"); return v; }
enum Branch : unsigned { eval_failed, evaluated_and_called, branch_count };
static_assert(unsigned(Outcome::evaluated_and_called) + 1u == Branch::branch_count);
inline std::atomic<std::uint64_t> &coverage() { static std::atomic<std::uint64_t> v{0}; return v; }
inline VerifySummary &summary() { static VerifySummary v{"Workshop script eval unit custom anim"}; return v; }

inline constexpr std::uint32_t sites[]{
    0x2accf0u, 0x2accf5u, 0x2accfcu, 0x2acd01u, 0x2acd09u, 0x2acd19u, 0x2acd1cu, 0x2acd1eu,
};
static_assert(sizeof(sites) / sizeof(sites[0]) == unsigned(Access::ev_a1_r) + 1u);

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
        case Access::def_r:
        case Access::ev_a1_r: this->gp[eax] = v; break;
        case Access::arg3_r:
        case Access::ev_a2_r: this->gp[ecx] = v; break;
        case Access::arg2_r: this->gp[esi] = v; break;
        case Access::ev_a0_r: this->gp[edx] = v; break;
        }
    }
    void stored(Access, std::uint32_t, std::uint32_t) {}

    std::uint32_t sext_op(std::uint16_t) const { return this->gp[eax]; }
    void save_esi() { this->push(0x2acd00u, this->gp[esi]); }
    void push_eval_prefix(std::uint32_t a3, std::uint32_t def) {
        this->push(0x2acd05u, a3);
        this->gp[edx] = def + 0xeu;
    }
    std::uint32_t call_eval_args(std::uint16_t, std::uint32_t thread) {
        this->push(0x2acd0du, this->gp[edx]);
        this->push(0x2acd0eu, this->gp[eax]);
        this->push(0x2acd0fu, thread);
        this->call_routed(route, 0x2acd10u, 0x2acd15u, logic::kEvalArgsTarget);
        return this->gp[eax];
    }
    bool check_nonnull(std::uint32_t v) { this->flags.logic(v & v, 4); return !this->flags.zf; }
    void call_anim_and_return(std::uint32_t a_ecx, std::uint32_t a_edx, std::uint32_t, std::uint32_t thread) {
        this->push(0x2acd21u, 0u);
        this->push(0x2acd23u, 1u);
        this->push(0x2acd25u, 0xffffffffu);
        this->push(0x2acd27u, 0u);
        this->push(0x2acd29u, a_ecx);
        this->push(0x2acd2au, a_edx);
        this->call_routed(route, 0x2acd2bu, 0x2acd30u, logic::kCustomAnimTarget);
        this->gp[eax] = this->flags.logic(this->gp[eax] ^ this->gp[eax], 4);
        this->gp[ecx] = thread;
        this->call_routed(route, 0x2acd34u, 0x2acd39u, logic::kHsReturnTarget);
    }
    void epilog() {
        this->gp[esi] = this->pop(0x2acd39u);
        this->ret(0x2acd3au, 12u);
        this->publish(0x2acd3au);
    }

    void run() {
        Memory<Adapter> memory{*this};
        const auto outcome = logic::workshop_script_eval_unit_custom_anim::run(memory, *this);
        this->reached(unsigned(outcome));
    }
};

template<class State, class Reference, class Route>
bool bridge(State &s, Reference reference, Route route) {
    return run_owner(s, 0x2accf0u, 0x2acd3au, reference_mode(), verify_mode(), coverage(), summary(), reference,
        [&](State &v, std::uint32_t *c, Trace<State> *t) { return Adapter<State, Route>(v, c, t, route); });
}
} // namespace halo2::native_workshop_script_eval_unit_custom_anim_detail
