#pragma once
// Boundary adapter for portal cluster visibility pair merge, 135410
// (native_tu15_light_portal_merge_cluster_pairs_systems.hpp).
// ABI: custom register + stdcall (EBX=set A, [ESP+4]=out ctx, [ESP+8]=set B), RET 8.
// HALO2_REFERENCE_LIGHT_PORTAL_MERGE_CLUSTER_PAIRS=1 restores the translated body.
// HALO2_VERIFY_LIGHT_PORTAL_MERGE_CLUSTER_PAIRS=1 records the native run and replays
// the unmodified translated body against it.
#include "pstencil/native_tu15_light_portal_merge_cluster_pairs_systems.hpp"
#include "gameplay/native_tu15_small_queries_common.hpp"
#include <cstdint>

namespace halo2::native_light_portal_merge_cluster_pairs_detail {
using native_object_tick_detail::Trace;
using namespace native_object_tick_detail::boundary;
using native_small_queries_detail::flag;
using native_small_queries_detail::VerifySummary;
using native_small_queries_detail::run_owner;
namespace logic = halo2::native_light_portal_merge_cluster_pairs;
using Outcome = logic::light_portal_merge_cluster_pairs::Outcome;

inline bool reference_mode() {
    static const bool v = flag("HALO2_REFERENCE_LIGHT_PORTAL_MERGE_CLUSTER_PAIRS");
    return v;
}
inline bool verify_mode() {
    static const bool v = flag("HALO2_VERIFY_LIGHT_PORTAL_MERGE_CLUSTER_PAIRS");
    return v;
}
enum Branch : unsigned {
    empty_set_a,
    empty_set_b,
    merged_no_matches,
    merged_with_skipped_match,
    merged_with_intersections,
    branch_count,
};
static_assert(unsigned(Outcome::merged_with_intersections) + 1u == Branch::branch_count);
inline std::atomic<std::uint64_t> &coverage() { static std::atomic<std::uint64_t> v{0}; return v; }
inline VerifySummary &summary() { static VerifySummary v{"Light portal merge cluster pairs"}; return v; }

template<class State, class CollectFn>
struct Adapter : Port<State> {
    static void set_low_word(std::uint32_t &reg, std::uint32_t v) { reg = (reg & 0xffff0000u) | (v & 0xffffu); }
    CollectFn &collect_fn;
    Adapter(State &s, std::uint32_t *c, Trace<State> *t, CollectFn &cf)
        : Port<State>(s, c, t, {}), collect_fn(cf) {}

    static std::uint32_t sign_extend16(std::uint32_t v) {
        return std::uint32_t(std::int32_t(std::int16_t(v & 0xffffu)));
    }

    bool begin_merge() {
        auto &gp = this->gp;
        auto &flags = this->flags;
        gp[esp] = flags.minus(gp[esp], logic::kFrameBytes, 4);
        this->push(0x135413u, gp[ebp]);
        gp[ebp] = flags.logic(0u, 4);
        const std::uint32_t count_a = this->read(0x135416u, logic::kClusterCountOffset + gp[ebx], 2);
        flags.minus(count_a, gp[ebp] & 0xffffu, 2);
        this->store(0x13541du, 4u + gp[esp], 4, gp[ebp]);
        if (flags.zf || (flags.sf != flags.of)) return false;
        this->push(0x135427u, gp[edi]);
        gp[edi] = this->read(0x135428u, 0x20u + gp[esp], 4);
        gp[eax] = logic::kSortedIndicesOffset + gp[edi];
        gp[ecx] = logic::kSortedIndicesOffset + gp[ebx];
        this->store(0x135438u, 0x10u + gp[esp], 4, gp[eax]);
        this->store(0x13543cu, 0xcu + gp[esp], 4, gp[ecx]);
        this->push(0x135440u, gp[esi]);
        return true;
    }

    bool has_more_in_set_b() {
        auto &gp = this->gp;
        auto &flags = this->flags;
        gp[edx] = sign_extend16(this->read(0x135441u, logic::kClusterCountOffset + gp[edi], 2));
        flags.minus(this->read(0x135448u, 0xcu + gp[esp], 4), gp[edx], 4);
        return flags.sf != flags.of;
    }

    int compare_current_clusters() {
        auto &gp = this->gp;
        auto &flags = this->flags;
        gp[eax] = this->read(0x135452u, 0x10u + gp[esp], 4);
        gp[ecx] = this->read(0x135456u, gp[eax], 4);
        gp[edx] = this->read(0x135458u, 0x14u + gp[esp], 4);
        gp[ecx] = flags.product(gp[ecx], logic::kClusterRecordStride);
        gp[eax] = this->read(0x13545fu, gp[edx], 4);
        gp[eax] = flags.product(gp[eax], logic::kClusterRecordStride);
        gp[esi] = logic::kClusterRecordsOffset + gp[ecx] + gp[ebx];
        set_low_word(gp[ecx], this->read(0x13546bu, logic::kClusterRecordsOffset + gp[eax] + gp[edi], 2));
        gp[edx] = logic::kClusterRecordsOffset + gp[eax] + gp[edi];
        set_low_word(gp[eax], this->read(0x13547au, gp[esi], 2));
        flags.minus(gp[ecx] & 0xffffu, gp[eax] & 0xffffu, 2);
        if (!flags.zf && (flags.sf == flags.of)) return 1;
        if (flags.sf != flags.of) return -1;
        return 0;
    }

