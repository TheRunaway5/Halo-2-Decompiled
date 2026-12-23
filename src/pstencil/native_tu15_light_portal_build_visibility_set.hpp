#pragma once
// Boundary adapter for portal visibility volume set builder, 175F90
// (native_tu15_light_portal_build_visibility_set_systems.hpp).
// ABI: __stdcall([EBP+8]=portal_count, [EBP+C]=src_portals, [EBP+10]=start_cluster, [EBP+14]=out_set), RET 16.
// HALO2_REFERENCE_LIGHT_PORTAL_BUILD_VISIBILITY_SET=1 restores the translated body.
// HALO2_VERIFY_LIGHT_PORTAL_BUILD_VISIBILITY_SET=1 records the native run and replays
// the unmodified translated body against it.
#include "pstencil/native_tu15_light_portal_build_visibility_set_systems.hpp"
#include "gameplay/native_tu15_small_queries_common.hpp"
#include <bit>
#include <cstdint>
#include <xmmintrin.h>

namespace halo2::native_light_portal_build_visibility_set_detail {
using native_object_tick_detail::Trace;
using namespace native_object_tick_detail::boundary;
using native_small_queries_detail::flag;
using native_small_queries_detail::VerifySummary;
using native_small_queries_detail::run_owner;
namespace logic = halo2::native_light_portal_build_visibility_set;
using Outcome = logic::light_portal_build_visibility_set::Outcome;

inline bool reference_mode() {
    static const bool v = flag("HALO2_REFERENCE_LIGHT_PORTAL_BUILD_VISIBILITY_SET");
    return v;
}
inline bool verify_mode() {
    static const bool v = flag("HALO2_VERIFY_LIGHT_PORTAL_BUILD_VISIBILITY_SET");
    return v;
}
enum Branch : unsigned {
    invalid_start_cluster_inplace,
    invalid_start_cluster_copied,
    zero_portals_copied,
    built_inplace,
    built_copied,
    branch_count,
};
static_assert(unsigned(Outcome::built_copied) + 1u == Branch::branch_count);
inline std::atomic<std::uint64_t> &coverage() { static std::atomic<std::uint64_t> v{0}; return v; }
inline VerifySummary &summary() { static VerifySummary v{"Light portal build visibility set"}; return v; }

template<class State, class Route>
struct Adapter : Port<State> {
    Route &route;
    Adapter(State &s, std::uint32_t *c, Trace<State> *t, Route &r)
        : Port<State>(s, c, t, {}), route(r) {}

    static float as_f32(std::uint32_t bits) { return std::bit_cast<float>(bits); }
    static std::uint32_t as_u32(float v) { return std::bit_cast<std::uint32_t>(v); }
    static std::uint32_t sign_extend16(std::uint32_t v) {
        return std::uint32_t(std::int32_t(std::int16_t(v & 0xffffu)));
    }

    void rep_movsd(std::uint32_t pc) {
        const std::uint32_t d4 = (this->s.other_flags & 0x400u) ? 0xfffffffcu : 4u;
        while (this->gp[ecx]) {
            const std::uint32_t x = this->read(pc, this->gp[esi], 4);
            this->store(pc, this->gp[edi], 4, x);
            this->gp[esi] += d4;
            this->gp[edi] += d4;
            --this->gp[ecx];
        }
    }
    void rep_movsb(std::uint32_t pc) {
        const std::uint32_t d1 = (this->s.other_flags & 0x400u) ? 0xffffffffu : 1u;
        while (this->gp[ecx]) {
            const std::uint32_t x = this->read(pc, this->gp[esi], 1);
            this->store(pc, this->gp[edi], 1, x);
            this->gp[esi] += d1;
            this->gp[edi] += d1;
            --this->gp[ecx];
        }
    }
    void rep_stosd(std::uint32_t pc) {
        const std::uint32_t d4 = (this->s.other_flags & 0x400u) ? 0xfffffffcu : 4u;
        while (this->gp[ecx]) {
            this->store(pc, this->gp[edi], 4, this->gp[eax]);
            this->gp[edi] += d4;
            --this->gp[ecx];
        }
    }
    void rep_stosb(std::uint32_t pc) {
        const std::uint32_t d1 = (this->s.other_flags & 0x400u) ? 0xffffffffu : 1u;
        while (this->gp[ecx]) {
            this->store(pc, this->gp[edi], 1, this->gp[eax] & 0xffu);
            this->gp[edi] += d1;
            --this->gp[ecx];
        }
    }

