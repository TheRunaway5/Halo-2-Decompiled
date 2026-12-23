#pragma once
// Boundary adapter for campaign camera cluster PVS activation (3F440).
// ABI: custom(eax=cluster_index), RET 0.
#include "campaign/native_tu15_campaign_camera_activate_cluster_pvs_systems.hpp"
#include "gameplay/native_tu15_small_queries_common.hpp"
#include <bit>
#include <cstdint>

namespace halo2::native_campaign_camera_activate_cluster_pvs_detail {
using native_object_tick_detail::Trace;
using namespace native_object_tick_detail::boundary;
using native_small_queries_detail::flag;
using native_small_queries_detail::VerifySummary;
using native_small_queries_detail::run_owner;
namespace logic = halo2::native_campaign_camera_activate_cluster_pvs;
using Outcome = logic::campaign_camera_activate_cluster_pvs::Outcome;

inline bool reference_mode() {
    static const bool v = flag("HALO2_REFERENCE_CAMPAIGN_CAMERA_ACTIVATE_CLUSTER_PVS");
    return v;
}
inline bool verify_mode() {
    static const bool v = flag("HALO2_VERIFY_CAMPAIGN_CAMERA_ACTIVATE_CLUSTER_PVS");
    return v;
}
enum Branch : unsigned {
    invalid_cluster,
    seed_only_empty_bsp,
    activated_none_in_pvs,
    activated_pvs_clusters,
    branch_count,
};
static_assert(unsigned(Outcome::activated_pvs_clusters) + 1u == Branch::branch_count);
inline std::atomic<std::uint64_t> &coverage() { static std::atomic<std::uint64_t> v{0}; return v; }
inline VerifySummary &summary() { static VerifySummary v{"Campaign camera activate cluster pvs"}; return v; }

template<class State, class Dispatch>
struct Adapter : Port<State> {
    Dispatch &dispatch_fn;
    Adapter(State &s, std::uint32_t *c, Trace<State> *t, Dispatch &d)
        : Port<State>(s, c, t, {}), dispatch_fn(d) {}

    static std::uint32_t sign_ext16(std::uint32_t v) {
        return std::uint32_t(std::int32_t(std::bit_cast<std::int16_t>(std::uint16_t(v))));
    }

