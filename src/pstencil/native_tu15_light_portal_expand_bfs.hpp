#pragma once
// Boundary adapter for portal visibility graph BFS expansion, 1756A0
// (native_tu15_light_portal_expand_bfs_systems.hpp).
// ABI: __stdcall(5 stack args: portal_idx, pool, bucket, queue, view_ctx), RET 20.
// HALO2_REFERENCE_LIGHT_PORTAL_EXPAND_BFS=1 restores the translated body.
// HALO2_VERIFY_LIGHT_PORTAL_EXPAND_BFS=1 records the native run and replays
// the unmodified translated body against it.
#include "pstencil/native_tu15_light_portal_expand_bfs_systems.hpp"
#include "gameplay/native_tu15_small_queries_common.hpp"
#include <bit>
#include <cstdint>
#include <xmmintrin.h>

namespace halo2::native_light_portal_expand_bfs_detail {
using native_object_tick_detail::Trace;
using namespace native_object_tick_detail::boundary;
using native_small_queries_detail::flag;
using native_small_queries_detail::VerifySummary;
using native_small_queries_detail::run_owner;
namespace logic = halo2::native_light_portal_expand_bfs;
using Outcome = logic::light_portal_expand_bfs::Outcome;

inline bool reference_mode() {
    static const bool v = flag("HALO2_REFERENCE_LIGHT_PORTAL_EXPAND_BFS");
    return v;
}
inline bool verify_mode() {
    static const bool v = flag("HALO2_VERIFY_LIGHT_PORTAL_EXPAND_BFS");
    return v;
}
enum Branch : unsigned {
    empty_queue,
    completed_clean,
    portal_clip_rejected,
    overflow_node_or_verts,
    overflow_view_or_queue,
    branch_count,
};
static_assert(unsigned(Outcome::overflow_view_or_queue) + 1u == Branch::branch_count);
inline std::atomic<std::uint64_t> &coverage() { static std::atomic<std::uint64_t> v{0}; return v; }
inline VerifySummary &summary() { static VerifySummary v{"Light portal expand BFS"}; return v; }

template<class State, class Route>
struct Adapter : Port<State> {
    static void set_low_word(std::uint32_t &reg, std::uint32_t v) { reg = (reg & 0xffff0000u) | (v & 0xffffu); }
    Route &route;
    std::uint32_t ret_pc = 0x175a01u;

    Adapter(State &s, std::uint32_t *c, Trace<State> *t, Route &r)
        : Port<State>(s, c, t, {}), route(r) {}

    static float as_f32(std::uint32_t bits) { return std::bit_cast<float>(bits); }
    static std::uint32_t sign_extend16(std::uint32_t v) {
        return std::uint32_t(std::int32_t(std::int16_t(v & 0xffffu)));
    }

    bool prologue_and_check_queue_nonempty() {
        auto &gp = this->gp;
        auto &flags = this->flags;
        gp[esp] = flags.minus(gp[esp], logic::kFrameBytes, 4);
        gp[edx] = this->read(0x1756a3u, 0x40u + gp[esp], 4);
        gp[ecx] = this->read(0x1756a7u, gp[edx], 4);
        this->push(0x1756a9u, gp[esi]);
        flags.minus(gp[ecx], this->read(0x1756aau, 4u + gp[edx], 4), 4);
        set_low_byte(gp[eax], 1u);
        this->store(0x1756afu, 4u + gp[esp], 1, gp[eax] & 0xffu);
        this->store(0x1756b3u, 5u + gp[esp], 1, 0u);
        this->store(0x1756b8u, 7u + gp[esp], 1, 0u);
        this->store(0x1756bdu, 6u + gp[esp], 1, 0u);
        if (flags.zf) return false;
        this->push(0x1756c8u, gp[ebx]);
        this->push(0x1756c9u, gp[ebp]);
        this->push(0x1756cau, gp[edi]);
        return true;
    }

