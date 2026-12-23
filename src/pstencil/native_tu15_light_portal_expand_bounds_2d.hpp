#pragma once
// Boundary adapter for 2D bounding box expansion from vertex array, 121FB0
// (native_tu15_light_portal_expand_bounds_2d_systems.hpp).
// ABI: custom register call (EAX=bounds[4], ESI=vec2[], EBX=count), RET 0.
// HALO2_REFERENCE_LIGHT_PORTAL_EXPAND_BOUNDS_2D=1 restores the translated body.
// HALO2_VERIFY_LIGHT_PORTAL_EXPAND_BOUNDS_2D=1 records the native run and replays
// the unmodified translated body against it.
#include "pstencil/native_tu15_light_portal_expand_bounds_2d_systems.hpp"
#include "gameplay/native_tu15_small_queries_common.hpp"
#include <bit>
#include <cstdint>
#include <xmmintrin.h>

namespace halo2::native_light_portal_expand_bounds_2d_detail {
using native_object_tick_detail::Trace;
using namespace native_object_tick_detail::boundary;
using native_small_queries_detail::flag;
using native_small_queries_detail::VerifySummary;
using native_small_queries_detail::run_owner;
namespace logic = halo2::native_light_portal_expand_bounds_2d;
using Outcome = logic::light_portal_expand_bounds_2d::Outcome;

inline bool reference_mode() {
    static const bool v = flag("HALO2_REFERENCE_LIGHT_PORTAL_EXPAND_BOUNDS_2D");
    return v;
}
inline bool verify_mode() {
    static const bool v = flag("HALO2_VERIFY_LIGHT_PORTAL_EXPAND_BOUNDS_2D");
    return v;
}
enum Branch : unsigned {
    empty_or_nonpositive,
    scalar_only,
    unrolled_exact,
    unrolled_with_tail,
    branch_count,
};
static_assert(unsigned(Outcome::unrolled_with_tail) + 1u == Branch::branch_count);
inline std::atomic<std::uint64_t> &coverage() { static std::atomic<std::uint64_t> v{0}; return v; }
inline VerifySummary &summary() { static VerifySummary v{"Light portal expand bounds 2D"}; return v; }

template<class State>
struct Adapter : Port<State> {
    Adapter(State &s, std::uint32_t *c, Trace<State> *t)
        : Port<State>(s, c, t, {}) {}

    static float as_f32(std::uint32_t bits) { return std::bit_cast<float>(bits); }

    void expand_unrolled_point(
        std::uint32_t x_addr, std::uint32_t y_addr,
        std::uint32_t pc_minx_r1, std::uint32_t pc_minx_r2, std::uint32_t pc_minx_l, std::uint32_t pc_minx_s,
        std::uint32_t pc_maxx_r1, std::uint32_t pc_maxx_r2, std::uint32_t pc_maxx_l, std::uint32_t pc_maxx_s,
        std::uint32_t pc_miny_r1, std::uint32_t pc_miny_r2, std::uint32_t pc_miny_l, std::uint32_t pc_miny_s,
        std::uint32_t pc_maxy_r1, std::uint32_t pc_maxy_r2, std::uint32_t pc_maxy_l, std::uint32_t pc_maxy_s) {
        auto &gp = this->gp;
        auto &flags = this->flags;
        auto &xmm = this->s.xmm;

        xmm[0] = _mm_set_ss(as_f32(this->read(pc_minx_r1, gp[eax], 4)));
        flags.scalar_compare(xmm[0], _mm_set_ss(as_f32(this->read(pc_minx_r2, x_addr, 4))), false);
        if (!flags.cf && !flags.zf) {
            gp[ebp] = this->read(pc_minx_l, x_addr, 4);
            this->store(pc_minx_s, gp[eax], 4, gp[ebp]);
        }
        xmm[0] = _mm_set_ss(as_f32(this->read(pc_maxx_r1, x_addr, 4)));
        flags.scalar_compare(xmm[0], _mm_set_ss(as_f32(this->read(pc_maxx_r2, 4u + gp[eax], 4))), false);
        if (!flags.cf && !flags.zf) {
            gp[ebp] = this->read(pc_maxx_l, x_addr, 4);
            this->store(pc_maxx_s, 4u + gp[eax], 4, gp[ebp]);
        }
        xmm[0] = _mm_set_ss(as_f32(this->read(pc_miny_r1, 8u + gp[eax], 4)));
        flags.scalar_compare(xmm[0], _mm_set_ss(as_f32(this->read(pc_miny_r2, y_addr, 4))), false);
        if (!flags.cf && !flags.zf) {
            gp[ebp] = this->read(pc_miny_l, y_addr, 4);
            this->store(pc_miny_s, 8u + gp[eax], 4, gp[ebp]);
        }
        xmm[0] = _mm_set_ss(as_f32(this->read(pc_maxy_r1, y_addr, 4)));
        flags.scalar_compare(xmm[0], _mm_set_ss(as_f32(this->read(pc_maxy_r2, 0xcu + gp[eax], 4))), false);
        if (!flags.cf && !flags.zf) {
            gp[ebp] = this->read(pc_maxy_l, y_addr, 4);
            this->store(pc_maxy_s, 0xcu + gp[eax], 4, gp[ebp]);
        }
    }

