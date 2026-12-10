#pragma once
// Boundary adapter for workshop unit impervious-flag setter builtin, 2AD5B0
// (native_tu15_workshop_unit_impervious_systems.hpp).
// ABI: stdcall(int16 fn_index, uint32 thread_index, uint32 eval_flag) (RET 12).
// Dispatches 0x212010 and 0x211DA0.
// HALO2_REFERENCE_WORKSHOP_UNIT_IMPERVIOUS=1 restores the translated body.
// HALO2_VERIFY_WORKSHOP_UNIT_IMPERVIOUS=1 records the native run and replays
// the unmodified translated body against it.
#include "campaign/scripting/native_tu15_workshop_unit_impervious_systems.hpp"
#include "gameplay/native_tu15_small_queries_common.hpp"

namespace halo2::native_workshop_unit_impervious_detail {
using native_object_tick_detail::Trace;
using namespace native_object_tick_detail::boundary;
using native_small_queries_detail::flag;
using native_small_queries_detail::VerifySummary;
using native_small_queries_detail::run_owner;
namespace logic = halo2::native_workshop_unit_impervious;
using Access = logic::workshop_unit_impervious::Access;
using Outcome = logic::workshop_unit_impervious::Outcome;

inline bool reference_mode() { static const bool v = flag("HALO2_REFERENCE_WORKSHOP_UNIT_IMPERVIOUS"); return v; }
inline bool verify_mode() { static const bool v = flag("HALO2_VERIFY_WORKSHOP_UNIT_IMPERVIOUS"); return v; }
enum Branch : unsigned { no_args, invalid_unit, flag_set, flag_cleared, branch_count };
static_assert(unsigned(Outcome::flag_cleared) == Branch::flag_cleared);
inline std::atomic<std::uint64_t> &coverage() { static std::atomic<std::uint64_t> v{0}; return v; }
inline VerifySummary &summary() { static VerifySummary v{"Workshop unit impervious"}; return v; }

inline constexpr std::uint32_t sites[]{
    0x2ad5b0u, 0x2ad5b5u, 0x2ad5bcu, 0x2ad5c1u, 0x2ad5c9u, 0x2ad5d9u,
    0x2ad5e0u, 0x2ad5e6u, 0x2ad5f2u, 0x2ad5f6u, 0x2ad5f9u, 0x2ad60cu,
    0x2ad61eu,
};
static_assert(sizeof(sites) / sizeof(sites[0]) == unsigned(Access::control_flags_clear_write) + 1u);

template<class State, class Dispatch> struct Adapter : Port<State> {
    Dispatch &dispatch_child;
    Adapter(State &s, std::uint32_t *c, Trace<State> *t, Dispatch &d)
        : Port<State>(s, c, t, {}), dispatch_child(d) {}

    std::uint32_t instruction(Access a, std::uint32_t) const { return sites[unsigned(a)]; }

    std::uint32_t fn_index_arg_addr() const { return this->gp[esp] + 4u; }
    std::uint32_t eval_flag_arg_addr() const { return this->gp[esp] + 0xcu; }
    void push_esi() { this->push(0x2ad5c0u, this->gp[esi]); }
    std::uint32_t thread_index_arg_addr() const { return this->gp[esp] + 0xcu; }

    void push_eval_flag_and_types(std::uint32_t eval_flag, std::uint32_t param_types_addr) {
        this->push(0x2ad5c5u, eval_flag);
        this->gp[edx] = param_types_addr;
    }

    std::uint32_t call_eval_args(std::uint32_t param_types_addr, std::uint32_t param_count, std::uint32_t thread_idx) {
        this->push(0x2ad5cdu, param_types_addr);
        this->push(0x2ad5ceu, param_count);
        this->push(0x2ad5cfu, thread_idx);
        this->call(0x2ad5d0u, 0x2ad5d5u, logic::hs_eval_args_target,
                   [&](State &st) { dispatch_child(st, logic::hs_eval_args_target, 0x2ad5d0u, false); });
        return this->gp[eax];
    }

    bool test_nonzero(std::uint32_t v) {
        this->flags.logic(v & v, 4);
        return !this->flags.zf;
    }

    bool cmp_invalid_datum(std::uint32_t datum) {
        this->flags.minus(datum, logic::invalid_datum, 4);
        return this->flags.zf;
    }

    std::uint32_t compute_object_triple(std::uint32_t datum) {
        auto &gp = this->gp;
        gp[ecx] = this->flags.logic(datum & 0xffffu, 4);
        gp[ecx] = gp[ecx] + gp[ecx] * 2u;
        return gp[ecx];
    }

    std::uint32_t add_control_flags_offset(std::uint32_t obj) {
        this->gp[ecx] = this->flags.plus(obj, offsetof(logic::UnitControlLayout, control_flags), 4);
        return this->gp[ecx];
    }

    bool test_enabled_byte(std::uint8_t b) {
        this->flags.logic(b & b, 1);
        return !this->flags.zf;
    }

    std::uint32_t set_impervious_bit(std::uint32_t fl) {
        this->gp[eax] = this->flags.logic(fl | logic::unit_impervious_bit, 4);
        return this->gp[eax];
    }

    std::uint32_t clear_impervious_bit(std::uint32_t fl) {
        this->gp[eax] = this->flags.logic(fl & logic::unit_impervious_clear_mask, 4);
        return this->gp[eax];
    }

    void call_hs_return_set_and_finish(std::uint32_t thread_idx) {
        this->gp[eax] = this->flags.logic(this->gp[eax] ^ this->gp[eax], 4);
        this->gp[ecx] = thread_idx;
        this->call(0x2ad612u, 0x2ad617u, logic::hs_return_target,
                   [&](State &st) { dispatch_child(st, logic::hs_return_target, 0x2ad612u, false); });
        this->gp[esi] = this->pop(0x2ad617u);
        this->ret(0x2ad618u, 12u);
        this->publish(0x2ad618u);
    }

    void call_hs_return_common_and_finish(std::uint32_t thread_idx) {
        this->gp[eax] = this->flags.logic(this->gp[eax] ^ this->gp[eax], 4);
        this->gp[ecx] = thread_idx;
        this->call(0x2ad624u, 0x2ad629u, logic::hs_return_target,
                   [&](State &st) { dispatch_child(st, logic::hs_return_target, 0x2ad624u, false); });
        finish_common();
    }

    void finish_common() {
        this->gp[esi] = this->pop(0x2ad629u);
        this->ret(0x2ad62au, 12u);
        this->publish(0x2ad62au);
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
        case control_flags_read:
            gp[eax] = v;
            break;
        case eval_flag_arg:
        case unit_datum_arg_read:
        case object_ptr_read:
            gp[ecx] = v;
            break;
        case thread_index_arg:
            gp[esi] = v;
            break;
        case objects_array_ptr:
        case objects_data_ptr:
            gp[edx] = v;
            break;
        case enabled_arg_read:
            set_low_byte(gp[edx], v);
            break;
        default:
            break;
        }
    }

    void stored(Access, std::uint32_t, std::uint32_t) {}

    void run() {
        Memory<Adapter> memory{*this};
        const auto outcome = logic::workshop_unit_impervious::run(memory, *this);
        this->reached(unsigned(outcome));
    }
};

template<class State, class Reference, class Dispatch>
bool bridge(State &s, Reference reference, Dispatch dispatch_child) {
    return run_owner(s, 0x2ad5b0u, 0x2ad62au, reference_mode(), verify_mode(), coverage(), summary(), reference,
        [&](State &v, std::uint32_t *c, Trace<State> *t) { return Adapter<State, Dispatch>(v, c, t, dispatch_child); });
}
} // namespace halo2::native_workshop_unit_impervious_detail
