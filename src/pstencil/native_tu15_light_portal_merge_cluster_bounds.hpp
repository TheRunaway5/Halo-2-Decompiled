#pragma once
// Boundary adapter for portal cluster bounding-box merge, 175AD0
// (native_tu15_light_portal_merge_cluster_bounds_systems.hpp).
// ABI: custom register + stdcall (ESI=bucket_table, [ESP+4]=node_pool), RET 4.
// HALO2_REFERENCE_LIGHT_PORTAL_MERGE_CLUSTER_BOUNDS=1 restores the translated body.
// HALO2_VERIFY_LIGHT_PORTAL_MERGE_CLUSTER_BOUNDS=1 records the native run and replays
// the unmodified translated body against it.
#include "pstencil/native_tu15_light_portal_merge_cluster_bounds_systems.hpp"
#include "gameplay/native_tu15_small_queries_common.hpp"
#include <bit>
#include <cstdint>
#include <xmmintrin.h>

namespace halo2::native_light_portal_merge_cluster_bounds_detail {
using native_object_tick_detail::Trace;
using namespace native_object_tick_detail::boundary;
using native_small_queries_detail::flag;
using native_small_queries_detail::VerifySummary;
using native_small_queries_detail::run_owner;
namespace logic = halo2::native_light_portal_merge_cluster_bounds;
using Outcome = logic::light_portal_merge_cluster_bounds::Outcome;

inline bool reference_mode() {
    static const bool v = flag("HALO2_REFERENCE_LIGHT_PORTAL_MERGE_CLUSTER_BOUNDS");
    return v;
}
inline bool verify_mode() {
    static const bool v = flag("HALO2_VERIFY_LIGHT_PORTAL_MERGE_CLUSTER_BOUNDS");
    return v;
}
enum Branch : unsigned {
    zero_clusters,
    no_occupied_buckets,
    single_node_buckets_only,
    pairs_tested_no_merge,
    merged_nodes,
    branch_count,
};
static_assert(unsigned(Outcome::merged_nodes) + 1u == Branch::branch_count);
inline std::atomic<std::uint64_t> &coverage() { static std::atomic<std::uint64_t> v{0}; return v; }
inline VerifySummary &summary() { static VerifySummary v{"Light portal merge cluster bounds"}; return v; }

template<class State>
struct Adapter : Port<State> {
    static void set_low_word(std::uint32_t &reg, std::uint32_t v) { reg = (reg & 0xffff0000u) | (v & 0xffffu); }
    Adapter(State &s, std::uint32_t *c, Trace<State> *t)
        : Port<State>(s, c, t, {}) {}

    static float as_f32(std::uint32_t bits) { return std::bit_cast<float>(bits); }
    static std::uint32_t as_u32(float v) { return std::bit_cast<std::uint32_t>(v); }
    static std::uint32_t sign_extend16(std::uint32_t v) {
        return std::uint32_t(std::int32_t(std::int16_t(v & 0xffffu)));
    }

    bool prologue_and_check_cluster_count() {
        auto &gp = this->gp;
        auto &flags = this->flags;
        gp[esp] = flags.minus(gp[esp], logic::kFrameBytes, 4);
        gp[eax] = this->read(0x175ad3u, logic::globals::kLightWorldState, 4);
        gp[ecx] = this->read(0x175ad8u, 0x9cu + gp[eax], 4);
        this->push(0x175adeu, gp[ebx]);
        gp[ebx] = flags.logic(0u, 4);
        flags.logic(gp[ecx], 4);
        this->store(0x175ae3u, 8u + gp[esp], 4, gp[ebx]);
        if (flags.zf || (flags.sf != flags.of)) return false;
        this->s.xmm[4] = _mm_set_ss(as_f32(this->read(0x175aedu, logic::globals::kMergeAreaScale, 4)));
        this->push(0x175af5u, gp[ebp]);
        this->push(0x175af6u, gp[edi]);
        return true;
    }

    bool load_cluster_bucket_head() {
        auto &gp = this->gp;
        auto &flags = this->flags;
        gp[eax] = sign_extend16(gp[ebx]);
        gp[ecx] = flags.logic(gp[eax] & 0x1fu, 4);
        gp[edx] = flags.shift(1u, gp[ecx] & 0xffu, 4);
        gp[ecx] = flags.right(gp[eax], 5u, 4, true);
        const std::uint32_t word = this->read(0x175b0bu, gp[esi] + gp[ecx] * 4u, 4);
        flags.logic(word & gp[edx], 4);
        if (!flags.zf) {
            gp[eax] = sign_extend16(this->read(0x175b10u, logic::kBucketHeadsOffset + gp[esi] + gp[eax] * 2u, 2));
        } else {
            gp[eax] = flags.logic(gp[eax] | 0xffffffffu, 4);
        }
        gp[edi] = sign_extend16(gp[eax]);
        flags.minus(gp[edi], 0xffffffffu, 4);
        this->store(0x175b20u, 0xcu + gp[esp], 4, gp[edi]);
        return !flags.zf;
    }

