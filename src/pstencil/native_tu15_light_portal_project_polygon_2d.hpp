#pragma once
// Boundary adapter for 3D-to-2D polygon projection wrapper, 242FA0
// (native_tu15_light_portal_project_polygon_2d_systems.hpp).
// ABI: custom register + stdcall (EAX=count, EDI=vec3[], [ESP+4]=out_indices), RET 4.
// HALO2_REFERENCE_LIGHT_PORTAL_PROJECT_POLYGON_2D=1 restores the translated body.
// HALO2_VERIFY_LIGHT_PORTAL_PROJECT_POLYGON_2D=1 records the native run and replays
// the unmodified translated body against it.
#include "pstencil/native_tu15_light_portal_project_polygon_2d_systems.hpp"
#include "gameplay/native_tu15_small_queries_common.hpp"
#include <cstdint>

namespace halo2::native_light_portal_project_polygon_2d_detail {
using native_object_tick_detail::Trace;
using namespace native_object_tick_detail::boundary;
using native_small_queries_detail::flag;
using native_small_queries_detail::VerifySummary;
using native_small_queries_detail::run_owner;
namespace logic = halo2::native_light_portal_project_polygon_2d;
using Outcome = logic::light_portal_project_polygon_2d::Outcome;

inline bool reference_mode() {
    static const bool v = flag("HALO2_REFERENCE_LIGHT_PORTAL_PROJECT_POLYGON_2D");
    return v;
}
inline bool verify_mode() {
    static const bool v = flag("HALO2_VERIFY_LIGHT_PORTAL_PROJECT_POLYGON_2D");
    return v;
}
enum Branch : unsigned {
    empty_or_nonpositive,
    scalar_only,
    unrolled_exact,
    unrolled_with_tail,
    clamped_to_max,
    branch_count,
};
static_assert(unsigned(Outcome::clamped_to_max) + 1u == Branch::branch_count);
inline std::atomic<std::uint64_t> &coverage() { static std::atomic<std::uint64_t> v{0}; return v; }
inline VerifySummary &summary() { static VerifySummary v{"Light portal project polygon 2D"}; return v; }

template<class State, class BuildHullFn>
struct Adapter : Port<State> {
    BuildHullFn &build_hull_fn;
    Adapter(State &s, std::uint32_t *c, Trace<State> *t, BuildHullFn &bf)
        : Port<State>(s, c, t, {}), build_hull_fn(bf) {}

    bool allocate_and_clamp_count() {
        auto &gp = this->gp;
        auto &flags = this->flags;
        gp[esp] = flags.minus(gp[esp], logic::kStackBufferBytes, 4);
        flags.minus(gp[eax], logic::kMaxVertices, 4);
        bool clamped = false;
        if (!flags.zf && (flags.sf == flags.of)) {
            gp[eax] = logic::kMaxVertices;
            clamped = true;
        }
        gp[ecx] = flags.logic(0u, 4);
        flags.minus(gp[eax], 4u, 4);
        this->push(0x242fb5u, gp[esi]);
        return clamped;
    }

