#pragma once
// Boundary adapter for object function override clear, 10FD50
// (native_tu15_object_function_override_clear_systems.hpp).
// ABI: EDI = object_handle, ESI = func_name -> RET 0.
// HALO2_REFERENCE_OBJECT_FUNCTION_OVERRIDE_CLEAR=1 restores the translated body.
// HALO2_VERIFY_OBJECT_FUNCTION_OVERRIDE_CLEAR=1 records the native run and replays
// the unmodified translated body against it.
#include "gameplay/objects/native_tu15_object_function_override_clear_systems.hpp"
#include "gameplay/native_tu15_small_queries_common.hpp"

namespace halo2::native_object_function_override_clear_detail {
using native_object_tick_detail::Trace;
using namespace native_object_tick_detail::boundary;
using native_small_queries_detail::flag;
using native_small_queries_detail::VerifySummary;
using native_small_queries_detail::run_owner;
namespace logic = halo2::native_object_function_override_clear;
using Access = logic::object_function_override_clear::Access;
using Outcome = logic::object_function_override_clear::Outcome;

inline bool reference_mode() { static const bool v = flag("HALO2_REFERENCE_OBJECT_FUNCTION_OVERRIDE_CLEAR"); return v; }
inline bool verify_mode() { static const bool v = flag("HALO2_VERIFY_OBJECT_FUNCTION_OVERRIDE_CLEAR"); return v; }
enum Branch : unsigned {
    invalid_object_handle,
    zero_function_name,
    invalid_function_name,
    cleared_none,
    cleared_some,
    branch_count,
};
static_assert(unsigned(Outcome::cleared_some) + 1u == Branch::branch_count);
inline std::atomic<std::uint64_t> &coverage() { static std::atomic<std::uint64_t> v{0}; return v; }
inline VerifySummary &summary() { static VerifySummary v{"Object function override clear"}; return v; }

inline constexpr std::uint32_t sites[]{
    0x10fd5eu, // globals_ptr_read
    0x10fd70u, // slot_handle_read
    0x10fd74u, // slot_func_name_read
    0x10fd78u, // slot_handle_clear_write
};
static_assert(sizeof(sites) / sizeof(sites[0]) == unsigned(Access::slot_handle_clear_write) + 1u);

template<class State> struct Adapter : Port<State> {
    Adapter(State &s, std::uint32_t *c, Trace<State> *t) : Port<State>(s, c, t, {}) {}

    std::uint32_t instruction(Access a, std::uint32_t) const { return sites[unsigned(a)]; }

    bool is_invalid_object_handle() {
        this->flags.minus(this->gp[edi], logic::invalid_handle, 4);
        return this->flags.zf;
    }

    bool is_zero_func_name() {
        this->flags.logic(this->gp[esi] & this->gp[esi], 4);
        return this->flags.zf;
    }

    bool is_invalid_func_name() {
        this->flags.minus(this->gp[esi], logic::invalid_handle, 4);
        return this->flags.zf;
    }

    void init_scan(std::uint32_t handle_ptr, std::uint32_t remaining) {
        this->gp[eax] = handle_ptr;
        this->gp[edx] = remaining;
    }

    bool handle_matches(std::uint32_t slot_handle) {
        this->flags.minus(slot_handle, this->gp[edi], 4);
        return this->flags.zf;
    }

    bool name_matches(std::uint32_t slot_name) {
        this->flags.minus(slot_name, this->gp[esi], 4);
        return this->flags.zf;
    }

    bool advance_scan(std::uint32_t &handle_ptr, std::uint32_t &entry_ptr, std::uint32_t &remaining) {
        handle_ptr = this->flags.plus(handle_ptr, 4u, 4);
        this->gp[eax] = handle_ptr;
        entry_ptr = this->flags.plus(entry_ptr, logic::entry_stride, 4);
        this->gp[ecx] = entry_ptr;
        remaining = this->flags.increment(remaining, 4, true);
        this->gp[edx] = remaining;
        return !this->flags.zf;
    }

    void loaded(Access a, std::uint32_t, std::uint32_t value) {
        if (a == Access::globals_ptr_read) this->gp[ecx] = value;
    }

    void finish() {
        this->ret(0x10fd87u, 0u);
        this->publish(0x10fd87u);
    }

    void stored(Access, std::uint32_t, std::uint32_t) {}

    void run() {
        Memory<Adapter> memory{*this};
        const auto outcome = logic::object_function_override_clear::run(memory, *this);
        this->reached(unsigned(outcome));
    }
};

template<class State, class Reference>
bool bridge(State &s, Reference reference) {
    return run_owner(s, 0x10fd50u, 0x10fd87u, reference_mode(), verify_mode(), coverage(), summary(), reference,
        [&](State &v, std::uint32_t *c, Trace<State> *t) { return Adapter<State>(v, c, t); });
}
} // namespace halo2::native_object_function_override_clear_detail
