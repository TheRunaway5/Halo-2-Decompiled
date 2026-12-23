#pragma once
// Boundary adapter for 2D convex hull deduplicate & emit, 243040
// (native_tu15_light_portal_build_hull_2d_systems.hpp).
// ABI: custom register + stdcall (EAX=count, EDX=vec2[], [ESP+4]=out_vec2[]), RET 4.
// HALO2_REFERENCE_LIGHT_PORTAL_BUILD_HULL_2D=1 restores the translated body.
// HALO2_VERIFY_LIGHT_PORTAL_BUILD_HULL_2D=1 records the native run and replays
// the unmodified translated body against it.
#include "pstencil/native_tu15_light_portal_build_hull_2d_systems.hpp"
#include "gameplay/native_tu15_small_queries_common.hpp"
#include <bit>
#include <cmath>
#include <cstdint>

namespace halo2::native_light_portal_build_hull_2d_detail {
using native_object_tick_detail::Trace;
using namespace native_object_tick_detail::boundary;
using native_small_queries_detail::flag;
using native_small_queries_detail::VerifySummary;
using native_small_queries_detail::run_owner;
namespace logic = halo2::native_light_portal_build_hull_2d;
using Outcome = logic::light_portal_build_hull_2d::Outcome;

inline bool reference_mode() {
    static const bool v = flag("HALO2_REFERENCE_LIGHT_PORTAL_BUILD_HULL_2D");
    return v;
}
inline bool verify_mode() {
    static const bool v = flag("HALO2_VERIFY_LIGHT_PORTAL_BUILD_HULL_2D");
    return v;
}
enum Branch : unsigned {
    single_or_empty_input,
    hull_degenerate,
    hull_valid_no_dedup,
    hull_valid_with_dedup,
    clamped_over_max,
    branch_count,
};
static_assert(unsigned(Outcome::clamped_over_max) + 1u == Branch::branch_count);
inline std::atomic<std::uint64_t> &coverage() { static std::atomic<std::uint64_t> v{0}; return v; }
inline VerifySummary &summary() { static VerifySummary v{"Light portal build hull 2D"}; return v; }

template<class State, class HullFn>
struct Adapter : Port<State> {
    HullFn &hull_fn;
    std::uint32_t ret_pc = 0x24313au;

    Adapter(State &s, std::uint32_t *c, Trace<State> *t, HullFn &hf)
        : Port<State>(s, c, t, {}), hull_fn(hf) {}

    static float as_f32(std::uint32_t bits) { return std::bit_cast<float>(bits); }
    static long double ext_f32(std::uint32_t bits) { return static_cast<long double>(as_f32(bits)); }
    static std::uint32_t sign_extend16(std::uint32_t v) {
        return std::uint32_t(std::int32_t(std::int16_t(v & 0xffffu)));
    }

    bool copy_points_to_stack() {
        auto &gp = this->gp;
        auto &flags = this->flags;
        gp[esp] = flags.minus(gp[esp], logic::kFrameBytes, 4);
        this->push(0x243046u, gp[ebx]);
        gp[ebx] = gp[eax];
        flags.minus(gp[ebx], logic::kMaxPoints, 4);
        this->push(0x24304cu, gp[esi]);
        this->push(0x24304du, gp[edi]);
        gp[eax] = logic::kMaxPoints;
        bool clamped = true;
        if (flags.zf || (flags.sf != flags.of)) {
            gp[eax] = gp[ebx];
            clamped = false;
        }
        gp[ecx] = gp[eax] + gp[eax];
        gp[eax] = sign_extend16(gp[ebx]);
        gp[esi] = gp[edx];
        gp[edi] = 0xcu + gp[esp];
        const std::uint32_t d4 = (this->s.other_flags & 0x400u) ? 0xfffffffcu : 4u;
        while (gp[ecx]) {
            const std::uint32_t x = this->read(0x243063u, gp[esi], 4);
            this->store(0x243063u, gp[edi], 4, x);
            gp[esi] += d4;
            gp[edi] += d4;
            --gp[ecx];
        }
        return clamped;
    }

    bool has_at_least_two_points() {
        this->gp[ecx] = 0xffffffffu + this->gp[eax];
        this->flags.logic(this->gp[ecx], 4);
        return !this->flags.zf && (this->flags.sf == this->flags.of);
    }