    bool dequeue_node_and_has_portals() {
        auto &gp = this->gp;
        auto &flags = this->flags;
        gp[eax] = this->read(0x1756d0u, gp[edx], 4);
        gp[ecx] = 1u + gp[eax];
        flags.minus(gp[ecx], logic::kQueueCapacity, 4);
        this->store(0x1756dbu, gp[edx], 4, gp[ecx]);
        if (flags.zf) {
            this->store(0x1756dfu, gp[edx], 4, 0u);
        }
        gp[eax] = sign_extend16(this->read(0x1756e5u, 8u + gp[edx] + gp[eax] * 2u, 2));
        gp[ecx] = this->read(0x1756eau, 0x48u + gp[esp], 4);
        this->store(0x1756eeu, 0x1cu + gp[esp], 4, gp[eax]);
        gp[eax] = sign_extend16(gp[eax]);
        gp[eax] = flags.product(gp[eax], logic::kNodeStride);
        gp[ebp] = 4u + gp[eax] + gp[ecx];
        gp[eax] = flags.logic(0u, 4);
        set_low_word(gp[eax], this->read(0x1756feu, 8u + gp[ebp], 2));
        gp[ebx] = sign_extend16(gp[eax]);
        gp[ebx] = flags.product(gp[ebx], logic::kClusterStride);
        this->store(0x17570bu, 0x14u + gp[esp], 4, gp[eax]);
        gp[eax] = this->read(0x17570fu, logic::globals::kLightWorldState, 4);
        gp[esi] = this->read(0x175714u, 0xa0u + gp[eax], 4);
        gp[ecx] = this->read(0x17571au, 0x8cu + gp[ebx] + gp[esi], 4);
        gp[ebx] = flags.plus(gp[ebx], gp[esi], 4);
        gp[eax] = flags.logic(0u, 4);
        flags.logic(gp[ecx], 4);
        this->store(0x175727u, 0x20u + gp[esp], 4, gp[ebp]);
        this->store(0x17572bu, 0x18u + gp[esp], 4, gp[ebx]);
        this->store(0x17572fu, 0x24u + gp[esp], 4, gp[eax]);
        return !flags.zf && (flags.sf == flags.of);
    }

    void reload_parent_node() {
        this->gp[ebp] = this->read(0x17573bu, 0x20u + this->gp[esp], 4);
    }