    bool expand_unrolled_blocks() {
        auto &gp = this->gp;
        auto &flags = this->flags;
        gp[edx] = flags.logic(0u, 4);
        flags.minus(gp[ebx], 4u, 4);
        if (flags.sf != flags.of) return false;
        this->push(0x121fbbu, gp[ebp]);
        this->push(0x121fbcu, gp[edi]);
        gp[edi] = 0xfffffffcu + gp[ebx];
        gp[edi] = flags.right(gp[edi], 2u, 4, false);
        gp[edi] = flags.increment(gp[edi], 4, false);
        gp[ecx] = 0x14u + gp[esi];
        gp[edx] = gp[edi] * 4u;
        do {
            expand_unrolled_point(
                0xffffffecu + gp[ecx], 0xfffffff0u + gp[ecx],
                0x121fd0u, 0x121fd4u, 0x121fdau, 0x121fddu,
                0x121fdfu, 0x121fe4u, 0x121feau, 0x121fedu,
                0x121ff0u, 0x121ff5u, 0x121ffbu, 0x121ffeu,
                0x122001u, 0x122006u, 0x12200cu, 0x12200fu);
            expand_unrolled_point(
                0xfffffff4u + gp[ecx], 0xfffffff8u + gp[ecx],
                0x122012u, 0x122016u, 0x12201cu, 0x12201fu,
                0x122021u, 0x122026u, 0x12202cu, 0x12202fu,
                0x122032u, 0x122037u, 0x12203du, 0x122040u,
                0x122043u, 0x122048u, 0x12204eu, 0x122051u);
            expand_unrolled_point(
                0xfffffffcu + gp[ecx], gp[ecx],
                0x122054u, 0x122058u, 0x12205eu, 0x122061u,
                0x122063u, 0x122068u, 0x12206eu, 0x122071u,
                0x122074u, 0x122079u, 0x12207eu, 0x122080u,
                0x122083u, 0x122087u, 0x12208du, 0x12208fu);
            expand_unrolled_point(
                4u + gp[ecx], 8u + gp[ecx],
                0x122092u, 0x122096u, 0x12209cu, 0x12209fu,
                0x1220a1u, 0x1220a6u, 0x1220acu, 0x1220afu,
                0x1220b2u, 0x1220b7u, 0x1220bdu, 0x1220c0u,
                0x1220c3u, 0x1220c8u, 0x1220ceu, 0x1220d1u);
            gp[ecx] = flags.plus(gp[ecx], 0x20u, 4);
            gp[edi] = flags.increment(gp[edi], 4, true);
        } while (!flags.zf);
        gp[edi] = this->pop(0x1220deu);
        gp[ebp] = this->pop(0x1220dfu);
        return true;
    }

    bool expand_scalar_tail() {
        auto &gp = this->gp;
        auto &flags = this->flags;
        auto &xmm = this->s.xmm;
        flags.minus(gp[edx], gp[ebx], 4);
        if (flags.sf == flags.of) return false;
        do {
            const std::uint32_t x_addr = gp[esi] + gp[edx] * 8u;
            const std::uint32_t y_addr = 4u + gp[esi] + gp[edx] * 8u;
            xmm[0] = _mm_set_ss(as_f32(this->read(0x1220e4u, gp[eax], 4)));
            flags.scalar_compare(xmm[0], _mm_set_ss(as_f32(this->read(0x1220e8u, x_addr, 4))), false);
            if (!flags.cf && !flags.zf) {
                gp[ecx] = this->read(0x1220eeu, x_addr, 4);
                this->store(0x1220f1u, gp[eax], 4, gp[ecx]);
            }
            xmm[0] = _mm_set_ss(as_f32(this->read(0x1220f3u, x_addr, 4)));
            flags.scalar_compare(xmm[0], _mm_set_ss(as_f32(this->read(0x1220f8u, 4u + gp[eax], 4))), false);
            if (!flags.cf && !flags.zf) {
                gp[ecx] = this->read(0x1220feu, x_addr, 4);
                this->store(0x122101u, 4u + gp[eax], 4, gp[ecx]);
            }
            xmm[0] = _mm_set_ss(as_f32(this->read(0x122104u, 8u + gp[eax], 4)));
            flags.scalar_compare(xmm[0], _mm_set_ss(as_f32(this->read(0x122109u, y_addr, 4))), false);
            if (!flags.cf && !flags.zf) {
                gp[ecx] = this->read(0x122110u, y_addr, 4);
                this->store(0x122114u, 8u + gp[eax], 4, gp[ecx]);
            }
            xmm[0] = _mm_set_ss(as_f32(this->read(0x122117u, y_addr, 4)));
            flags.scalar_compare(xmm[0], _mm_set_ss(as_f32(this->read(0x12211du, 0xcu + gp[eax], 4))), false);
            if (!flags.cf && !flags.zf) {
                gp[ecx] = this->read(0x122123u, y_addr, 4);
                this->store(0x122127u, 0xcu + gp[eax], 4, gp[ecx]);
            }
            gp[edx] = flags.increment(gp[edx], 4, false);
            flags.minus(gp[edx], gp[ebx], 4);
        } while (flags.sf != flags.of);
        return true;
    }

    void run() {
        const auto outcome = logic::light_portal_expand_bounds_2d::expand(*this);
        this->reached(unsigned(outcome));
        this->ret(0x12212fu, 0u);
        this->publish(0x12212fu);
    }
};

template<class State, class Reference>
inline bool bridge(State &s, Reference &&reference) {
    return run_owner(
        s, 0x121fb0u, 0x12212fu, reference_mode(), verify_mode(), coverage(), summary(),
        std::forward<Reference>(reference),
        [&](State &v, std::uint32_t *c, Trace<State> *t) {
            return Adapter<State>{v, c, t};
        });
}
} // namespace halo2::native_light_portal_expand_bounds_2d_detail