    bool prepare_outer_node_and_has_successor() {
        auto &gp = this->gp;
        auto &flags = this->flags;
        gp[eax] = this->read(0x175b30u, 0x30u + gp[esp], 4);
        gp[edx] = flags.product(gp[edi], logic::kNodeStride);
        gp[ecx] = 4u + gp[edx] + gp[eax];
        gp[eax] = sign_extend16(gp[ebx]);
        gp[eax] = sign_extend16(this->read(0x175b40u, logic::kBucketHeadsOffset + gp[esi] + gp[eax] * 2u, 2));
        flags.minus(gp[eax] & 0xffffu, 0xffffu, 2);
        this->store(0x175b49u, 0x14u + gp[esp], 4, gp[eax]);
        if (!flags.zf) {
            do {
                flags.minus(gp[eax] & 0xffffu, gp[edi] & 0xffffu, 2);
                if (flags.zf) break;
                gp[edx] = sign_extend16(gp[eax]);
                gp[eax] = flags.logic(0u, 4);
                set_low_word(gp[eax], this->read(0x175b5au, logic::kBucketNextOffset + gp[esi] + gp[edx] * 2u, 2));
                flags.minus(gp[eax] & 0xffffu, 0xffffu, 2);
            } while (!flags.zf);
        }
        gp[eax] = sign_extend16(gp[edi]);
        gp[edx] = sign_extend16(this->read(0x175b6bu, logic::kBucketNextOffset + gp[esi] + gp[eax] * 2u, 2));
        flags.minus(gp[edx], 0xffffffffu, 4);
        gp[eax] = logic::kBucketNextOffset + gp[esi] + gp[eax] * 2u;
        this->store(0x175b7du, 0x18u + gp[esp], 4, gp[eax]);
        return !flags.zf;
    }