    // Returns: 0 = skipped or enqueued cleanly, 1 = clip rejected, 2 = node/vert overflow, 3 = view/queue overflow
    int process_cluster_portal() {
        auto &gp = this->gp;
        auto &flags = this->flags;
        auto &xmm = this->s.xmm;

        gp[ecx] = this->read(0x175740u, 0x90u + gp[ebx], 4);
        gp[esi] = sign_extend16(this->read(0x175746u, gp[ecx] + gp[eax] * 2u, 2));
        gp[edx] = this->read(0x17574au, 0x54u + gp[esp], 4);
        this->push(0x17574eu, gp[edx]);
        gp[eax] = gp[esi];
        this->store(0x175751u, 0x2cu + gp[esp], 4, gp[esi]);
        this->call_routed(route, 0x175755u, 0x17575au, logic::kProjectViewPortalTarget);
        gp[edi] = gp[eax];
        flags.logic(gp[edi], 4);
        if (flags.zf) {
            this->store(0x1759a0u, 0x12u + gp[esp], 1, 1u);
            return 3;
        }

        gp[ecx] = flags.logic(gp[esi] & 0x1fu, 4);
        gp[eax] = flags.shift(1u, gp[ecx] & 0xffu, 4);
        gp[ecx] = flags.right(gp[esi], 5u, 4, true);
        flags.logic(this->read(0x175775u, 0x2cu + gp[ebp] + gp[ecx] * 4u, 4) & gp[eax], 4);
        this->store(0x175779u, 0x2cu + gp[esp], 4, gp[eax]);
        this->store(0x17577du, 0x30u + gp[esp], 4, gp[ecx]);
        if (!flags.zf) return 0;

        gp[edx] = this->read(0x175787u, logic::globals::kActivePortalBitset, 4);
        flags.logic(this->read(0x17578du, gp[edx] + gp[ecx] * 4u, 4) & gp[eax], 4);
        if (flags.zf) return 0;

        set_low_byte(gp[eax], this->read(0x175796u, 4u + gp[edi], 1));
        flags.minus(gp[eax] & 0xffu, 1u, 1);
        if (flags.zf) {
            flags.logic(this->read(0x17579du, gp[edi], 1) & 2u, 1);
            if (!flags.zf) return 0;
        }
        flags.minus(gp[eax] & 0xffu, 2u, 1);
        if (flags.zf) {
            flags.logic(this->read(0x1757aau, gp[edi], 1) & 0x10u, 1);
            if (!flags.zf) return 0;
        }

        bool orient_ok = false;
        flags.minus(gp[eax] & 0xffu, 1u, 1);
        if (flags.zf) {
            set_low_word(gp[ecx], this->read(0x1757b7u, 6u + gp[edi], 2));
            flags.minus(gp[ecx] & 0xffffu, this->read(0x1757bbu, 0x14u + gp[esp], 2), 2);
            if (flags.zf) orient_ok = true;
        }
        if (!orient_ok) {
            flags.minus(gp[eax] & 0xffu, 2u, 1);
            if (flags.zf) {
                set_low_word(gp[edx], this->read(0x1757c6u, 0x14u + gp[esp], 2));
                flags.minus(this->read(0x1757cbu, 8u + gp[edi], 2), gp[edx] & 0xffffu, 2);
                if (flags.zf) orient_ok = true;
            }
        }
        if (!orient_ok) {
            flags.minus(gp[eax] & 0xffu, 3u, 1);
            if (!flags.zf) return 0;
            gp[eax] = this->read(0x1757d9u, 0x1cu + gp[esp], 4);
            gp[edx] = gp[esi];
            gp[esi] = this->read(0x1757dfu, 0x48u + gp[esp], 4);
            this->call_routed(route, 0x1757e3u, 0x1757e8u, logic::kFindNodeTarget);
            flags.minus(gp[eax] & 0xffffu, 0xffffu, 2);
            if (!flags.zf) return 0;
        }

        xmm[0] = _mm_set_ss(as_f32(this->read(0x1757f2u, 0x14u + gp[edi], 4)));
        flags.scalar_compare(xmm[0], _mm_set_ss(as_f32(this->read(0x1757f7u, 0xcu + gp[ebp], 4))), false);
        gp[eax] = 0x10u + gp[edi];
        gp[ecx] = 0xcu + gp[ebp];
        if (flags.cf) return 0;
        xmm[0] = _mm_set_ss(as_f32(this->read(0x175807u, 4u + gp[ecx], 4)));
        flags.scalar_compare(xmm[0], _mm_set_ss(as_f32(this->read(0x17580cu, gp[eax], 4))), false);
        if (flags.cf) return 0;
        xmm[0] = _mm_set_ss(as_f32(this->read(0x175815u, 0xcu + gp[eax], 4)));
        flags.scalar_compare(xmm[0], _mm_set_ss(as_f32(this->read(0x17581au, 8u + gp[ecx], 4))), false);
        if (flags.cf) return 0;
        xmm[0] = _mm_set_ss(as_f32(this->read(0x175824u, 0xcu + gp[ecx], 4)));
        flags.scalar_compare(xmm[0], _mm_set_ss(as_f32(this->read(0x175829u, 8u + gp[eax], 4))), false);
        if (flags.cf) return 0;

        gp[esi] = this->read(0x175833u, 0x48u + gp[esp], 4);
        gp[edx] = this->read(0x175837u, gp[esi], 4);
        flags.minus(gp[edx], logic::kMaxNodes, 4);
        this->store(0x17583fu, 0x38u + gp[esp], 4, gp[edx]);
        if (flags.zf) {
            this->store(0x175999u, 0x11u + gp[esp], 1, 1u);
            return 2;
        }
        gp[esi] = flags.plus(gp[esi], 0x6c04u, 4);
        gp[ebp] = logic::kMaxArenaVertices;
        gp[ebp] = flags.minus(gp[ebp], this->read(0x175854u, gp[esi], 4), 4);
        flags.minus(gp[ebp], logic::kReserveVertices, 4);
        if (flags.sf != flags.of) {
            this->store(0x175999u, 0x11u + gp[esp], 1, 1u);
            return 2;
        }

        gp[ebx] = this->read(0x17585fu, 0x48u + gp[esp], 4);
        gp[ebp] = 1u + gp[edx];
        gp[edx] = sign_extend16(gp[edx]);
        gp[edx] = flags.product(gp[edx], logic::kNodeStride);
        this->store(0x17586cu, gp[ebx], 4, gp[ebp]);
        gp[ebp] = 4u + gp[edx] + gp[ebx];
        gp[edx] = this->read(0x175872u, gp[esi], 4);
        gp[ebx] = 4u + gp[esi] + gp[edx] * 8u;
        gp[edx] = flags.plus(gp[edx], logic::kReserveVertices, 4);
        this->store(0x17587bu, gp[esi], 4, gp[edx]);
        this->store(0x17587du, 0x20u + gp[ebp], 4, gp[ebx]);
        gp[ebx] = 0xcu + gp[ebp];
        this->store(0x175883u, 0x34u + gp[esp], 4, gp[ebx]);
        this->call_routed(route, 0x175887u, 0x17588cu, logic::kClipPolygonTarget);
        flags.logic(gp[eax] & 0xffu, 1);
        if (flags.zf) {
            gp[edx] = this->read(0x175980u, 0x20u + gp[ebp], 4);
            gp[eax] = this->read(0x175983u, 0x48u + gp[esp], 4);
            gp[ebx] = this->read(0x175987u, 0x18u + gp[esp], 4);
            gp[edx] = flags.minus(gp[edx], gp[esi], 4);
            gp[edx] = flags.minus(gp[edx], 4u, 4);
            gp[edx] = flags.right(gp[edx], 3u, 4, true);
            this->store(0x175993u, gp[esi], 4, gp[edx]);
            const std::uint32_t old_cnt = this->read(0x175995u, gp[eax], 4);
            this->store(0x175995u, gp[eax], 4, flags.increment(old_cnt, 4, true));
            return 1;
        }

        set_low_word(gp[eax], this->read(0x175894u, 6u + gp[edi], 2));
        flags.minus(gp[eax] & 0xffffu, this->read(0x175898u, 0x14u + gp[esp], 2), 2);
        if (flags.zf) {
            set_low_word(gp[eax], this->read(0x17589fu, 8u + gp[edi], 2));
        }
        gp[ecx] = this->read(0x1758a3u, 0x44u + gp[esp], 4);
        set_low_word(gp[edx], this->read(0x1758a7u, 0x1cu + gp[esp], 2));
        gp[esi] = this->read(0x1758acu, 0x20u + gp[esp], 4);
        this->store(0x1758b0u, 4u + gp[ebp], 2, gp[edx] & 0xffffu);
        gp[edx] = this->read(0x1758b4u, logic::globals::kEmptyBoundsPtr, 4);
        this->store(0x1758bau, gp[ebp], 4, gp[ecx]);
        set_low_word(gp[ecx], this->read(0x1758bdu, 0x28u + gp[esp], 2));
        gp[eax] = sign_extend16(gp[eax]);
        this->store(0x1758c5u, 8u + gp[ebp], 2, gp[eax] & 0xffffu);
        this->store(0x1758c9u, 6u + gp[ebp], 2, gp[ecx] & 0xffffu);
        this->store(0x1758cdu, 0x3cu + gp[esp], 4, gp[eax]);
        gp[eax] = flags.logic(gp[eax] | 0xffffffffu, 4);
        this->store(0x1758d4u, 0x28u + gp[ebp], 4, gp[eax]);
        this->store(0x1758d7u, 0xau + gp[ebp], 2, gp[eax] & 0xffffu);
        gp[eax] = this->read(0x1758dbu, gp[edx], 4);
        this->store(0x1758ddu, gp[ebx], 4, gp[eax]);
        gp[ecx] = this->read(0x1758dfu, 4u + gp[edx], 4);
        this->store(0x1758e2u, 4u + gp[ebx], 4, gp[ecx]);
        gp[eax] = this->read(0x1758e5u, 8u + gp[edx], 4);
        this->store(0x1758e8u, 8u + gp[ebx], 4, gp[eax]);
        gp[ecx] = this->read(0x1758ebu, 0xcu + gp[edx], 4);
        this->store(0x1758eeu, 0xcu + gp[ebx], 4, gp[ecx]);
        gp[edx] = this->read(0x1758f1u, 0xcu + gp[edi], 4);
        this->store(0x1758f4u, 0x24u + gp[ebp], 4, gp[edx]);
        gp[edx] = this->read(0x1758f7u, 0x2cu + gp[esp], 4);
        gp[eax] = 0x2cu + gp[ebp];
        gp[esi] = flags.plus(gp[esi], 0x2cu, 4);
        gp[edi] = gp[eax];
        gp[ecx] = 0x10u;
        const std::uint32_t d4 = (this->s.other_flags & 0x400u) ? 0xfffffffcu : 4u;
        while (gp[ecx]) {
            const std::uint32_t x = this->read(0x175908u, gp[esi], 4);
            this->store(0x175908u, gp[edi], 4, x);
            gp[esi] += d4;
            gp[edi] += d4;
            --gp[ecx];
        }
        gp[ecx] = this->read(0x17590au, 0x30u + gp[esp], 4);
        const std::uint32_t bw = this->read(0x17590eu, gp[eax] + gp[ecx] * 4u, 4);
        this->store(0x17590eu, gp[eax] + gp[ecx] * 4u, 4, flags.logic(bw | gp[edx], 4));
        gp[edx] = this->read(0x175911u, 0x20u + gp[ebp], 4);
        gp[eax] = this->read(0x175914u, 0x48u + gp[esp], 4);
        gp[ecx] = sign_extend16(this->read(0x175918u, 0x1cu + gp[ebp], 2));
        gp[eax] = flags.plus(gp[eax], 0x6c04u, 4);
        gp[edx] = flags.minus(gp[edx], gp[eax], 4);
        gp[edx] = flags.minus(gp[edx], 4u, 4);
        gp[edx] = flags.right(gp[edx], 3u, 4, true);
        gp[edx] = flags.plus(gp[edx], gp[ecx], 4);
        this->store(0x17592bu, gp[eax], 4, gp[edx]);
        gp[ebx] = sign_extend16(this->read(0x17592du, 0x1cu + gp[ebp], 2));
        gp[esi] = this->read(0x175931u, 0x20u + gp[ebp], 4);
        gp[eax] = this->read(0x175934u, 0x34u + gp[esp], 4);
        this->call_routed(route, 0x175938u, 0x17593du, logic::kExpandBoundsTarget);

        gp[esi] = this->read(0x17593du, 0x38u + gp[esp], 4);
        gp[eax] = this->read(0x175941u, 0x3cu + gp[esp], 4);
        gp[edx] = this->read(0x175945u, 0x4cu + gp[esp], 4);
        this->call_routed(route, 0x175949u, 0x17594eu, logic::kBucketInsertTarget);

        gp[eax] = this->read(0x17594eu, 0x50u + gp[esp], 4);
        gp[ecx] = this->read(0x175952u, 4u + gp[eax], 4);
        gp[ecx] = flags.increment(gp[ecx], 4, false);
        gp[ecx] = flags.logic(gp[ecx] & 0x800000ffu, 4);
        if (flags.sf) {
            gp[ecx] = flags.increment(gp[ecx], 4, true);
            gp[ecx] = flags.logic(gp[ecx] | 0xffffff00u, 4);
            gp[ecx] = flags.increment(gp[ecx], 4, false);
        }
        flags.minus(gp[ecx], this->read(0x175966u, gp[eax], 4), 4);
        if (flags.zf) {
            gp[ebx] = this->read(0x175975u, 0x18u + gp[esp], 4);
            this->store(0x175979u, 0x13u + gp[esp], 1, 1u);
            return 3;
        }
        this->call_routed(route, 0x17596au, 0x17596fu, logic::kQueuePushTarget);
        gp[ebx] = this->read(0x17596fu, 0x18u + gp[esp], 4);
        return 0;
    }