    bool prologue_and_copy_portals() {
        auto &gp = this->gp;
        auto &flags = this->flags;
        this->push(0x175f90u, gp[ebp]);
        gp[ebp] = gp[esp];
        gp[esp] = flags.logic(gp[esp] & 0xfffffff8u, 4);
        gp[eax] = logic::kFrameBytes;
        this->call_routed(route, 0x175f9bu, 0x175fa0u, logic::globals::kChkstkTarget);
        gp[ecx] = this->read(0x175fa0u, 8u + gp[ebp], 4);
        this->push(0x175fa3u, gp[ebx]);
        gp[ebx] = this->read(0x175fa4u, 0x14u + gp[ebp], 4);
        this->push(0x175fa7u, gp[esi]);
        gp[esi] = this->read(0x175fa8u, 0xcu + gp[ebp], 4);
        this->push(0x175fabu, gp[edi]);
        gp[edi] = 4u + gp[ebx];
        flags.minus(gp[esi], gp[edi], 4);
        this->store(0x175fb1u, gp[ebx], 2, gp[ecx] & 0xffffu);
        if (flags.zf) return false;
        gp[ecx] = flags.product(gp[ecx], logic::kPortalRecStride);
        gp[eax] = gp[ecx];
        gp[ecx] = flags.right(gp[ecx], 2u, 4, false);
        rep_movsd(0x175fc1u);
        gp[ecx] = flags.logic(gp[eax] & 3u, 4);
        rep_movsb(0x175fc8u);
        return true;
    }

    bool has_valid_start_cluster() {
        auto &gp = this->gp;
        auto &flags = this->flags;
        gp[ecx] = this->read(0x175fcau, 0x10u + gp[ebp], 4);
        gp[esi] = flags.logic(0u, 4);
        gp[eax] = flags.logic(gp[eax] | 0xffffffffu, 4);
        flags.minus(gp[ecx], gp[eax], 4);
        this->store(0x175fd4u, 0xa6cu + gp[ebx], 2, gp[esi] & 0xffffu);
        this->store(0x175fdbu, 0x1970u + gp[ebx], 2, gp[esi] & 0xffffu);
        return !flags.zf;
    }

    bool init_cluster_map_and_check_portals() {
        auto &gp = this->gp;
        auto &flags = this->flags;
        gp[edx] = this->read(0x175fe8u, logic::globals::kLightWorldState, 4);
        gp[ecx] = 0x200u;
        gp[edi] = 0x860u + gp[esp];
        rep_stosd(0x175ffau);
        flags.minus(this->read(0x175ffcu, 8u + gp[ebp], 4), gp[esi], 4);
        this->store(0x175fffu, 0x14u + gp[esp], 4, gp[edx]);
        this->store(0x176003u, 0x10u + gp[esp], 4, gp[esi]);
        if (flags.zf || (flags.sf != flags.of)) return false;
        gp[ecx] = this->read(0x17600du, 0xcu + gp[ebp], 4);
        this->store(0x176010u, 0xcu + gp[esp], 4, gp[ecx]);
        return true;
    }

    void reload_loop_world_state() {
        this->gp[edx] = this->read(0x176016u, 0x14u + this->gp[esp], 4);
        this->gp[esi] = this->flags.logic(0u, 4);
    }

