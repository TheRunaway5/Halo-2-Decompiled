#pragma once
// Boundary adapter for campaign activation map subsystem disposal table walk (13A880).
// ABI: void -> walks subsystem dispose callbacks 0x44B850..0x44AEE4 (-0x24), sets [[0x4F3218]+2]=0xFFFF, RET 0.
#include "campaign/native_tu15_campaign_activation_dispose_map_subsystems_systems.hpp"
#include "gameplay/native_tu15_small_queries_common.hpp"
#include <cstdint>

namespace halo2::native_campaign_activation_dispose_map_subsystems_detail {
using native_object_tick_detail::Trace;
using namespace native_object_tick_detail::boundary;
using native_small_queries_detail::flag;
using native_small_queries_detail::VerifySummary;
using native_small_queries_detail::run_owner;
namespace logic = halo2::native_campaign_activation_dispose_map_subsystems;
using Outcome = logic::campaign_activation_dispose_map_subsystems::Outcome;

inline bool reference_mode() {
    static const bool v = flag("HALO2_REFERENCE_CAMPAIGN_ACTIVATION_DISPOSE_MAP_SUBSYSTEMS");
    return v;
}
inline bool verify_mode() {
    static const bool v = flag("HALO2_VERIFY_CAMPAIGN_ACTIVATION_DISPOSE_MAP_SUBSYSTEMS");
    return v;
}
enum Branch : unsigned {
    all_null_callbacks,
    invoked_callbacks,
    branch_count,
};
static_assert(unsigned(Outcome::branch_count) == Branch::branch_count);
inline std::atomic<std::uint64_t> &coverage() { static std::atomic<std::uint64_t> v{0}; return v; }
inline VerifySummary &summary() { static VerifySummary v{"Campaign activation dispose map subsystems"}; return v; }

template<class State, class Dispatch>
struct Adapter : Port<State> {
    Dispatch &dispatch_fn;
    Adapter(State &s, std::uint32_t *c, Trace<State> *t, Dispatch &d)
        : Port<State>(s, c, t, {}), dispatch_fn(d) {}

    Outcome dispose_map_subsystems() {
        auto &gp = this->gp;
        auto &flags = this->flags;
        this->push(0x13a880u, gp[esi]);
        gp[esi] = logic::globals::kSubsystemTableLastDisposeSlot;
        bool invoked = false;
        for (;;) {
            gp[eax] = this->read(0x13a886u, gp[esi], 4);
            flags.logic(gp[eax] & gp[eax], 4);
            if (!flags.zf) {
                invoked = true;
                const std::uint32_t target = gp[eax];
                this->call(0x13a88cu, 0x13a88eu, target,
                           [&](State &v) { dispatch_fn(v, target, 0x13a88cu); });
            }
            gp[esi] = flags.minus(gp[esi], logic::layout::kSubsystemEntryStride, 4);
            flags.minus(gp[esi], logic::globals::kSubsystemTableFirstDisposeSlot, 4);
            if (flags.sf != flags.of) break;
        }
        gp[eax] = this->read(0x13a899u, logic::globals::kMapRuntimeStatePtr, 4);
        this->store(0x13a89eu, gp[eax] + logic::layout::kMapLoadedSentinelOffset, 2, logic::layout::kInvalidMapSentinel);
        gp[esi] = this->pop(0x13a8a4u);
        this->ret(0x13a8a5u, 0u);
        this->publish(0x13a8a5u);
        return invoked ? Outcome::invoked_callbacks : Outcome::all_null_callbacks;
    }

    void run() {
        this->reached(unsigned(dispose_map_subsystems()));
    }
};

template<class State, class Reference, class Dispatch>
bool bridge(State &s, Reference reference, Dispatch dispatch_fn) {
    return run_owner(s, 0x13a880u, 0x13a8a5u, reference_mode(), verify_mode(), coverage(), summary(), reference,
        [&](State &v, std::uint32_t *c, Trace<State> *t) { return Adapter<State, Dispatch>(v, c, t, dispatch_fn); });
}
} // namespace halo2::native_campaign_activation_dispose_map_subsystems_detail