    bool advance_cluster_portal() {
        auto &gp = this->gp;
        auto &flags = this->flags;
        gp[eax] = this->read(0x1759a5u, 0x24u + gp[esp], 4);
        gp[ecx] = this->read(0x1759a9u, 0x8cu + gp[ebx], 4);
        gp[eax] = flags.increment(gp[eax], 4, false);
        flags.minus(gp[eax], gp[ecx], 4);
        this->store(0x1759b2u, 0x24u + gp[esp], 4, gp[eax]);
        return flags.sf != flags.of;
    }

    void reload_queue_after_cluster() {
        this->gp[edx] = this->read(0x1759bcu, 0x50u + this->gp[esp], 4);
    }

    bool has_more_queued_nodes() {
        auto &gp = this->gp;
        gp[eax] = this->read(0x1759c0u, gp[edx], 4);
        this->flags.minus(gp[eax], this->read(0x1759c2u, 4u + gp[edx], 4), 4);
        return !this->flags.zf;
    }

    void finalize_and_epilogue() {
        auto &gp = this->gp;
        auto &flags = this->flags;
        set_low_byte(gp[eax], this->read(0x1759cbu, 0x11u + gp[esp], 1));
        flags.logic(gp[eax] & 0xffu, 1);
        gp[edi] = this->pop(0x1759d1u);
        gp[ebp] = this->pop(0x1759d2u);
        gp[ebx] = this->pop(0x1759d3u);
        if (!flags.zf) {
            this->store(0x1759d6u, 4u + gp[esp], 1, 0u);
        }
        set_low_byte(gp[eax], this->read(0x1759dbu, 6u + gp[esp], 1));
        flags.logic(gp[eax] & 0xffu, 1);
        if (!flags.zf) {
            this->store(0x1759e3u, 4u + gp[esp], 1, 0u);
        }
        set_low_byte(gp[eax], this->read(0x1759e8u, 7u + gp[esp], 1));
        flags.logic(gp[eax] & 0xffu, 1);
        if (!flags.zf) {
            set_low_byte(gp[eax], flags.logic(0u, 1));
            gp[esi] = this->pop(0x1759f2u);
            gp[esp] = flags.plus(gp[esp], logic::kFrameBytes, 4);
            ret_pc = 0x1759f6u;
            return;
        }
        set_low_byte(gp[eax], this->read(0x1759f9u, 4u + gp[esp], 1));
        epilogue_empty();
    }

    void epilogue_empty() {
        this->gp[esi] = this->pop(0x1759fdu);
        this->gp[esp] = this->flags.plus(this->gp[esp], logic::kFrameBytes, 4);
        ret_pc = 0x175a01u;
    }

    void run() {
        const auto outcome = logic::light_portal_expand_bfs::expand(*this);
        this->reached(unsigned(outcome));
        this->ret(ret_pc, 20u);
        this->publish(ret_pc);
    }
};

template<class State, class Reference, class Route>
inline bool bridge(State &s, Reference &&reference, Route &&route) {
    return run_owner(
        s, 0x1756a0u, 0x175a01u, reference_mode(), verify_mode(), coverage(), summary(),
        std::forward<Reference>(reference),
        [&](State &v, std::uint32_t *c, Trace<State> *t) {
            return Adapter<State, std::decay_t<Route>>{v, c, t, route};
        });
}
} // namespace halo2::native_light_portal_expand_bfs_detail
