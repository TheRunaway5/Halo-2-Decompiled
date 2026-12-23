#pragma once
// Boundary adapter for portal volume intersection collector, 135290
// (native_tu15_light_portal_collect_intersections_systems.hpp).
// ABI: custom register + stdcall (ECX=idx_a, ESI=collector, EDI=layer, 5 stack args), RET 20.
// HALO2_REFERENCE_LIGHT_PORTAL_COLLECT_INTERSECTIONS=1 restores the translated body.
// HALO2_VERIFY_LIGHT_PORTAL_COLLECT_INTERSECTIONS=1 records the native run and replays
// the unmodified translated body against it.
#include "pstencil/native_tu15_light_portal_collect_intersections_systems.hpp"
#include "gameplay/native_tu15_small_queries_common.hpp"
#include <cstdint>

namespace halo2::native_light_portal_collect_intersections_detail {
using native_object_tick_detail::Trace;
using namespace native_object_tick_detail::boundary;
using native_small_queries_detail::flag;
using native_small_queries_detail::VerifySummary;
using native_small_queries_detail::run_owner;
namespace logic = halo2::native_light_portal_collect_intersections;
using Outcome = logic::light_portal_collect_intersections::Outcome;

inline bool reference_mode() {
    static const bool v = flag("HALO2_REFERENCE_LIGHT_PORTAL_COLLECT_INTERSECTIONS");
    return v;
}
inline bool verify_mode() {
    static const bool v = flag("HALO2_VERIFY_LIGHT_PORTAL_COLLECT_INTERSECTIONS");
    return v;
}
enum Branch : unsigned {
    empty_outer,
    empty_inner,
    overflow_early_exit,
    completed_no_hits,
    completed_with_hits,
    branch_count,
};
static_assert(unsigned(Outcome::completed_with_hits) + 1u == Branch::branch_count);
inline std::atomic<std::uint64_t> &coverage() { static std::atomic<std::uint64_t> v{0}; return v; }
inline VerifySummary &summary() { static VerifySummary v{"Light portal collect intersections"}; return v; }

template<class State, class IntersectFn>
struct Adapter : Port<State> {
    IntersectFn &intersect_fn;
    std::uint32_t ret_pc = 0x1353f5u;

    Adapter(State &s, std::uint32_t *c, Trace<State> *t, IntersectFn &fn)
        : Port<State>(s, c, t, {}), intersect_fn(fn) {}

    static std::uint32_t sign_extend16(std::uint32_t v) {
        return std::uint32_t(std::int32_t(std::int16_t(v & 0xffffu)));
    }

    bool begin_collect() {
        auto &gp = this->gp;
        auto &flags = this->flags;
        gp[esp] = flags.minus(gp[esp], logic::kFrameBytes, 4);
        gp[eax] = this->read(0x135293u, 0x14u + gp[esp], 4);
        gp[edx] = this->read(0x135297u, logic::kSortedIndicesOffset + gp[eax] + gp[ecx] * 4u, 4);
        gp[ecx] = this->read(0x13529eu, 0x18u + gp[esp], 4);
        gp[edx] = flags.product(gp[edx], logic::kClusterRecordStride);
        gp[eax] = logic::kClusterRecordsOffset + gp[edx] + gp[eax];
        gp[edx] = this->read(0x1352acu, 0x1cu + gp[esp], 4);
        this->store(0x1352b0u, 4u + gp[esp], 4, gp[eax]);
        gp[eax] = this->read(0x1352b4u, logic::kSortedIndicesOffset + gp[ecx] + gp[edx] * 4u, 4);
        gp[eax] = flags.product(gp[eax], logic::kClusterRecordStride);
        this->push(0x1352beu, gp[ebx]);
        gp[ebx] = logic::kClusterRecordsOffset + gp[eax] + gp[ecx];
        gp[eax] = flags.logic(0u, 4);
        flags.minus(this->read(0x1352c8u, 2u + gp[ebx] + gp[edi] * 2u, 2), gp[eax] & 0xffffu, 2);
        this->push(0x1352cdu, gp[ebp]);
        this->store(0x1352ceu, 0x24u + gp[esp], 1, 0u);
        this->store(0x1352d3u, 0x10u + gp[esp], 4, gp[eax]);
        if (!flags.zf && (flags.sf == flags.of)) return true;
        set_low_byte(gp[eax], this->read(0x1352d9u, 0x24u + gp[esp], 1));
        gp[ebp] = this->pop(0x1352ddu);
        gp[ebx] = this->pop(0x1352deu);
        gp[esp] = flags.plus(gp[esp], logic::kFrameBytes, 4);
        ret_pc = 0x1352e2u;
        return false;
    }

