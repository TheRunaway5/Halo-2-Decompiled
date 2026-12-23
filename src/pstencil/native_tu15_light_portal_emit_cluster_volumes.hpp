#pragma once
// Boundary adapter for portal cluster volume emit & link, 175D40
// (native_tu15_light_portal_emit_cluster_volumes_systems.hpp).
// ABI: custom register + stdcall (EDX=cluster_map, 7 stack args), RET 28.
// HALO2_REFERENCE_LIGHT_PORTAL_EMIT_CLUSTER_VOLUMES=1 restores the translated body.
// HALO2_VERIFY_LIGHT_PORTAL_EMIT_CLUSTER_VOLUMES=1 records the native run and replays
// the unmodified translated body against it.
#include "pstencil/native_tu15_light_portal_emit_cluster_volumes_systems.hpp"
#include "gameplay/native_tu15_small_queries_common.hpp"
#include <cstdint>

namespace halo2::native_light_portal_emit_cluster_volumes_detail {
using native_object_tick_detail::Trace;
using namespace native_object_tick_detail::boundary;
using native_small_queries_detail::flag;
using native_small_queries_detail::VerifySummary;
using native_small_queries_detail::run_owner;
namespace logic = halo2::native_light_portal_emit_cluster_volumes;
using Outcome = logic::light_portal_emit_cluster_volumes::Outcome;

inline bool reference_mode() {
    static const bool v = flag("HALO2_REFERENCE_LIGHT_PORTAL_EMIT_CLUSTER_VOLUMES");
    return v;
}
inline bool verify_mode() {
    static const bool v = flag("HALO2_VERIFY_LIGHT_PORTAL_EMIT_CLUSTER_VOLUMES");
    return v;
}
enum Branch : unsigned {
    cluster_table_full,
    volume_table_full,
    completed_existing_cluster,
    completed_new_cluster_with_emit,
    completed_with_merged_or_rejected,
    branch_count,
};
static_assert(unsigned(Outcome::completed_with_merged_or_rejected) + 1u == Branch::branch_count);
inline std::atomic<std::uint64_t> &coverage() { static std::atomic<std::uint64_t> v{0}; return v; }
inline VerifySummary &summary() { static VerifySummary v{"Light portal emit cluster volumes"}; return v; }

template<class State, class Route>
struct Adapter : Port<State> {
    static void set_low_word(std::uint32_t &reg, std::uint32_t v) { reg = (reg & 0xffff0000u) | (v & 0xffffu); }
    Route &route;
    std::uint32_t ret_pc = 0x175ee5u;

    Adapter(State &s, std::uint32_t *c, Trace<State> *t, Route &r)
        : Port<State>(s, c, t, {}), route(r) {}

    static std::uint32_t sign_extend16(std::uint32_t v) {
        return std::uint32_t(std::int32_t(std::int16_t(v & 0xffffu)));
    }

    // Returns -1 on cluster table full, 0 on existing cluster, 1 on newly allocated cluster
    int resolve_or_allocate_cluster() {
        auto &gp = this->gp;
        auto &flags = this->flags;
        this->push(0x175d40u, gp[ecx]);
        this->push(0x175d41u, gp[ebx]);
        this->push(0x175d42u, gp[esi]);
        gp[esi] = this->read(0x175d43u, 0x28u + gp[esp], 4);
        gp[ebx] = this->read(0x175d47u, gp[edx] + gp[esi] * 4u, 4);
        flags.minus(gp[ebx], 0xffffffffu, 4);
        this->push(0x175d4du, gp[edi]);
        if (!flags.zf) {
            gp[edi] = this->read(0x175d54u, 0x24u + gp[esp], 4);
            gp[eax] = flags.product(gp[ebx], logic::kClusterRecordStride);
            gp[ecx] = logic::kClusterRecordsOffset + gp[eax] + gp[edi];
            this->store(0x175d64u, 0xcu + gp[esp], 4, gp[ecx]);
            return 0;
        }
        gp[eax] = this->read(0x175e0du, 0x24u + gp[esp], 4);
        gp[ecx] = flags.logic(0u, 4);
        set_low_word(gp[ecx], this->read(0x175e13u, logic::kClusterCountOffset + gp[eax], 2));
        flags.minus(gp[ecx] & 0xffffu, logic::kMaxClusters, 2);
        if (flags.sf == flags.of) {
            gp[edi] = this->pop(0x175e6du);
            gp[esi] = this->pop(0x175e6eu);
            set_low_byte(gp[eax], flags.logic(0u, 1));
            gp[ebx] = this->pop(0x175e71u);
            gp[ecx] = this->pop(0x175e72u);
            ret_pc = 0x175e73u;
            return -1;
        }
        gp[ebx] = sign_extend16(gp[ecx]);
        gp[ecx] = flags.increment(gp[ecx], 4, false);
        this->store(0x175e25u, logic::kClusterCountOffset + gp[eax], 2, gp[ecx] & 0xffffu);
        this->store(0x175e2cu, logic::kSortedIndicesOffset + gp[eax] + gp[ebx] * 4u, 4, gp[ebx]);
        this->store(0x175e33u, gp[edx] + gp[esi] * 4u, 4, gp[ebx]);
        gp[edi] = this->read(0x175e36u, 0x24u + gp[esp], 4);
        gp[edx] = flags.product(gp[ebx], logic::kClusterRecordStride);
        gp[eax] = logic::kClusterRecordsOffset + gp[edx] + gp[eax];
        this->store(0x175e46u, gp[eax], 2, gp[esi] & 0xffffu);
        gp[ecx] = flags.logic(0u, 4);
        gp[edx] = 2u + gp[eax];
        this->store(0x175e4eu, gp[edx], 4, gp[ecx]);
        this->store(0x175e50u, 4u + gp[edx], 4, gp[ecx]);
        this->store(0x175e53u, 8u + gp[edx], 4, gp[ecx]);
        this->store(0x175e56u, 0xcu + gp[esp], 4, gp[eax]);
        gp[ecx] = flags.logic(gp[ecx] | 0xffffffffu, 4);
        gp[eax] = flags.plus(gp[eax], 0xeu, 4);
        this->store(0x175e60u, gp[eax], 4, gp[ecx]);
        this->store(0x175e62u, 4u + gp[eax], 4, gp[ecx]);
        this->store(0x175e65u, 8u + gp[eax], 4, gp[ecx]);
        return 1;
    }