    void advance_a() {
        auto &gp = this->gp;
        auto &flags = this->flags;
        gp[eax] = this->read(0x135482u, 0x10u + gp[esp], 4);
        gp[ebp] = flags.increment(gp[ebp], 4, false);
        gp[eax] = flags.plus(gp[eax], 4u, 4);
        this->store(0x13548au, 0x10u + gp[esp], 4, gp[eax]);
    }

    void advance_b() {
        auto &gp = this->gp;
        auto &flags = this->flags;
        gp[ecx] = this->read(0x135495u, 0xcu + gp[esp], 4);
        gp[eax] = this->read(0x135499u, 0x14u + gp[esp], 4);
        gp[ecx] = flags.increment(gp[ecx], 4, false);
        gp[eax] = flags.plus(gp[eax], 4u, 4);
        this->store(0x1354a1u, 0xcu + gp[esp], 4, gp[ecx]);
        this->store(0x1354a5u, 0x14u + gp[esp], 4, gp[eax]);
    }

    bool process_matching_cluster() {
        auto &gp = this->gp;
        auto &flags = this->flags;
        bool invoked = false;
        flags.minus(this->read(0x1354abu, 2u + gp[edx], 2), 0u, 2);
        if (flags.zf || (flags.sf != flags.of)) return false;
        gp[edi] = flags.logic(0u, 4);
        flags.minus(this->read(0x1354b4u, gp[ebx], 2), gp[edi] & 0xffffu, 2);
        if (flags.zf || (flags.sf != flags.of)) return false;
        gp[esi] = flags.plus(gp[esi], 2u, 4);
        this->store(0x1354bcu, 0x18u + gp[esp], 4, gp[esi]);
        do {
            flags.minus(this->read(0x1354c0u, gp[esi], 2), 0u, 2);
            if (!flags.zf && (flags.sf == flags.of)) {
                gp[eax] = this->read(0x1354c6u, 0x20u + gp[esp], 4);
                gp[ecx] = sign_extend16(this->read(0x1354cau, logic::kCollectorLimitOffset + gp[eax], 2));
                gp[edx] = this->read(0x1354d1u, 0x24u + gp[esp], 4);
                this->push(0x1354d5u, gp[ecx]);
                gp[ecx] = this->read(0x1354d6u, 0x10u + gp[esp], 4);
                this->push(0x1354dau, 0u);
                this->push(0x1354dcu, gp[ebp]);
                this->push(0x1354ddu, gp[ebx]);
                gp[esi] = logic::kCollectorOffset + gp[eax];
                this->push(0x1354e4u, gp[edx]);
                this->call(0x1354e5u, 0x1354eau, logic::kCollectIntersectionsTarget, collect_fn);
                invoked = true;
            }
            gp[esi] = this->read(0x1354eau, 0x18u + gp[esp], 4);
            gp[eax] = sign_extend16(this->read(0x1354eeu, gp[ebx], 2));
            gp[edi] = flags.increment(gp[edi], 4, false);
            gp[esi] = flags.plus(gp[esi], 2u, 4);
            flags.minus(gp[edi], gp[eax], 4);
            this->store(0x1354f7u, 0x18u + gp[esp], 4, gp[esi]);
        } while (flags.sf != flags.of);
        return invoked;
    }

    void advance_both() {
        auto &gp = this->gp;
        auto &flags = this->flags;
        gp[esi] = this->read(0x1354fdu, 0x10u + gp[esp], 4);
        gp[edx] = this->read(0x135501u, 0xcu + gp[esp], 4);
        gp[ecx] = this->read(0x135505u, 0x14u + gp[esp], 4);
        gp[edi] = this->read(0x135509u, 0x24u + gp[esp], 4);
        gp[eax] = 4u;
        gp[esi] = flags.plus(gp[esi], gp[eax], 4);
        gp[ebp] = flags.increment(gp[ebp], 4, false);
        gp[edx] = flags.increment(gp[edx], 4, false);
        gp[ecx] = flags.plus(gp[ecx], gp[eax], 4);
        this->store(0x135518u, 0x10u + gp[esp], 4, gp[esi]);
        this->store(0x13551cu, 0xcu + gp[esp], 4, gp[edx]);
        this->store(0x135520u, 0x14u + gp[esp], 4, gp[ecx]);
    }

    bool has_more_in_set_a() {
        auto &gp = this->gp;
        auto &flags = this->flags;
        gp[ecx] = sign_extend16(this->read(0x135524u, logic::kClusterCountOffset + gp[ebx], 2));
        flags.minus(gp[ebp], gp[ecx], 4);
        return flags.sf != flags.of;
    }

    void end_merge() {
        this->gp[esi] = this->pop(0x135533u);
        this->gp[edi] = this->pop(0x135534u);
    }

    void run() {
        const auto outcome = logic::light_portal_merge_cluster_pairs::merge(*this);
        this->reached(unsigned(outcome));
        this->gp[ebp] = this->pop(0x135535u);
        this->gp[esp] = this->flags.plus(this->gp[esp], logic::kFrameBytes, 4);
        this->ret(0x135539u, 8u);
        this->publish(0x135539u);
    }
};

template<class State, class Reference, class CollectFn>
inline bool bridge(State &s, Reference &&reference, CollectFn &&collect_fn) {
    return run_owner(
        s, 0x135410u, 0x135539u, reference_mode(), verify_mode(), coverage(), summary(),
        std::forward<Reference>(reference),
        [&](State &v, std::uint32_t *c, Trace<State> *t) {
            return Adapter<State, std::decay_t<CollectFn>>{v, c, t, collect_fn};
        });
}
} // namespace halo2::native_light_portal_merge_cluster_pairs_detail
