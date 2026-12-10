#pragma once
// Boundary adapter for HS script builtin object_set_flag_40, 2ABCA0
// (native_tu15_workshop_script_eval_object_set_flag_40_systems.hpp).
// ABI: stdcall(op, thread_idx, eval_flag) -> void, children 212010, 211DA0, RET 12.
// HALO2_REFERENCE_WORKSHOP_SCRIPT_EVAL_OBJECT_SET_FLAG_40=1 restores translated body.
// HALO2_VERIFY_WORKSHOP_SCRIPT_EVAL_OBJECT_SET_FLAG_40=1 verifies against reference.
#include "campaign/scripting/native_tu15_workshop_script_eval_object_set_flag_40_systems.hpp"
#include "gameplay/native_tu15_small_queries_common.hpp"
#include <bit>

namespace halo2::native_workshop_script_eval_object_set_flag_40_detail {
using native_object_tick_detail::Trace;
using namespace native_object_tick_detail::boundary;
using native_small_queries_detail::flag;
using native_small_queries_detail::VerifySummary;
using native_small_queries_detail::run_owner;
namespace logic = halo2::native_workshop_script_eval_object_set_flag_40;
using Access = logic::workshop_script_eval_object_set_flag_40::Access;
using Outcome = logic::workshop_script_eval_object_set_flag_40::Outcome;

inline bool reference_mode() { static const bool v = flag("HALO2_REFERENCE_WORKSHOP_SCRIPT_EVAL_OBJECT_SET_FLAG_40"); return v; }
inline bool verify_mode() { static const bool v = flag("HALO2_VERIFY_WORKSHOP_SCRIPT_EVAL_OBJECT_SET_FLAG_40"); return v; }
enum Branch : unsigned { eval_failed, invalid_obj, flag_set, flag_cleared, branch_count };
static_assert(unsigned(Outcome::flag_cleared) + 1u == Branch::branch_count);
inline std::atomic<std::uint64_t> &coverage() { static std::atomic<std::uint64_t> v{0}; return v; }
inline VerifySummary &summary() { static VerifySummary v{"Workshop script eval object set flag 40"}; return v; }

inline constexpr std::uint32_t sites[]{
    0x2abca0u, 0x2abca5u, 0x2abcacu, 0x2abcb1u, 0x2abcb9u,
    0x2abcc9u, 0x2abcd0u, 0x2abcd6u, 0x2abce2u, 0x2abce6u,
    0x2abcf3u, 0x2abcf3u, 0x2abd04u, 0x2abd04u,
};
static_assert(sizeof(sites) / sizeof(sites[0]) == unsigned(Access::fl_clr_w) + 1u);

template<class State, class Route>
struct Adapter : Port<State> {
    Route &route;
    Adapter(State &s, std::uint32_t *c, Trace<State> *t, Route &r) : Port<State>(s, c, t, {}), route(r) {}

    std::uint32_t instruction(Access a, std::uint32_t) const { return sites[unsigned(a)]; }
    std::uint32_t esp() const { return this->gp[Register::esp]; }
    void loaded(Access a, std::uint32_t, std::uint32_t v) {
        switch (a) {
        case Access::op_read:
        case Access::param_cnt_r:
            this->gp[eax] = std::uint32_t(std::int32_t(std::bit_cast<std::int16_t>(std::uint16_t(v))));
            break;
        case Access::def_ptr_r: this->gp[eax] = v; break;
        case Access::arg3_r:
        case Access::ev_handle_r:
        case Access::obj_ptr_r: this->gp[ecx] = v; break;
        case Access::arg2_r: this->gp[esi] = v; break;
        case Access::obj_tbl_r:
        case Access::obj_data_r: this->gp[edx] = v; break;
        case Access::ev_bool_r: this->gp[edx] = (this->gp[edx] & ~0xffu) | (v & 0xffu); break;
        default: break;
        }
    }
    void stored(Access, std::uint32_t, std::uint32_t) {}

    std::uint32_t sext_op(std::uint16_t) const { return this->gp[eax]; }
    void save_esi() { this->push(0x2abcb0u, this->gp[esi]); }
    void push_eval_prefix(std::uint32_t a3, std::uint32_t def) {
        this->push(0x2abcb5u, a3);
        this->gp[edx] = def + 0xeu;
    }
    std::uint32_t call_eval_args(std::uint16_t, std::uint32_t thread) {
        this->push(0x2abcbdu, this->gp[edx]);
        this->push(0x2abcbeu, this->gp[eax]);
        this->push(0x2abcbfu, thread);
        this->call_routed(route, 0x2abcc0u, 0x2abcc5u, logic::kEvalArgsTarget);
        return this->gp[eax];
    }
    bool check_nonnull(std::uint32_t v) { this->flags.logic(v & v, 4); return !this->flags.zf; }
    bool check_valid(std::uint32_t h) { this->flags.minus(h, 0xffffffffu, 4); return !this->flags.zf; }
    std::uint32_t compute_slot_off(std::uint32_t h) {
        this->gp[ecx] = this->flags.logic(h & 0xffffu, 4);
        this->gp[ecx] = this->gp[ecx] + this->gp[ecx] * 2u;
        return this->gp[ecx] * 4u;
    }
    std::uint32_t add_10a(std::uint32_t obj) {
        this->gp[ecx] = this->flags.plus(obj, 0x10au, 4);
        return this->gp[ecx];
    }
    bool check_nonzero8(std::uint8_t b) { this->flags.logic(b & b, 1); return !this->flags.zf; }
    std::uint8_t or_40(std::uint8_t c) { return std::uint8_t(this->flags.logic(c | 0x40u, 1)); }
    std::uint8_t and_bf(std::uint8_t c) { return std::uint8_t(this->flags.logic(c & 0xbfu, 1)); }
    void call_return_set(std::uint32_t thread) {
        this->gp[eax] = this->flags.logic(this->gp[eax] ^ this->gp[eax], 4);
        this->gp[ecx] = thread;
        this->call_routed(route, 0x2abcfbu, 0x2abd00u, logic::kHsReturnTarget);
    }
    void call_return_common(std::uint32_t thread) {
        this->gp[eax] = this->flags.logic(this->gp[eax] ^ this->gp[eax], 4);
        this->gp[ecx] = thread;
        this->call_routed(route, 0x2abd0cu, 0x2abd11u, logic::kHsReturnTarget);
    }
    void epilog_set() { this->gp[esi] = this->pop(0x2abd00u); this->ret(0x2abd01u, 12u); this->publish(0x2abd01u); }
    void epilog_common() { this->gp[esi] = this->pop(0x2abd11u); this->ret(0x2abd12u, 12u); this->publish(0x2abd12u); }

    void run() {
        Memory<Adapter> memory{*this};
        const auto outcome = logic::workshop_script_eval_object_set_flag_40::run(memory, *this);
        this->reached(unsigned(outcome));
    }
};

template<class State, class Reference, class Route>
bool bridge(State &s, Reference reference, Route route) {
    return run_owner(s, 0x2abca0u, 0x2abd12u, reference_mode(), verify_mode(), coverage(), summary(), reference,
        [&](State &v, std::uint32_t *c, Trace<State> *t) { return Adapter<State, Route>(v, c, t, route); });
}
} // namespace halo2::native_workshop_script_eval_object_set_flag_40_detail