    Outcome activate_cluster_pvs() {
        auto &gp = this->gp;
        auto &flags = this->flags;

        this->push(0x3f440u, gp[ecx]);
        flags.minus(gp[eax], logic::layout::kInvalidCluster, 4);
        if (flags.zf) {
            gp[ecx] = this->pop(0x3f4e4u);
            this->ret(0x3f4e5u, 0u);
            this->publish(0x3f4e5u);
            return Outcome::invalid_cluster;
        }

        this->push(0x3f44au, gp[ebx]);
        this->push(0x3f44bu, gp[esi]);
        gp[esi] = this->read(0x3f44cu, logic::globals::kStructureBspPtr, 4);
        gp[ecx] = this->read(0x3f452u, gp[esi] + logic::layout::kBspClusterCountOffset, 4);
        gp[edx] = sign_ext16(gp[eax]);
        gp[eax] = flags.product(gp[eax], logic::layout::kClusterStride);
        gp[ecx] = flags.plus(gp[ecx], 0x1fu, 4);
        gp[ecx] = flags.right(gp[ecx], 5u, 4, true);
        gp[ecx] = flags.product(gp[ecx], gp[edx]);
        gp[edx] = this->read(0x3f46au, gp[esi] + logic::layout::kBspPvsPtrOffset, 4);
        gp[ecx] = gp[edx] + gp[ecx] * 4u;
        gp[edx] = this->read(0x3f470u, gp[esi] + logic::layout::kBspClustersPtrOffset, 4);
        this->push(0x3f476u, gp[edi]);
        gp[eax] = gp[eax] + gp[edx] + logic::layout::kClusterActivationOffset;
        this->push(0x3f47eu, gp[eax]);
        gp[edi] = flags.logic(gp[edi] ^ gp[edi], 4);
        this->store(0x3f481u, gp[esp] + 0x10u, 4, gp[ecx]);
        this->call(0x3f485u, 0x3f48au, logic::kActivateClusterTarget,
                   [&](auto &v) { dispatch_fn(v, logic::kActivateClusterTarget, 0x3f485u); });

        gp[eax] = this->read(0x3f48au, gp[esi] + logic::layout::kBspClusterCountOffset, 4);
        gp[ebx] = flags.logic(gp[ebx] ^ gp[ebx], 4);
        flags.logic(gp[eax] & gp[eax], 4);
        if (flags.zf || (flags.sf != flags.of)) {
            gp[edi] = this->pop(0x3f4e1u);
            gp[esi] = this->pop(0x3f4e2u);
            gp[ebx] = this->pop(0x3f4e3u);
            gp[ecx] = this->pop(0x3f4e4u);
            this->ret(0x3f4e5u, 0u);
            this->publish(0x3f4e5u);
            return Outcome::seed_only_empty_bsp;
        }

        this->push(0x3f496u, gp[ebp]);
        gp[ebp] = flags.logic(gp[ebp] ^ gp[ebp], 4);
        bool activated_any = false;
        for (;;) {
            gp[ecx] = gp[ebx];
            gp[ecx] = flags.logic(gp[ecx] & 0x1fu, 4);
            gp[edx] = 1u;
            gp[edx] = flags.shift(gp[edx], gp[ecx] & 0xffu, 4);
            gp[ecx] = this->read(0x3f4acu, gp[esp] + 0x10u, 4);
            gp[eax] = gp[ebx];
            gp[eax] = flags.right(gp[eax], 5u, 4, true);
            flags.logic(this->read(0x3f4b5u, gp[ecx] + gp[eax] * 4u, 4) & gp[edx], 4);
            if (!flags.zf) {
                activated_any = true;
                gp[edx] = this->read(0x3f4bau, gp[esi] + logic::layout::kBspClustersPtrOffset, 4);
                gp[eax] = gp[edx] + gp[ebp] + logic::layout::kClusterActivationOffset;
                this->push(0x3f4c7u, gp[eax]);
                gp[edi] = flags.logic(gp[edi] ^ gp[edi], 4);
                this->call(0x3f4cau, 0x3f4cfu, logic::kActivateClusterTarget,
                           [&](auto &v) { dispatch_fn(v, logic::kActivateClusterTarget, 0x3f4cau); });
            }
            gp[eax] = this->read(0x3f4cfu, gp[esi] + logic::layout::kBspClusterCountOffset, 4);
            gp[ebx] = flags.increment(gp[ebx], 4, false);
            gp[ebp] = flags.plus(gp[ebp], logic::layout::kClusterStride, 4);
            flags.minus(gp[ebx], gp[eax], 4);
            if (flags.sf == flags.of) break;
        }

        gp[ebp] = this->pop(0x3f4e0u);
        gp[edi] = this->pop(0x3f4e1u);
        gp[esi] = this->pop(0x3f4e2u);
        gp[ebx] = this->pop(0x3f4e3u);
        gp[ecx] = this->pop(0x3f4e4u);
        this->ret(0x3f4e5u, 0u);
        this->publish(0x3f4e5u);
        return activated_any ? Outcome::activated_pvs_clusters : Outcome::activated_none_in_pvs;
    }
    void run() { this->reached(unsigned(activate_cluster_pvs())); }
};

template<class State, class Reference, class Dispatch>
bool bridge(State &s, Reference &&reference, Dispatch &&dispatch) {
    return run_owner(
        s, 0x3f440u, 0x3f4e5u, reference_mode(), verify_mode(), coverage(), summary(),
        std::forward<Reference>(reference),
        [&](State &v, std::uint32_t *c, Trace<State> *t) { return Adapter<State, Dispatch>{v, c, t, dispatch}; });
}
} // namespace halo2::native_campaign_camera_activate_cluster_pvs_detail
