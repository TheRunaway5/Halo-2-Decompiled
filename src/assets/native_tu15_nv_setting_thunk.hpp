#pragma once
// Boundary adapter for ExQueryNonVolatileSetting import thunk, 2E101C
// (native_tu15_nv_setting_thunk_systems.hpp).
// ABI: indirect tail-jump via IAT slot 0x41B6F0.
// HALO2_REFERENCE_NV_SETTING_THUNK=1 restores the translated body.
// HALO2_VERIFY_NV_SETTING_THUNK=1 records the native run and replays
// the unmodified translated body against it.
#include "assets/native_tu15_nv_setting_thunk_systems.hpp"
#include "gameplay/native_tu15_small_queries_common.hpp"

namespace halo2::native_nv_setting_thunk_detail {
using native_object_tick_detail::Trace;
using namespace native_object_tick_detail::boundary;
using native_small_queries_detail::flag;
using native_small_queries_detail::VerifySummary;
using native_small_queries_detail::run_owner;
namespace logic = halo2::native_nv_setting_thunk;
using Access = logic::nv_setting_thunk::Access;
using Outcome = logic::nv_setting_thunk::Outcome;

inline bool reference_mode() { static const bool v = flag("HALO2_REFERENCE_NV_SETTING_THUNK"); return v; }
inline bool verify_mode() { static const bool v = flag("HALO2_VERIFY_NV_SETTING_THUNK"); return v; }
enum Branch : unsigned { forwarded, branch_count };
static_assert(unsigned(Outcome::forwarded) == Branch::forwarded);
inline std::atomic<std::uint64_t> &coverage() { static std::atomic<std::uint64_t> v{0}; return v; }
inline VerifySummary &summary() { static VerifySummary v{"NV setting thunk"}; return v; }

template<class State, class Dispatch> struct Adapter : Port<State> {
    Dispatch &dispatch_child;
    Adapter(State &s, std::uint32_t *c, Trace<State> *t, Dispatch &d)
        : Port<State>(s, c, t, {}), dispatch_child(d) {}

    std::uint32_t instruction(Access, std::uint32_t) const { return 0x2e101cu; }

    void tail_enter(std::uint32_t target) {
        this->reached(Branch::forwarded);
        this->at(0x2e101cu);
        this->enter(target, [&](State &st) { dispatch_child(st, target, 0x2e101cu, true); });
    }

    void loaded(Access, std::uint32_t, std::uint32_t) {}
    void stored(Access, std::uint32_t, std::uint32_t) {}

    void run() {
        Memory<Adapter> memory{*this};
        (void)logic::nv_setting_thunk::run(memory, *this);
    }
};

template<class State, class Reference, class Dispatch>
bool bridge(State &s, Reference reference, Dispatch dispatch_child) {
    return run_owner(s, 0x2e101cu, 0x2e101cu, reference_mode(), verify_mode(), coverage(), summary(), reference,
        [&](State &v, std::uint32_t *c, Trace<State> *t) {
            return Adapter<State, Dispatch>(v, c, t, dispatch_child);
        });
}
} // namespace halo2::native_nv_setting_thunk_detail
