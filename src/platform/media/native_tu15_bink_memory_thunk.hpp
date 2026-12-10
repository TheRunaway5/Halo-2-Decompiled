#pragma once
// Boundary adapter for Bink memory callback thunk, 3EC900
// (native_tu15_bink_memory_thunk_systems.hpp).
// ABI: tail-jumps directly to run_377460.
// HALO2_REFERENCE_BINK_MEMORY_THUNK=1 restores the translated body.
// HALO2_VERIFY_BINK_MEMORY_THUNK=1 records the native run and replays
// the unmodified translated body against it.
#include "gameplay/native_tu15_small_queries_common.hpp"
#include "platform/media/native_tu15_bink_memory_thunk_systems.hpp"

namespace halo2::native_bink_memory_thunk_detail {
using native_object_tick_detail::Trace;
using namespace native_object_tick_detail::boundary;
using native_small_queries_detail::flag;
using native_small_queries_detail::VerifySummary;
using native_small_queries_detail::run_owner;
namespace logic = halo2::native_bink_memory_thunk;
using Access = logic::bink_memory_thunk::Access;
using Outcome = logic::bink_memory_thunk::Outcome;

inline bool reference_mode() { static const bool v = flag("HALO2_REFERENCE_BINK_MEMORY_THUNK"); return v; }
inline bool verify_mode() { static const bool v = flag("HALO2_VERIFY_BINK_MEMORY_THUNK"); return v; }
enum Branch : unsigned { forwarded, branch_count };
static_assert(unsigned(Outcome::forwarded) == Branch::forwarded);
inline std::atomic<std::uint64_t> &coverage() { static std::atomic<std::uint64_t> v{0}; return v; }
inline VerifySummary &summary() { static VerifySummary v{"Bink memory thunk"}; return v; }

template<class State, class TargetChild> struct Adapter : Port<State> {
    TargetChild &target_child;
    Adapter(State &s, std::uint32_t *c, Trace<State> *t, TargetChild &tc)
        : Port<State>(s, c, t, {}), target_child(tc) {}

    std::uint32_t instruction(Access, std::uint32_t) const { return 0x3ec900u; }

    void tail_call_handlers() {
        this->reached(Branch::forwarded);
        this->at(0x3ec900u);
        this->enter(logic::bink_handlers_target, target_child);
    }

    void loaded(Access, std::uint32_t, std::uint32_t) {}
    void stored(Access, std::uint32_t, std::uint32_t) {}

    void run() {
        Memory<Adapter> memory{*this};
        (void)logic::bink_memory_thunk::run(memory, *this);
    }
};

template<class State, class Reference, class TargetChild>
bool bridge(State &s, Reference reference, TargetChild target_child) {
    return run_owner(s, 0x3ec900u, 0x3ec900u, reference_mode(), verify_mode(), coverage(), summary(), reference,
        [&](State &v, std::uint32_t *c, Trace<State> *t) { return Adapter<State, TargetChild>(v, c, t, target_child); });
}
} // namespace halo2::native_bink_memory_thunk_detail