    void begin_node_loop() {
        this->push(0x175d68u, this->gp[ebp]);
    }

    bool volume_table_at_capacity() {
        set_low_word(this->gp[ebp], this->read(0x175d70u, logic::kVolumeCountOffset + this->gp[edi], 2));
        this->flags.minus(this->gp[ebp] & 0xffffu, logic::kMaxVolumes, 2);
        return this->flags.sf == this->flags.of;
    }

    // Returns 1 = emitted, 0 = merged or rejected by 166c90
    int process_current_node() {
        auto &gp = this->gp;
        auto &flags = this->flags;
        gp[edx] = this->read(0x175d82u, 0x2cu + gp[esp], 4);
        gp[ecx] = this->read(0x175d86u, 0x1cu + gp[esp], 4);
        gp[eax] = flags.product(gp[edx], logic::kNodeStride);
        gp[esi] = 4u + gp[eax] + gp[ecx];
        flags.minus(this->read(0x175d93u, 0x28u + gp[esi], 4), 0xffffffffu, 4);
        if (!flags.zf) return 0;

        gp[ecx] = this->read(0x175d9du, 0x20u + gp[esp], 4);
        gp[eax] = sign_extend16(gp[ebp]);
        gp[eax] = flags.product(gp[eax], logic::kVolumeStride);
        gp[edx] = 1u + gp[ebp];
        this->store(0x175dadu, logic::kVolumeCountOffset + gp[edi], 2, gp[edx] & 0xffffu);
        gp[edx] = this->read(0x175db4u, gp[esi], 4);
        gp[edi] = logic::kVolumesOffset + gp[eax] + gp[edi];
        gp[eax] = flags.product(gp[edx], logic::kPortalRecStride);
        gp[eax] = flags.plus(gp[eax], gp[ecx], 4);
        this->push(0x175dc7u, gp[edx]);
        gp[ecx] = 0xcu + gp[esi];
        this->push(0x175dcbu, gp[eax]);
        this->call_routed(route, 0x175dccu, 0x175dd1u, logic::globals::kBuildFrustumVolumeTarget);
        flags.logic(gp[eax] & 0xffu, 1);
        int result = 0;
        if (!flags.zf) {
            this->store(0x175dd9u, 4u + gp[edi], 4, gp[ebx]);
            gp[ecx] = this->read(0x175ddcu, 0x24u + gp[esi], 4);
            this->store(0x175ddfu, 0x20u + gp[edi], 4, gp[ecx]);
            this->store(0x175de2u, 0xau + gp[esi], 2, gp[ebp] & 0xffffu);
            set_low_word(gp[esi], this->read(0x175de6u, 6u + gp[esi], 2));
            gp[edx] = flags.logic(gp[edx] | 0xffffffffu, 4);
            flags.minus(gp[esi] & 0xffffu, gp[edx] & 0xffffu, 2);
            if (!flags.zf) {
                gp[eax] = sign_extend16(gp[esi]);
                gp[ecx] = gp[eax] + gp[eax] * 8u;
                gp[eax] = this->read(0x175dfcu, logic::globals::kLightWorldState, 4);
                gp[eax] = this->read(0x175e01u, 0x60u + gp[eax], 4);
                gp[ecx] = this->read(0x175e04u, 4u + gp[eax] + gp[ecx] * 4u, 4);
                this->store(0x175e08u, 8u + gp[edi], 4, gp[ecx]);
            } else {
                this->store(0x175e76u, 8u + gp[edi], 4, gp[edx]);
            }
            gp[eax] = this->read(0x175e79u, 0x10u + gp[esp], 4);
            gp[ecx] = this->read(0x175e7du, 0x24u + gp[esp], 4);
            flags.minus(this->read(0x175e81u, 0xeu + gp[eax] + gp[ecx] * 2u, 2), gp[edx] & 0xffffu, 2);
            if (flags.zf) {
                this->store(0x175e88u, 0xeu + gp[eax] + gp[ecx] * 2u, 2, gp[ebp] & 0xffffu);
            }
            const std::uint32_t c = this->read(0x175e8du, 2u + gp[eax] + gp[ecx] * 2u, 2);
            this->store(0x175e8du, 2u + gp[eax] + gp[ecx] * 2u, 2, flags.increment(c, 2, false) & 0xffffu);
            result = 1;
        }
        gp[edi] = this->read(0x175e92u, 0x28u + gp[esp], 4);
        gp[edx] = this->read(0x175e96u, 0x2cu + gp[esp], 4);
        return result;
    }