    void reload_outer_state() {
        this->gp[ecx] = this->read(0x1352e5u, 0x20u + this->gp[esp], 4);
    }

    bool begin_inner_loop() {
        auto &gp = this->gp;
        auto &flags = this->flags;
        gp[edx] = sign_extend16(this->read(0x1352f0u, 0xeu + gp[ebx] + gp[edi] * 2u, 2));
        gp[ebp] = this->read(0x1352f5u, 0xcu + gp[esp], 4);
        gp[edx] = flags.plus(gp[edx], gp[eax], 4);
        gp[edx] = flags.product(gp[edx], logic::kVolumeStride);
        gp[edx] = logic::kVolumeArrayOffset + gp[edx] + gp[ecx];
        gp[ecx] = this->read(0x135308u, 0x28u + gp[esp], 4);
        flags.minus(this->read(0x13530cu, 2u + gp[ebp] + gp[ecx] * 2u, 2), 0u, 2);
        this->store(0x135312u, 0x14u + gp[esp], 4, gp[edx]);
        this->store(0x135316u, 8u + gp[esp], 4, 0u);
        return !flags.zf && (flags.sf == flags.of);
    }

    void reload_inner_state() {
        this->gp[edx] = this->read(0x135326u, 0x14u + this->gp[esp], 4);
    }

    bool collector_at_capacity() {
        auto &gp = this->gp;
        auto &flags = this->flags;
        gp[eax] = this->read(0x135330u, 0xcu + gp[esp], 4);
        gp[ecx] = sign_extend16(this->read(0x135334u, 0xeu + gp[eax], 2));
        gp[eax] = this->read(0x135338u, 8u + gp[esp], 4);
        gp[ebp] = this->read(0x13533cu, 0x2cu + gp[esp], 4);
        gp[ecx] = flags.plus(gp[ecx], gp[eax], 4);
        gp[eax] = this->read(0x135342u, 0x1cu + gp[esp], 4);
        gp[ecx] = flags.product(gp[ecx], logic::kVolumeStride);
        gp[ecx] = logic::kVolumeArrayOffset + gp[ecx] + gp[eax];
        gp[eax] = this->read(0x135353u, gp[esi], 4);
        flags.minus(gp[eax], gp[ebp], 4);
        return flags.sf == flags.of;
    }

    bool intersect_pair_and_record() {
        auto &gp = this->gp;
        auto &flags = this->flags;
        gp[ebp] = this->read(0x13535du, 0x34u + gp[esi], 4);
        gp[eax] = flags.product(gp[eax], logic::kResultStride);
        gp[eax] = flags.plus(gp[eax], gp[ebp], 4);
        this->push(0x135368u, 0u);
        gp[ebp] = gp[eax];
        gp[eax] = this->read(0x13536cu, 0x24u + gp[esp], 4);
        this->push(0x135370u, gp[ebp]);
        this->push(0x135371u, gp[edx]);
        gp[edx] = this->read(0x135372u, gp[edx], 4);
        gp[edx] = flags.product(gp[edx], logic::kPortalRecStride);
        gp[edx] = 4u + gp[edx] + gp[eax];
        this->push(0x13537eu, gp[edx]);
        this->call(0x13537fu, 0x135384u, logic::kIntersectVolumesTarget, intersect_fn);
        flags.logic(gp[eax] & 0xffu, 1);
        if (flags.zf) return false;
        gp[eax] = this->read(0x135388u, gp[esi], 4);
        gp[ecx] = 1u + gp[eax];
        this->store(0x13538du, gp[esi], 4, gp[ecx]);
        gp[edx] = sign_extend16(this->read(0x13538fu, 0xeu + gp[ebx] + gp[edi] * 2u, 2));
        gp[edx] = flags.plus(gp[edx], this->read(0x135394u, 0x10u + gp[esp], 4), 4);
        this->store(0x135398u, 0x94u + gp[ebp], 4, gp[edx]);
        this->store(0x13539eu, 0x98u + gp[ebp], 4, gp[edi]);
        flags.minus(this->read(0x1353a4u, 0x1cu + gp[esi] + gp[edi] * 4u, 4), 0xffffffffu, 4);
        if (flags.zf) {
            this->store(0x1353abu, 0x1cu + gp[esi] + gp[edi] * 4u, 4, gp[eax]);
        }
        const std::uint32_t cnt = this->read(0x1353afu, 4u + gp[esi] + gp[edi] * 4u, 4);
        this->store(0x1353afu, 4u + gp[esi] + gp[edi] * 4u, 4, flags.increment(cnt, 4, false));
        this->store(0x1353b3u, 0x24u + gp[esp], 1, 1u);
        return true;
    }