    bool deduplicate_points() {
        auto &gp = this->gp;
        auto &flags = this->flags;
        auto &fp = this->s.fp;
        bool removed = false;
        gp[edi] = flags.logic(0u, 4);
        gp[esi] = 1u;
        this->push(0x243073u, gp[ebp]);
        do {
            flags.minus(gp[esi], gp[eax], 4);
            gp[edx] = gp[esi];
            if (flags.sf != flags.of) {
                gp[ecx] = 0x18u + gp[esp] + gp[edi];
                do {
                    fp.push(ext_f32(this->read(0x243080u, 0x10u + gp[esp] + gp[edi], 4)));
                    fp.status &= ~0x200u;
                    fp.st(0) = physics_step_detail::sub(fp.st(0), ext_f32(this->read(0x243084u, gp[ecx], 4)));
                    fp.st(0) = std::fabs(fp.st(0));
                    fp.status &= ~0x200u;
                    fp.push(ext_f32(this->read(0x243088u, logic::globals::kEpsilonFloat, 4)));
                    fp.status &= ~0x200u;
                    this->s.flags = flags;
                    this->s.compare_and_pop(fp.st(1));
                    flags = this->s.flags;
                    fp.status &= ~0x200u;
                    fp.pop();
                    if (!flags.cf && !flags.zf) {
                        fp.push(ext_f32(this->read(0x243094u, 0x14u + gp[esp] + gp[edi], 4)));
                        fp.status &= ~0x200u;
                        fp.st(0) = physics_step_detail::sub(fp.st(0), ext_f32(this->read(0x243098u, 4u + gp[ecx], 4)));
                        fp.st(0) = std::fabs(fp.st(0));
                        fp.status &= ~0x200u;
                        fp.push(ext_f32(this->read(0x24309du, logic::globals::kEpsilonFloat, 4)));
                        fp.status &= ~0x200u;
                        this->s.flags = flags;
                        this->s.compare_and_pop(fp.st(1));
                        flags = this->s.flags;
                        fp.status &= ~0x200u;
                        fp.pop();
                        if (!flags.cf && !flags.zf) {
                            gp[ebp] = this->read(0x2430a9u, 8u + gp[esp] + gp[eax] * 8u, 4);
                            this->store(0x2430adu, gp[ecx], 4, gp[ebp]);
                            gp[eax] = this->read(0x2430afu, 0xcu + gp[esp] + gp[eax] * 8u, 4);
                            this->store(0x2430b3u, 4u + gp[ecx], 4, gp[eax]);
                            gp[ebx] = flags.increment(gp[ebx], 4, true);
                            removed = true;
                        }
                    }
                    gp[eax] = sign_extend16(gp[ebx]);
                    gp[edx] = flags.increment(gp[edx], 4, false);
                    gp[ecx] = flags.plus(gp[ecx], 8u, 4);
                    flags.minus(gp[edx], gp[eax], 4);
                } while (flags.sf != flags.of);
            }
            gp[eax] = sign_extend16(gp[ebx]);
            gp[esi] = flags.increment(gp[esi], 4, false);
            gp[ecx] = 0xffffffffu + gp[esi];
            gp[edx] = 0xffffffffu + gp[eax];
            gp[edi] = flags.plus(gp[edi], 8u, 4);
            flags.minus(gp[ecx], gp[edx], 4);
        } while (flags.sf != flags.of);
        gp[ebp] = this->pop(0x2430d3u);
        return removed;
    }

    bool compute_and_emit_hull() {
        auto &gp = this->gp;
        auto &flags = this->flags;
        gp[eax] = 0x18cu + gp[esp];
        this->push(0x2430dbu, gp[eax]);
        gp[ecx] = 0x10u + gp[esp];
        this->push(0x2430e0u, gp[ecx]);
        this->push(0x2430e1u, gp[ebx]);
        this->call(0x2430e2u, 0x2430e7u, logic::kHullIndicesTarget, hull_fn);
        flags.minus(gp[eax] & 0xffffu, 3u, 2);
        if (flags.sf != flags.of) {
            gp[eax] = flags.logic(0u, 4);
            ret_pc = 0x24313au;
            gp[edi] = this->pop(0x24312eu);
            gp[esi] = this->pop(0x24312fu);
            gp[eax] = sign_extend16(gp[eax]);
            gp[ebx] = this->pop(0x243133u);
            gp[esp] = flags.plus(gp[esp], logic::kFrameBytes, 4);
            return false;
        }
        gp[esi] = sign_extend16(gp[eax]);
        gp[ecx] = flags.logic(0u, 4);
        flags.logic(gp[esi], 4);
        if (flags.zf || (flags.sf != flags.of)) {
            ret_pc = 0x24313au;
            gp[edi] = this->pop(0x24312eu);
            gp[esi] = this->pop(0x24312fu);
            gp[eax] = sign_extend16(gp[eax]);
            gp[ebx] = this->pop(0x243133u);
            gp[esp] = flags.plus(gp[esp], logic::kFrameBytes, 4);
            return false;
        }
        gp[edx] = this->read(0x2430f6u, 0x1f0u + gp[esp], 4);
        do {
            gp[edi] = sign_extend16(this->read(0x243100u, 0x18cu + gp[esp] + gp[ecx] * 2u, 2));
            gp[ebx] = this->read(0x243108u, 0xcu + gp[esp] + gp[edi] * 8u, 4);
            gp[edi] = this->read(0x24310cu, 0x10u + gp[esp] + gp[edi] * 8u, 4);
            this->store(0x243110u, gp[edx], 4, gp[ebx]);
            this->store(0x243112u, 4u + gp[edx], 4, gp[edi]);
            gp[ecx] = flags.increment(gp[ecx], 4, false);
            gp[edx] = flags.plus(gp[edx], 8u, 4);
            flags.minus(gp[ecx], gp[esi], 4);
        } while (flags.sf != flags.of);
        ret_pc = 0x243129u;
        gp[edi] = this->pop(0x24311du);
        gp[esi] = this->pop(0x24311eu);
        gp[eax] = sign_extend16(gp[eax]);
        gp[ebx] = this->pop(0x243122u);
        gp[esp] = flags.plus(gp[esp], logic::kFrameBytes, 4);
        return true;
    }

    void run() {
        const auto outcome = logic::light_portal_build_hull_2d::build(*this);
        this->reached(unsigned(outcome));
        this->ret(ret_pc, 4u);
        this->publish(ret_pc);
    }
};

template<class State, class Reference, class HullFn>
inline bool bridge(State &s, Reference &&reference, HullFn &&hull_fn) {
    return run_owner(
        s, 0x243040u, 0x24313au, reference_mode(), verify_mode(), coverage(), summary(),
        std::forward<Reference>(reference),
        [&](State &v, std::uint32_t *c, Trace<State> *t) {
            return Adapter<State, std::decay_t<HullFn>>{v, c, t, hull_fn};
        });
}
} // namespace halo2::native_light_portal_build_hull_2d_detail