    void process_single_portal() {
        auto &gp = this->gp;
        auto &flags = this->flags;
        auto &xmm = this->s.xmm;

        gp[ecx] = this->read(0x176020u, 0xcu + gp[esp], 4);
        gp[eax] = this->read(0x176024u, 0x18u + gp[edx], 4);
        this->store(0x176027u, 0x1068u + gp[esp], 4, gp[ecx]);
        gp[ecx] = this->read(0x17602eu, 0x5cu + gp[edx], 4);
        gp[ecx] = flags.plus(gp[ecx], 0x1fu, 4);
        gp[ecx] = flags.right(gp[ecx], 5u, 4, true);
        gp[ecx] = flags.shift(gp[ecx], 2u, 4);
        gp[ebx] = gp[ecx];
        gp[ecx] = flags.right(gp[ecx], 2u, 4, false);
        this->store(0x17603fu, 0x1064u + gp[esp], 4, gp[eax]);
        gp[eax] = flags.logic(0u, 4);
        this->store(0x176048u, 0x1060u + gp[esp], 4, gp[edx]);
        xmm[0] = _mm_xor_ps(xmm[0], xmm[0]);
        gp[edi] = 0x107cu + gp[esp];
        rep_stosd(0x176059u);
        xmm[1] = _mm_set_ss(as_f32(this->read(0x17605bu, logic::globals::kDefaultDepthFloat, 4)));
        gp[ecx] = flags.logic(gp[ebx] & 3u, 4);
        rep_stosb(0x176068u);

        gp[ecx] = this->read(0x17606au, 0x9cu + gp[edx], 4);
        gp[ebx] = this->read(0x176070u, 0xcu + gp[esp], 4);
        gp[ecx] = flags.plus(gp[ecx], 0x1fu, 4);
        gp[ecx] = flags.right(gp[ecx], 5u, 4, true);
        gp[ecx] = flags.shift(gp[ecx], 2u, 4);
        gp[edx] = gp[ecx];
        gp[ecx] = flags.right(gp[ecx], 2u, 4, false);
        gp[eax] = flags.logic(0u, 4);
        gp[edi] = 0x220u + gp[esp];
        rep_stosd(0x17608bu);
        gp[ecx] = flags.logic(gp[edx] & 3u, 4);
        rep_stosb(0x176092u);

        gp[eax] = this->read(0x176094u, 0x10u + gp[esp], 4);
        gp[ecx] = this->read(0x176098u, 0x10u + gp[ebp], 4);
        this->push(0x17609bu, gp[eax]);
        this->push(0x17609cu, gp[ecx]);
        gp[eax] = 0x100c8u + gp[esp];
        this->store(0x1760a4u, 0x100c8u + gp[esp], 4, gp[esi]);
        this->store(0x1760abu, 0x16cccu + gp[esp], 4, gp[esi]);
        this->store(0x1760b2u, 0x60c4u + gp[esp], 4, gp[esi]);
        this->store(0x1760b9u, 0x1074u + gp[esp], 4, as_u32(_mm_cvtss_f32(xmm[0])));
        this->store(0x1760c2u, 0x1078u + gp[esp], 4, as_u32(_mm_cvtss_f32(xmm[0])));
        this->store(0x1760cbu, 0x107cu + gp[esp], 4, as_u32(_mm_cvtss_f32(xmm[1])));
        this->store(0x1760d4u, 0x1080u + gp[esp], 4, as_u32(_mm_cvtss_f32(xmm[0])));
        this->store(0x1760ddu, 0x20u + gp[esp], 4, gp[esi]);
        this->call_routed(route, 0x1760e1u, 0x1760e6u, logic::kAllocNodeTarget);

        gp[edx] = 0x220u + gp[esp];
        gp[esi] = gp[eax];
        gp[eax] = this->read(0x1760efu, 0x10u + gp[ebp], 4);
        this->call_routed(route, 0x1760f2u, 0x1760f7u, logic::kBucketInsertTarget);

        gp[edi] = this->read(0x1760f7u, 0x10u + gp[esp], 4);
        gp[edx] = 0x1060u + gp[esp];
        this->push(0x176102u, gp[edx]);
        gp[eax] = 0x1cu + gp[esp];
        this->push(0x176107u, gp[eax]);
        gp[ecx] = 0x228u + gp[esp];
        this->push(0x17610fu, gp[ecx]);
        gp[edx] = 0x100ccu + gp[esp];
        this->push(0x176117u, gp[edx]);
        this->push(0x176118u, gp[edi]);
        this->store(0x176119u, 0x30u + gp[esp], 4, 1u);
        this->store(0x176121u, 0x34u + gp[esp], 2, gp[esi] & 0xffffu);
        this->call_routed(route, 0x176126u, 0x17612bu, logic::kExpandBfsTarget);

        gp[eax] = 0x100c0u + gp[esp];
        this->push(0x176132u, gp[eax]);
        gp[esi] = 0x224u + gp[esp];
        this->call_routed(route, 0x17613au, 0x17613fu, logic::kMergeBoundsTarget);

        gp[ecx] = this->read(0x17613fu, 0x14u + gp[ebp], 4);
        gp[edx] = this->read(0x176142u, 0xcu + gp[ebp], 4);
        this->push(0x176145u, gp[ecx]);
        this->push(0x176146u, gp[edi]);
        this->push(0x176147u, gp[edx]);
        gp[eax] = 0x86cu + gp[esp];
        this->push(0x17614fu, gp[eax]);
        gp[ebx] = 0x100d0u + gp[esp];
        gp[edi] = gp[esi];
        this->call_routed(route, 0x176159u, 0x17615eu, logic::kTraverseNodesTarget);
    }