    bool test_and_maybe_merge_pair() {
        auto &gp = this->gp;
        auto &flags = this->flags;
        auto &xmm = this->s.xmm;

        gp[edi] = this->read(0x175b87u, 0x30u + gp[esp], 4);
        gp[eax] = flags.product(gp[edx], logic::kNodeStride);
        gp[edi] = 4u + gp[eax] + gp[edi];
        gp[eax] = 0xcu + gp[edi];
        gp[ebx] = gp[eax];
        gp[ebp] = this->read(0x175b99u, gp[ebx], 4);
        this->store(0x175b9bu, 0x1cu + gp[esp], 4, gp[ebp]);
        gp[ebp] = this->read(0x175b9fu, 4u + gp[ebx], 4);
        xmm[0] = _mm_set_ss(as_f32(this->read(0x175ba2u, 0x1cu + gp[esp], 4)));
        flags.scalar_compare(xmm[0], _mm_set_ss(as_f32(this->read(0x175ba8u, 0xcu + gp[ecx], 4))), false);
        this->store(0x175bacu, 0x20u + gp[esp], 4, gp[ebp]);
        gp[ebp] = this->read(0x175bb0u, 8u + gp[ebx], 4);
        gp[ebx] = this->read(0x175bb3u, 0xcu + gp[ebx], 4);
        this->store(0x175bb6u, 0x24u + gp[esp], 4, gp[ebp]);
        this->store(0x175bbau, 0x28u + gp[esp], 4, gp[ebx]);
        if (!flags.cf && !flags.zf) {
            xmm[0] = _mm_set_ss(as_f32(this->read(0x175bc0u, 0xcu + gp[ecx], 4)));
        }
        xmm[1] = _mm_set_ss(as_f32(this->read(0x175bc5u, 0x20u + gp[esp], 4)));
        flags.scalar_compare(xmm[1], _mm_set_ss(as_f32(this->read(0x175bcbu, 0x10u + gp[ecx], 4))), false);
        xmm[3] = xmm[0];
        this->store(0x175bd2u, 0x1cu + gp[esp], 4, as_u32(_mm_cvtss_f32(xmm[3])));
        if (flags.cf || flags.zf) {
            xmm[1] = _mm_set_ss(as_f32(this->read(0x175bdau, 0x10u + gp[ecx], 4)));
        }
        xmm[2] = _mm_set_ss(as_f32(this->read(0x175bdfu, 0x24u + gp[esp], 4)));
        flags.scalar_compare(xmm[2], _mm_set_ss(as_f32(this->read(0x175be5u, 0x14u + gp[ecx], 4))), false);
        this->store(0x175be9u, 0x20u + gp[esp], 4, as_u32(_mm_cvtss_f32(xmm[1])));
        if (!flags.cf && !flags.zf) {
            xmm[2] = _mm_set_ss(as_f32(this->read(0x175bf1u, 0x14u + gp[ecx], 4)));
        }
        xmm[0] = _mm_set_ss(as_f32(this->read(0x175bf6u, 0x28u + gp[esp], 4)));
        flags.scalar_compare(xmm[0], _mm_set_ss(as_f32(this->read(0x175bfcu, 0x18u + gp[ecx], 4))), false);
        this->store(0x175c00u, 0x24u + gp[esp], 4, as_u32(_mm_cvtss_f32(xmm[2])));
        if (flags.cf || flags.zf) {
            xmm[0] = _mm_set_ss(as_f32(this->read(0x175c08u, 0x18u + gp[ecx], 4)));
        }

        xmm[1] = _mm_sub_ss(xmm[1], xmm[3]);
        xmm[3] = _mm_set_ss(as_f32(this->read(0x175c11u, 0x10u + gp[ecx], 4)));
        xmm[3] = _mm_sub_ss(xmm[3], _mm_set_ss(as_f32(this->read(0x175c16u, 0xcu + gp[ecx], 4))));
        this->store(0x175c1bu, 0x28u + gp[esp], 4, as_u32(_mm_cvtss_f32(xmm[0])));
        xmm[0] = _mm_sub_ss(xmm[0], xmm[2]);
        xmm[2] = _mm_set_ss(as_f32(this->read(0x175c25u, 4u + gp[eax], 4)));
        xmm[2] = _mm_sub_ss(xmm[2], _mm_set_ss(as_f32(this->read(0x175c2au, gp[eax], 4))));
        xmm[0] = _mm_mul_ss(xmm[0], xmm[1]);
        xmm[1] = _mm_set_ss(as_f32(this->read(0x175c32u, 0xcu + gp[eax], 4)));
        xmm[1] = _mm_sub_ss(xmm[1], _mm_set_ss(as_f32(this->read(0x175c37u, 8u + gp[eax], 4))));
        xmm[1] = _mm_mul_ss(xmm[1], xmm[2]);
        xmm[2] = _mm_set_ss(as_f32(this->read(0x175c40u, 0x18u + gp[ecx], 4)));
        xmm[2] = _mm_sub_ss(xmm[2], _mm_set_ss(as_f32(this->read(0x175c45u, 0x14u + gp[ecx], 4))));
        xmm[2] = _mm_mul_ss(xmm[2], xmm[3]);
        xmm[1] = _mm_add_ss(xmm[1], xmm[2]);
        xmm[1] = _mm_mul_ss(xmm[1], xmm[4]);
        flags.scalar_compare(xmm[1], xmm[0], false);
        if (flags.cf || flags.zf) return false;

        xmm[0] = _mm_set_ss(as_f32(this->read(0x175c91u, 0x24u + gp[ecx], 4)));
        this->store(0x175c96u, 0x28u + gp[ecx], 4, gp[edx]);
        flags.scalar_compare(xmm[0], _mm_set_ss(as_f32(this->read(0x175c99u, 0x24u + gp[edi], 4))), false);
        if (!flags.cf && !flags.zf) {
            xmm[0] = _mm_set_ss(as_f32(this->read(0x175c9fu, 0x24u + gp[edi], 4)));
        } else {
            xmm[0] = _mm_set_ss(as_f32(this->read(0x175ca6u, 0x24u + gp[ecx], 4)));
        }
        gp[eax] = this->read(0x175cabu, 0x1cu + gp[esp], 4);
        gp[ecx] = this->read(0x175cafu, 0x20u + gp[esp], 4);
        gp[edx] = this->read(0x175cb3u, 0x24u + gp[esp], 4);
        this->store(0x175cb7u, 0x24u + gp[edi], 4, as_u32(_mm_cvtss_f32(xmm[0])));
        gp[edi] = flags.plus(gp[edi], 0xcu, 4);
        this->store(0x175cbfu, gp[edi], 4, gp[eax]);
        gp[eax] = this->read(0x175cc1u, 0x28u + gp[esp], 4);
        this->store(0x175cc5u, 4u + gp[edi], 4, gp[ecx]);
        this->store(0x175cc8u, 8u + gp[edi], 4, gp[edx]);
        this->store(0x175ccbu, 0xcu + gp[edi], 4, gp[eax]);
        return true;
    }

