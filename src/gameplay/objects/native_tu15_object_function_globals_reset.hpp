#pragma once
// Boundary adapter for object function globals reset, 10FA90
// (native_tu15_object_function_globals_reset_systems.hpp).
// ABI: void () -> RET 0.
// HALO2_REFERENCE_OBJECT_FUNCTION_GLOBALS_RESET=1 restores the translated body.
// HALO2_VERIFY_OBJECT_FUNCTION_GLOBALS_RESET=1 records the native run and replays
// the unmodified translated body against it.
#include "gameplay/objects/native_tu15_object_function_globals_reset_systems.hpp"
#include "gameplay/native_tu15_small_queries_common.hpp"

namespace halo2::native_object_function_globals_reset_detail {
using native_object_tick_detail::Trace;
using namespace native_object_tick_detail::boundary;
using native_small_queries_detail::flag;
using native_small_queries_detail::VerifySummary;
using native_small_queries_detail::run_owner;
namespace logic = halo2::native_object_function_globals_reset;
using Access = logic::object_function_globals_reset::Access;
using Outcome = logic::object_function_globals_reset::Outcome;

inline bool reference_mode() { static const bool v = flag("HALO2_REFERENCE_OBJECT_FUNCTION_GLOBALS_RESET"); return v; }
inline bool verify_mode() { static const bool v = flag("HALO2_VERIFY_OBJECT_FUNCTION_GLOBALS_RESET"); return v; }
enum Branch : unsigned { reset_complete, branch_count };
static_assert(unsigned(Outcome::reset_complete) + 1u == Branch::branch_count);
inline std::atomic<std::uint64_t> &coverage() { static std::atomic<std::uint64_t> v{0}; return v; }
inline VerifySummary &summary() { static VerifySummary v{"Object function globals reset"}; return v; }

template<class State> struct Adapter : Port<State> {
    std::uint32_t slot_index{};
    Adapter(State &s, std::uint32_t *c, Trace<State> *t) : Port<State>(s, c, t, {}) {}

    std::uint32_t instruction(Access a, std::uint32_t) const {
        if (a == Access::globals_ptr_read) return 0x10fa90u;
        if (a == Access::slot_handle_write) return 0x10fa98u + slot_index * 6u;
        return 0x10fb58u;
    }

    void set_slot_index(std::uint32_t i) { slot_index = i; }

    std::uint32_t set_invalid_sentinel() {
        this->gp[ecx] = this->flags.logic(this->gp[ecx] | logic::invalid_handle, 4);
        return this->gp[ecx];
    }

    void loaded(Access a, std::uint32_t, std::uint32_t value) {
        if (a == Access::globals_ptr_read) this->gp[eax] = value;
    }

    void finish() {
        this->ret(0x10fb5fu, 0u);
        this->publish(0x10fb5fu);
    }

    void stored(Access, std::uint32_t, std::uint32_t) {}

    void run() {
        Memory<Adapter> memory{*this};
        const auto outcome = logic::object_function_globals_reset::run(memory, *this);
        this->reached(unsigned(outcome));
    }
};

template<class State, class Reference>
bool bridge(State &s, Reference reference) {
    return run_owner(s, 0x10fa90u, 0x10fb5fu, reference_mode(), verify_mode(), coverage(), summary(), reference,
        [&](State &v, std::uint32_t *c, Trace<State> *t) { return Adapter<State>(v, c, t); });
}
} // namespace halo2::native_object_function_globals_reset_detail