    bool copy_unrolled_blocks() {
        auto &gp = this->gp;
        auto &flags = this->flags;
        if (flags.sf != flags.of) return false;
        gp[esi] = 0xfffffffdu + gp[eax];
        gp[edx] = 0xcu + gp[edi];
        this->push(0x242fbeu, gp[ebx]);
        do {
            gp[ebx] = this->read(0x242fc0u, 0xfffffff4u + gp[edx], 4);
            this->store(0x242fc3u, 8u + gp[esp] + gp[ecx] * 8u, 4, gp[ebx]);
            gp[ebx] = this->read(0x242fc7u, 0xfffffff8u + gp[edx], 4);
            this->store(0x242fcau, 0xcu + gp[esp] + gp[ecx] * 8u, 4, gp[ebx]);
            gp[ebx] = this->read(0x242fceu, gp[edx], 4);
            this->store(0x242fd0u, 0x10u + gp[esp] + gp[ecx] * 8u, 4, gp[ebx]);
            gp[ebx] = this->read(0x242fd4u, 4u + gp[edx], 4);
            this->store(0x242fd7u, 0x14u + gp[esp] + gp[ecx] * 8u, 4, gp[ebx]);
            gp[ebx] = this->read(0x242fdbu, 0xcu + gp[edx], 4);
            this->store(0x242fdeu, 0x18u + gp[esp] + gp[ecx] * 8u, 4, gp[ebx]);
            gp[ebx] = this->read(0x242fe2u, 0x10u + gp[edx], 4);
            this->store(0x242fe5u, 0x1cu + gp[esp] + gp[ecx] * 8u, 4, gp[ebx]);
            gp[ebx] = this->read(0x242fe9u, 0x18u + gp[edx], 4);
            this->store(0x242fecu, 0x20u + gp[esp] + gp[ecx] * 8u, 4, gp[ebx]);
            gp[ebx] = this->read(0x242ff0u, 0x1cu + gp[edx], 4);
            this->store(0x242ff3u, 0x24u + gp[esp] + gp[ecx] * 8u, 4, gp[ebx]);
            gp[ecx] = flags.plus(gp[ecx], 4u, 4);
            gp[edx] = flags.plus(gp[edx], 0x30u, 4);
            flags.minus(gp[ecx], gp[esi], 4);
        } while (flags.sf != flags.of);
        gp[ebx] = this->pop(0x243001u);
        return true;
    }

    bool copy_scalar_tail() {
        auto &gp = this->gp;
        auto &flags = this->flags;
        flags.minus(gp[ecx], gp[eax], 4);
        if (flags.sf == flags.of) return false;
        gp[edx] = gp[ecx] + gp[ecx] * 2u;
        gp[edx] = gp[edi] + gp[edx] * 4u;
        do {
            gp[esi] = this->read(0x243010u, gp[edx], 4);
            this->store(0x243012u, 4u + gp[esp] + gp[ecx] * 8u, 4, gp[esi]);
            gp[esi] = this->read(0x243016u, 4u + gp[edx], 4);
            this->store(0x243019u, 8u + gp[esp] + gp[ecx] * 8u, 4, gp[esi]);
            gp[ecx] = flags.increment(gp[ecx], 4, false);
            gp[edx] = flags.plus(gp[edx], 0xcu, 4);
            flags.minus(gp[ecx], gp[eax], 4);
        } while (flags.sf != flags.of);
        return true;
    }

    void invoke_build_hull_and_epilogue() {
        auto &gp = this->gp;
        gp[ecx] = this->read(0x243025u, 0x188u + gp[esp], 4);
        this->push(0x24302cu, gp[ecx]);
        gp[edx] = 8u + gp[esp];
        this->call(0x243031u, 0x243036u, logic::kBuildHull2dTarget, build_hull_fn);
        gp[esi] = this->pop(0x243036u);
        gp[esp] = this->flags.plus(gp[esp], logic::kStackBufferBytes, 4);
    }

    void run() {
        const auto outcome = logic::light_portal_project_polygon_2d::project(*this);
        this->reached(unsigned(outcome));
        this->ret(0x24303du, 4u);
        this->publish(0x24303du);
    }
};

template<class State, class Reference, class BuildHullFn>
inline bool bridge(State &s, Reference &&reference, BuildHullFn &&build_hull_fn) {
    return run_owner(
        s, 0x242fa0u, 0x24303du, reference_mode(), verify_mode(), coverage(), summary(),
        std::forward<Reference>(reference),
        [&](State &v, std::uint32_t *c, Trace<State> *t) {
            return Adapter<State, std::decay_t<BuildHullFn>>{v, c, t, build_hull_fn};
        });
}
} // namespace halo2::native_light_portal_project_polygon_2d_detail