    bool advance_inner_node() {
        auto &gp = this->gp;
        auto &flags = this->flags;
        gp[eax] = this->read(0x175c5bu, 0x14u + gp[esp], 4);
        flags.minus(gp[eax] & 0xffffu, 0xffffu, 2);
        if (!flags.zf) {
            do {
                flags.minus(gp[eax] & 0xffffu, gp[edx] & 0xffffu, 2);
                if (flags.zf) break;
                gp[eax] = sign_extend16(gp[eax]);
                gp[eax] = sign_extend16(this->read(0x175c6du, logic::kBucketNextOffset + gp[esi] + gp[eax] * 2u, 2));
                flags.minus(gp[eax] & 0xffffu, 0xffffu, 2);
            } while (!flags.zf);
        }
        gp[edx] = sign_extend16(gp[edx]);
        gp[edx] = sign_extend16(this->read(0x175c7eu, logic::kBucketNextOffset + gp[esi] + gp[edx] * 2u, 2));
        flags.minus(gp[edx], 0xffffffffu, 4);
        return !flags.zf;
    }

    void restore_outer_after_inner() {
        this->gp[edi] = this->read(0x175cceu, 0xcu + this->gp[esp], 4);
        this->gp[ebx] = this->read(0x175cd2u, 0x10u + this->gp[esp], 4);
    }

    bool advance_outer_node() {
        auto &gp = this->gp;
        auto &flags = this->flags;
        gp[eax] = sign_extend16(gp[ebx]);
        set_low_word(gp[eax], this->read(0x175cd9u, logic::kBucketHeadsOffset + gp[esi] + gp[eax] * 2u, 2));
        flags.minus(gp[eax] & 0xffffu, 0xffffu, 2);
        if (!flags.zf) {
            do {
                flags.minus(gp[eax] & 0xffffu, gp[edi] & 0xffffu, 2);
                if (flags.zf) break;
                gp[ecx] = sign_extend16(gp[eax]);
                gp[eax] = flags.logic(0u, 4);
                set_low_word(gp[eax], this->read(0x175ceeu, logic::kBucketNextOffset + gp[esi] + gp[ecx] * 2u, 2));
                flags.minus(gp[eax] & 0xffffu, 0xffffu, 2);
            } while (!flags.zf);
        }
        gp[edx] = this->read(0x175cfcu, 0x18u + gp[esp], 4);
        gp[edi] = sign_extend16(this->read(0x175d00u, gp[edx], 2));
        flags.minus(gp[edi], 0xffffffffu, 4);
        this->store(0x175d06u, 0xcu + gp[esp], 4, gp[edi]);
        return !flags.zf;
    }

    bool advance_cluster() {
        auto &gp = this->gp;
        auto &flags = this->flags;
        gp[eax] = this->read(0x175d10u, logic::globals::kLightWorldState, 4);
        gp[ecx] = this->read(0x175d15u, 0x9cu + gp[eax], 4);
        gp[ebx] = flags.increment(gp[ebx], 4, false);
        flags.minus(gp[ebx], gp[ecx], 4);
        this->store(0x175d1eu, 0x10u + gp[esp], 4, gp[ebx]);
        return flags.sf != flags.of;
    }

    void epilogue_normal() {
        this->gp[edi] = this->pop(0x175d28u);
        this->gp[ebp] = this->pop(0x175d29u);
        epilogue_skip();
    }

    void epilogue_skip() {
        this->gp[ebx] = this->pop(0x175d2au);
        this->gp[esp] = this->flags.plus(this->gp[esp], logic::kFrameBytes, 4);
    }

    void run() {
        const auto outcome = logic::light_portal_merge_cluster_bounds::merge_all(*this);
        this->reached(unsigned(outcome));
        this->ret(0x175d2eu, 4u);
        this->publish(0x175d2eu);
    }
};

template<class State, class Reference>
inline bool bridge(State &s, Reference &&reference) {
    return run_owner(
        s, 0x175ad0u, 0x175d2eu, reference_mode(), verify_mode(), coverage(), summary(),
        std::forward<Reference>(reference),
        [&](State &v, std::uint32_t *c, Trace<State> *t) {
            return Adapter<State>{v, c, t};
        });
}
} // namespace halo2::native_light_portal_merge_cluster_bounds_detail