    bool advance_portal_index() {
        auto &gp = this->gp;
        auto &flags = this->flags;
        gp[eax] = this->read(0x17615eu, 0x10u + gp[esp], 4);
        gp[edx] = this->read(0x176162u, 0xcu + gp[esp], 4);
        gp[eax] = flags.increment(gp[eax], 4, false);
        this->store(0x176167u, 0x10u + gp[esp], 4, gp[eax]);
        gp[ecx] = this->read(0x17616bu, 8u + gp[ebp], 4);
        gp[edx] = flags.plus(gp[edx], logic::kPortalRecStride, 4);
        flags.minus(gp[eax], gp[ecx], 4);
        this->store(0x176176u, 0xcu + gp[esp], 4, gp[edx]);
        return flags.sf != flags.of;
    }

    void reload_out_set_after_loop() {
        this->gp[ebx] = this->read(0x176180u, 0x14u + this->gp[ebp], 4);
    }

    void sort_clusters_and_epilogue() {
        auto &gp = this->gp;
        gp[eax] = sign_extend16(this->read(0x176183u, 0xa6cu + gp[ebx], 2));
        this->push(0x17618au, gp[ebx]);
        this->push(0x17618bu, logic::globals::kClusterCompareFn);
        gp[edx] = 0x1cu + gp[esp];
        gp[ecx] = 0x1770u + gp[ebx];
        this->push(0x17619au, gp[edx]);
        this->call_routed(route, 0x17619bu, 0x1761a0u, logic::globals::kQuicksortTarget);
        gp[edi] = this->pop(0x1761a0u);
        gp[esi] = this->pop(0x1761a1u);
        gp[ebx] = this->pop(0x1761a2u);
        gp[esp] = gp[ebp];
        gp[ebp] = this->pop(0x1761a5u);
    }

    void run() {
        const auto outcome = logic::light_portal_build_visibility_set::build(*this);
        this->reached(unsigned(outcome));
        this->ret(0x1761a6u, 16u);
        this->publish(0x1761a6u);
    }
};

template<class State, class Reference, class Route>
inline bool bridge(State &s, Reference &&reference, Route &&route) {
    return run_owner(
        s, 0x175f90u, 0x1761a6u, reference_mode(), verify_mode(), coverage(), summary(),
        std::forward<Reference>(reference),
        [&](State &v, std::uint32_t *c, Trace<State> *t) {
            return Adapter<State, std::decay_t<Route>>{v, c, t, route};
        });
}
} // namespace halo2::native_light_portal_build_visibility_set_detail