    bool advance_inner() {
        auto &gp = this->gp;
        auto &flags = this->flags;
        gp[ecx] = this->read(0x1353b8u, 0xcu + gp[esp], 4);
        gp[edx] = this->read(0x1353bcu, 0x28u + gp[esp], 4);
        gp[eax] = this->read(0x1353c0u, 8u + gp[esp], 4);
        gp[ecx] = sign_extend16(this->read(0x1353c4u, 2u + gp[ecx] + gp[edx] * 2u, 2));
        gp[eax] = flags.increment(gp[eax], 4, false);
        flags.minus(gp[eax], gp[ecx], 4);
        this->store(0x1353ccu, 8u + gp[esp], 4, gp[eax]);
        return flags.sf != flags.of;
    }

    void finish_inner_loop() {
        this->gp[eax] = this->read(0x1353d6u, 0x10u + this->gp[esp], 4);
    }

    bool advance_outer() {
        auto &gp = this->gp;
        auto &flags = this->flags;
        gp[edx] = sign_extend16(this->read(0x1353dau, 2u + gp[ebx] + gp[edi] * 2u, 2));
        gp[eax] = flags.increment(gp[eax], 4, false);
        flags.minus(gp[eax], gp[edx], 4);
        this->store(0x1353e2u, 0x10u + gp[esp], 4, gp[eax]);
        return flags.sf != flags.of;
    }

    void finish_normal() {
        auto &gp = this->gp;
        set_low_byte(gp[eax], this->read(0x1353ecu, 0x24u + gp[esp], 1));
        gp[ebp] = this->pop(0x1353f0u);
        gp[ebx] = this->pop(0x1353f1u);
        gp[esp] = this->flags.plus(gp[esp], logic::kFrameBytes, 4);
        ret_pc = 0x1353f5u;
    }

    void finish_overflow() {
        auto &gp = this->gp;
        gp[ebp] = this->pop(0x1353f8u);
        set_low_byte(gp[eax], this->flags.logic(0u, 1));
        gp[ebx] = this->pop(0x1353fbu);
        gp[esp] = this->flags.plus(gp[esp], logic::kFrameBytes, 4);
        ret_pc = 0x1353ffu;
    }

    void run() {
        const auto outcome = logic::light_portal_collect_intersections::collect(*this);
        this->reached(unsigned(outcome));
        this->ret(ret_pc, 20u);
        this->publish(ret_pc);
    }
};

template<class State, class Reference, class IntersectFn>
inline bool bridge(State &s, Reference &&reference, IntersectFn &&intersect_fn) {
    return run_owner(
        s, 0x135290u, 0x1353ffu, reference_mode(), verify_mode(), coverage(), summary(),
        std::forward<Reference>(reference),
        [&](State &v, std::uint32_t *c, Trace<State> *t) {
            return Adapter<State, std::decay_t<IntersectFn>>{v, c, t, intersect_fn};
        });
}
} // namespace halo2::native_light_portal_collect_intersections_detail
