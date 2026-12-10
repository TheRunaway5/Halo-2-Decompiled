#pragma once
// Boundary adapter for object function globals dispose, 10FA80
// (native_tu15_object_function_globals_dispose_systems.hpp).
// ABI: void () -> RET 0.
// HALO2_REFERENCE_OBJECT_FUNCTION_GLOBALS_DISPOSE=1 restores the translated body.
// HALO2_VERIFY_OBJECT_FUNCTION_GLOBALS_DISPOSE=1 records the native run and replays
// the unmodified translated body against it.
#include "gameplay/objects/native_tu15_object_function_globals_dispose_systems.hpp"
#include "gameplay/native_tu15_small_queries_common.hpp"

namespace halo2::native_object_function_globals_dispose_detail {
using native_object_tick_detail::Trace;
using namespace native_object_tick_detail::boundary;
using native_small_queries_detail::flag;
using native_small_queries_detail::VerifySummary;
using native_small_queries_detail::run_owner;
namespace logic = halo2::native_object_function_globals_dispose;
using Access = logic::object_function_globals_dispose::Access;
using Outcome = logic::object_function_globals_dispose::Outcome;

inline bool reference_mode() { static const bool v = flag("HALO2_REFERENCE_OBJECT_FUNCTION_GLOBALS_DISPOSE"); return v; }
inline bool verify_mode() { static const bool v = flag("HALO2_VERIFY_OBJECT_FUNCTION_GLOBALS_DISPOSE"); return v; }
enum Branch : unsigned { disposed, branch_count };
static_assert(unsigned(Outcome::disposed) + 1u == Branch::branch_count);
inline std::atomic<std::uint64_t> &coverage() { static std::atomic<std::uint64_t> v{0}; return v; }
inline VerifySummary &summary() { static VerifySummary v{"Object function globals dispose"}; return v; }

template<class State> struct Adapter : Port<State> {
    Adapter(State &s, std::uint32_t *c, Trace<State> *t) : Port<State>(s, c, t, {}) {}

    std::uint32_t instruction(Access, std::uint32_t) const { return 0x10fa80u; }

    void finish() {
        this->ret(0x10fa8au, 0u);
        this->publish(0x10fa8au);
    }

    void loaded(Access, std::uint32_t, std::uint32_t) {}
    void stored(Access, std::uint32_t, std::uint32_t) {}

    void run() {
        Memory<Adapter> memory{*this};
        const auto outcome = logic::object_function_globals_dispose::run(memory, *this);
        this->reached(unsigned(outcome));
    }
};

template<class State, class Reference>
bool bridge(State &s, Reference reference) {
    return run_owner(s, 0x10fa80u, 0x10fa8au, reference_mode(), verify_mode(), coverage(), summary(), reference,
        [&](State &v, std::uint32_t *c, Trace<State> *t) { return Adapter<State>(v, c, t); });
}
} // namespace halo2::native_object_function_globals_dispose_detail
