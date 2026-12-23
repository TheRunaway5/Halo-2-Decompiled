#pragma once
// Boundary adapter for campaign camera object transform block copy (16F550).
// ABI: custom(eax=dst_transform_ptr, ecx=object_handle), RET 0.
#include "campaign/native_tu15_campaign_camera_copy_object_camera_block_systems.hpp"
#include "gameplay/native_tu15_small_queries_common.hpp"
#include <bit>
#include <cstdint>

namespace halo2::native_campaign_camera_copy_object_camera_block_detail {
using native_object_tick_detail::Trace;
using namespace native_object_tick_detail::boundary;
using native_small_queries_detail::flag;
using native_small_queries_detail::VerifySummary;
using native_small_queries_detail::run_owner;
namespace logic = halo2::native_campaign_camera_copy_object_camera_block;
using Outcome = logic::campaign_camera_copy_object_camera_block::Outcome;

inline bool reference_mode() {
    static const bool v = flag("HALO2_REFERENCE_CAMPAIGN_CAMERA_COPY_OBJECT_CAMERA_BLOCK");
    return v;
}
inline bool verify_mode() {
    static const bool v = flag("HALO2_VERIFY_CAMPAIGN_CAMERA_COPY_OBJECT_CAMERA_BLOCK");
    return v;
}
enum Branch : unsigned {
    copied_object_transform,
    copied_fallback_identity,
    branch_count,
};
static_assert(unsigned(Outcome::copied_fallback_identity) + 1u == Branch::branch_count);
inline std::atomic<std::uint64_t> &coverage() { static std::atomic<std::uint64_t> v{0}; return v; }
inline VerifySummary &summary() { static VerifySummary v{"Campaign camera copy object camera block"}; return v; }

template<class State, class Dispatch>
struct Adapter : Port<State> {
    Dispatch &dispatch_fn;
    Adapter(State &s, std::uint32_t *c, Trace<State> *t, Dispatch &d)
        : Port<State>(s, c, t, {}), dispatch_fn(d) {}

    static std::uint32_t sign_ext16(std::uint32_t v) {
        return std::uint32_t(std::int32_t(std::bit_cast<std::int16_t>(std::uint16_t(v))));
    }

    void rep_movsd(std::uint32_t site) {
        auto &gp = this->gp;
        while (gp[ecx]) {
            const std::uint32_t x = this->read(site, gp[esi], 4);
            this->store(site, gp[edi], 4, x);
            const std::uint32_t delta = (this->s.other_flags & 1024u) ? 0xfffffffcu : 4u;
            gp[esi] += delta;
            gp[edi] += delta;
            --gp[ecx];
        }
    }

    Outcome copy_object_camera_block() {
        auto &gp = this->gp;
        auto &flags = this->flags;

        this->push(0x16f550u, gp[esi]);
        this->push(0x16f551u, gp[edi]);
        gp[esi] = gp[ecx];
        gp[edi] = gp[eax];
        this->push(0x16f556u, logic::layout::kAllObjectTypesMask);
        gp[eax] = gp[esi];
        this->call(0x16f55au, 0x16f55fu, logic::kObjectTryAndGetTarget,
                   [&](auto &v) { dispatch_fn(v, logic::kObjectTryAndGetTarget, 0x16f55au); });
        flags.logic(gp[eax] & gp[eax], 4);
        if (flags.zf) {
            gp[esi] = this->read(0x16f58cu, logic::globals::kIdentityTransformPtr, 4);
            gp[ecx] = logic::layout::kTransformDwordCount;
            rep_movsd(0x16f597u);
            gp[edi] = this->pop(0x16f599u);
            gp[esi] = this->pop(0x16f59au);
            this->ret(0x16f59bu, 0u);
            this->publish(0x16f59bu);
            return Outcome::copied_fallback_identity;
        }

        gp[ecx] = this->read(0x16f563u, logic::globals::kObjectHeaderTablePtr, 4);
        gp[edx] = this->read(0x16f569u, gp[ecx] + logic::layout::kObjectTableDataPtrOffset, 4);
        gp[esi] = flags.logic(gp[esi] & 0xffffu, 4);
        gp[eax] = gp[esi] + gp[esi] * 2u;
        gp[eax] = this->read(0x16f575u, gp[edx] + gp[eax] * 4u + logic::layout::kObjectHeaderDataPtrOffset, 4);
        gp[esi] = sign_ext16(this->read(0x16f579u, gp[eax] + logic::layout::kObjectNodeMatricesOffsetField, 2));
        gp[esi] = flags.plus(gp[esi], gp[eax], 4);
        gp[ecx] = logic::layout::kTransformDwordCount;
        rep_movsd(0x16f587u);
        gp[edi] = this->pop(0x16f589u);
        gp[esi] = this->pop(0x16f58au);
        this->ret(0x16f58bu, 0u);
        this->publish(0x16f58bu);
        return Outcome::copied_object_transform;
    }
    void run() { this->reached(unsigned(copy_object_camera_block())); }
};

template<class State, class Reference, class Dispatch>
bool bridge(State &s, Reference &&reference, Dispatch &&dispatch) {
    return run_owner(
        s, 0x16f550u, 0x16f59bu, reference_mode(), verify_mode(), coverage(), summary(),
        std::forward<Reference>(reference),
        [&](State &v, std::uint32_t *c, Trace<State> *t) { return Adapter<State, Dispatch>{v, c, t, dispatch}; });
}
} // namespace halo2::native_campaign_camera_copy_object_camera_block_detail