    bool advance_bucket_chain() {
        auto &gp = this->gp;
        auto &flags = this->flags;
        gp[eax] = sign_extend16(this->read(0x175e9au, 0x30u + gp[esp], 2));
        gp[ecx] = this->read(0x175e9fu, 0x18u + gp[esp], 4);
        set_low_word(gp[eax], this->read(0x175ea3u, 0x40u + gp[ecx] + gp[eax] * 2u, 2));
        flags.minus(gp[eax] & 0xffffu, 0xffffu, 2);
        if (!flags.zf) {
            do {
                flags.minus(gp[eax] & 0xffffu, gp[edx] & 0xffffu, 2);
                if (flags.zf) break;
                gp[eax] = sign_extend16(gp[eax]);
                gp[eax] = sign_extend16(this->read(0x175eb8u, 0x440u + gp[ecx] + gp[eax] * 2u, 2));
                flags.minus(gp[eax] & 0xffffu, 0xffffu, 2);
            } while (!flags.zf);
        }
        gp[edx] = sign_extend16(gp[edx]);
        gp[eax] = sign_extend16(this->read(0x175ec9u, 0x440u + gp[ecx] + gp[edx] * 2u, 2));
        flags.minus(gp[eax], 0xffffffffu, 4);
        this->store(0x175ed4u, 0x2cu + gp[esp], 4, gp[eax]);
        return !flags.zf;
    }

    void finish_success() {
        auto &gp = this->gp;
        gp[ebp] = this->pop(0x175edeu);
        gp[edi] = this->pop(0x175edfu);
        gp[esi] = this->pop(0x175ee0u);
        set_low_byte(gp[eax], 1u);
        gp[ebx] = this->pop(0x175ee3u);
        gp[ecx] = this->pop(0x175ee4u);
        ret_pc = 0x175ee5u;
    }

    void finish_volume_full() {
        auto &gp = this->gp;
        gp[ebp] = this->pop(0x175ee8u);
        gp[edi] = this->pop(0x175ee9u);
        gp[esi] = this->pop(0x175eeau);
        set_low_byte(gp[eax], this->flags.logic(0u, 1));
        gp[ebx] = this->pop(0x175eedu);
        gp[ecx] = this->pop(0x175eeeu);
        ret_pc = 0x175eefu;
    }

    void run() {
        const auto outcome = logic::light_portal_emit_cluster_volumes::emit(*this);
        this->reached(unsigned(outcome));
        this->ret(ret_pc, 28u);
        this->publish(ret_pc);
    }
};

template<class State, class Reference, class Route>
inline bool bridge(State &s, Reference &&reference, Route &&route) {
    return run_owner(
        s, 0x175d40u, 0x175eefu, reference_mode(), verify_mode(), coverage(), summary(),
        std::forward<Reference>(reference),
        [&](State &v, std::uint32_t *c, Trace<State> *t) {
            return Adapter<State, std::decay_t<Route>>{v, c, t, route};
        });
}
} // namespace halo2::native_light_portal_emit_cluster_volumes_detail
