#pragma once
// Boundary adapter for campaign cinematic camera object lookup (16F110).
// ABI: custom() -> eax=object_handle or -1, RET 0.
#include "campaign/native_tu15_campaign_camera_get_cinematic_camera_object_systems.hpp"
#include "gameplay/native_tu15_small_queries_common.hpp"
#include <cstdint>

namespace halo2::native_campaign_camera_get_cinematic_camera_object_detail {
using native_object_tick_detail::Trace;
using namespace native_object_tick_detail::boundary;
using native_small_queries_detail::flag;
using native_small_queries_detail::VerifySummary;
using native_small_queries_detail::run_owner;
namespace logic = halo2::native_campaign_camera_get_cinematic_camera_object;
using Outcome = logic::campaign_camera_get_cinematic_camera_object::Outcome;

inline bool reference_mode() {
    static const bool v = flag("HALO2_REFERENCE_CAMPAIGN_CAMERA_GET_CINEMATIC_CAMERA_OBJECT");
    return v;
}
inline bool verify_mode() {
    static const bool v = flag("HALO2_VERIFY_CAMPAIGN_CAMERA_GET_CINEMATIC_CAMERA_OBJECT");
    return v;
}
enum Branch : unsigned {
    camera_inactive,
    non_object_mode,
    object_missing,
    object_resolved,
    branch_count,
};
static_assert(unsigned(Outcome::object_resolved) + 1u == Branch::branch_count);
inline std::atomic<std::uint64_t> &coverage() { static std::atomic<std::uint64_t> v{0}; return v; }
inline VerifySummary &summary() { static VerifySummary v{"Campaign camera get cinematic camera object"}; return v; }

template<class State, class Dispatch>
struct Adapter : Port<State> {
    Dispatch &dispatch_fn;
    Adapter(State &s, std::uint32_t *c, Trace<State> *t, Dispatch &d)
        : Port<State>(s, c, t, {}), dispatch_fn(d) {}

    Outcome get_cinematic_camera_object() {
        auto &gp = this->gp;
        auto &flags = this->flags;

        gp[eax] = this->read(0x16f110u, logic::globals::kScriptedCameraGlobalsPtr, 4);
        set_low_byte(gp[ecx], this->read(0x16f115u, gp[eax] + logic::layout::kEnabledByteOffset, 1));
        this->push(0x16f117u, gp[edi]);
        gp[edi] = flags.logic(gp[edi] | logic::layout::kInvalidHandle, 4);
        flags.logic((gp[ecx] & 0xffu) & (gp[ecx] & 0xffu), 1);
        if (flags.zf) {
            gp[eax] = gp[edi];
            gp[edi] = this->pop(0x16f13eu);
            this->ret(0x16f13fu, 0u);
            this->publish(0x16f13fu);
            return Outcome::camera_inactive;
        }

        flags.minus(this->read(0x16f11fu, gp[eax] + logic::layout::kModeWordOffset, 2),
                    logic::layout::kObjectCameraMode, 2);
        if (!flags.zf) {
            gp[eax] = gp[edi];
            gp[edi] = this->pop(0x16f13eu);
            this->ret(0x16f13fu, 0u);
            this->publish(0x16f13fu);
            return Outcome::non_object_mode;
        }

        this->push(0x16f126u, gp[esi]);
        gp[esi] = this->read(0x16f127u, gp[eax] + logic::layout::kAttachedObjectHandleOffset, 4);
        this->push(0x16f12au, logic::layout::kObjectLookupTypeMask);
        gp[eax] = gp[esi];
        this->call(0x16f12eu, 0x16f133u, logic::kObjectTryAndGetTarget,
                   [&](auto &v) { dispatch_fn(v, logic::kObjectTryAndGetTarget, 0x16f12eu); });
        flags.logic(gp[eax] & gp[eax], 4);
        if (flags.zf) {
            gp[esi] = this->pop(0x16f140u);
            gp[eax] = gp[edi];
            gp[edi] = this->pop(0x16f143u);
            this->ret(0x16f144u, 0u);
            this->publish(0x16f144u);
            return Outcome::object_missing;
        }

        gp[eax] = gp[esi];
        gp[esi] = this->pop(0x16f139u);
        gp[edi] = this->pop(0x16f13au);
        this->ret(0x16f13bu, 0u);
        this->publish(0x16f13bu);
        return Outcome::object_resolved;
    }
    void run() { this->reached(unsigned(get_cinematic_camera_object())); }
};

template<class State, class Reference, class Dispatch>
bool bridge(State &s, Reference &&reference, Dispatch &&dispatch) {
    return run_owner(
        s, 0x16f110u, 0x16f144u, reference_mode(), verify_mode(), coverage(), summary(),
        std::forward<Reference>(reference),
        [&](State &v, std::uint32_t *c, Trace<State> *t) { return Adapter<State, Dispatch>{v, c, t, dispatch}; });
}
} // namespace halo2::native_campaign_camera_get_cinematic_camera_object_detail
