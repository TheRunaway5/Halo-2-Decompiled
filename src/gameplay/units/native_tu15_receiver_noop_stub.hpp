#pragma once
// Boundary adapter for receiver request no-op stub, 8FDB0
// (native_tu15_receiver_noop_stub_systems.hpp).
// ABI: stdcall 2 stack args (RET 8), no side effects.
// HALO2_REFERENCE_RECEIVER_NOOP_STUB=1 restores the translated body.
// HALO2_VERIFY_RECEIVER_NOOP_STUB=1 records the native run and replays the
// unmodified translated body against it.
#include "gameplay/units/native_tu15_receiver_noop_stub_systems.hpp"
#include "gameplay/native_tu15_small_queries_common.hpp"

namespace halo2::native_receiver_noop_stub_detail {
using native_object_tick_detail::Trace;
using namespace native_object_tick_detail::boundary;
using native_small_queries_detail::flag;
using native_small_queries_detail::VerifySummary;
using native_small_queries_detail::run_owner;
namespace logic = halo2::native_receiver_noop_stub;
using Outcome = logic::receiver_noop_stub::Outcome;

inline bool reference_mode() { static const bool v = flag("HALO2_REFERENCE_RECEIVER_NOOP_STUB"); return v; }
inline bool verify_mode() { static const bool v = flag("HALO2_VERIFY_RECEIVER_NOOP_STUB"); return v; }
enum Branch : unsigned { returned, branch_count };
static_assert(unsigned(Outcome::returned) == Branch::returned);
inline std::atomic<std::uint64_t> &coverage() { static std::atomic<std::uint64_t> v{0}; return v; }
inline VerifySummary &summary() { static VerifySummary v{"Receiver noop stub"}; return v; }

template<class State> struct Adapter : Port<State> {
    Adapter(State &s, std::uint32_t *c, Trace<State> *t) : Port<State>(s, c, t, {}) {}

    void return_stub(std::uint32_t cleanup_bytes) {
        this->ret(0x8fdb0u, cleanup_bytes);
        this->publish(0x8fdb0u);
    }

    void run() {
        const auto outcome = logic::receiver_noop_stub::run(*this);
        this->reached(unsigned(outcome));
    }
};

template<class State, class Reference> bool bridge(State &s, Reference reference) {
    return run_owner(s, 0x8fdb0u, 0x8fdb0u, reference_mode(), verify_mode(), coverage(), summary(), reference,
        [&](State &v, std::uint32_t *c, Trace<State> *t) { return Adapter<State>(v, c, t); });
}
} // namespace halo2::native_receiver_noop_stub_detail
