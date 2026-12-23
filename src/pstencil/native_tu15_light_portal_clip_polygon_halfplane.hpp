#pragma once
// Boundary adapter for 2D polygon half-plane clipper, 243720
// (native_tu15_light_portal_clip_polygon_halfplane_systems.hpp).
// ABI: custom register + stdcall (AX=count, ECX=in_verts, EBX=plane, XMM1=tol, [EBP+8]=max, [EBP+C]=out_verts), RET 8.
// HALO2_REFERENCE_LIGHT_PORTAL_CLIP_POLYGON_HALFPLANE=1 restores the translated body.
// HALO2_VERIFY_LIGHT_PORTAL_CLIP_POLYGON_HALFPLANE=1 records the native run and replays
// the unmodified translated body against it.
#include "pstencil/native_tu15_light_portal_clip_polygon_halfplane_systems.hpp"
#include "gameplay/native_tu15_small_queries_common.hpp"
#include <bit>
#include <cstdint>
#include <xmmintrin.h>

namespace halo2::native_light_portal_clip_polygon_halfplane_detail {
using native_object_tick_detail::Trace;
using namespace native_object_tick_detail::boundary;
using native_small_queries_detail::flag;
using native_small_queries_detail::VerifySummary;
using native_small_queries_detail::run_owner;
namespace logic = halo2::native_light_portal_clip_polygon_halfplane;
using Outcome = logic::light_portal_clip_polygon_halfplane::Outcome;

inline bool reference_mode() {
    static const bool v = flag("HALO2_REFERENCE_LIGHT_PORTAL_CLIP_POLYGON_HALFPLANE");
    return v;
}
inline bool verify_mode() {
    static const bool v = flag("HALO2_VERIFY_LIGHT_PORTAL_CLIP_POLYGON_HALFPLANE");
    return v;
}
enum Branch : unsigned {
    all_inside_direct,
    all_inside_aliased,
    all_outside,
    split_clipped,
    split_with_degenerate_edge_or_cap,
    branch_count,
};
static_assert(unsigned(Outcome::split_with_degenerate_edge_or_cap) + 1u == Branch::branch_count);
inline std::atomic<std::uint64_t> &coverage() { static std::atomic<std::uint64_t> v{0}; return v; }
inline VerifySummary &summary() { static VerifySummary v{"Light portal clip polygon halfplane"}; return v; }

template<class State>
struct Adapter : Port<State> {
    static void set_low_word(std::uint32_t &reg, std::uint32_t v) { reg = (reg & 0xffff0000u) | (v & 0xffffu); }
    std::uint32_t ret_pc = 0x2439d5u;

    Adapter(State &s, std::uint32_t *c, Trace<State> *t)
        : Port<State>(s, c, t, {}) {}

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

    bool prologue_and_copy_if_aliased() {
        auto &gp = this->gp;
        auto &flags = this->flags;
        this->push(0x243720u, gp[ebp]);
        gp[ebp] = gp[esp];
        gp[esp] = flags.logic(gp[esp] & 0xfffffff8u, 4);
        gp[esp] = flags.minus(gp[esp], logic::kFrameBytes, 4);
        this->push(0x24372cu, gp[esi]);
        gp[esi] = gp[ecx];
        flags.minus(gp[esi], this->read(0x24372fu, 0xcu + gp[ebp], 4), 4);
        this->push(0x243732u, gp[edi]);
        if (!flags.zf) return false;
        gp[ecx] = sign_extend16(gp[eax]);
        gp[ecx] = flags.shift(gp[ecx], 3u, 4);
        gp[edx] = gp[ecx];
        gp[ecx] = flags.right(gp[ecx], 2u, 4, false);
        gp[edi] = 0x220u + gp[esp];
        rep_movsd(0x243747u);
        gp[ecx] = flags.logic(gp[edx] & 3u, 4);
        rep_movsb(0x24374eu);
        gp[esi] = 0x220u + gp[esp];
        return true;
    }

    void classify_vertices() {
        auto &gp = this->gp;
        auto &flags = this->flags;
        auto &xmm = this->s.xmm;
        gp[eax] = sign_extend16(gp[eax]);
        gp[edi] = flags.logic(0u, 4);
        gp[edx] = flags.logic(0u, 4);
        gp[ecx] = flags.logic(0u, 4);
        flags.logic(gp[eax], 4);
        if (flags.zf || (flags.sf != flags.of)) return;
        xmm[2] = _mm_xor_ps(xmm[2], xmm[2]);
        do {
            xmm[0] = _mm_set_ss(as_f32(this->read(0x243770u, 4u + gp[esi] + gp[ecx] * 8u, 4)));
            xmm[0] = _mm_mul_ss(xmm[0], _mm_set_ss(as_f32(this->read(0x243776u, 4u + gp[ebx], 4))));
            xmm[3] = _mm_set_ss(as_f32(this->read(0x24377bu, gp[esi] + gp[ecx] * 8u, 4)));
            xmm[3] = _mm_mul_ss(xmm[3], _mm_set_ss(as_f32(this->read(0x243780u, gp[ebx], 4))));
            xmm[0] = _mm_add_ss(xmm[0], xmm[3]);
            xmm[0] = _mm_sub_ss(xmm[0], _mm_set_ss(as_f32(this->read(0x243788u, 8u + gp[ebx], 4))));
            flags.scalar_compare(xmm[0], xmm[1], false);
            if (!flags.cf && !flags.zf) {
                this->store(0x243792u, 0x20u + gp[esp] + gp[ecx] * 4u, 4, 1u);
                gp[edi] = flags.increment(gp[edi], 4, false);
            } else {
                xmm[3] = _mm_sub_ss(xmm[2], xmm[1]);
                flags.scalar_compare(xmm[3], xmm[0], false);
                if (!flags.cf && !flags.zf) {
                    this->store(0x2437a9u, 0x20u + gp[esp] + gp[ecx] * 4u, 4, 0u);
                    gp[edx] = flags.increment(gp[edx], 4, false);
                } else {
                    this->store(0x2437b4u, 0x20u + gp[esp] + gp[ecx] * 4u, 4, 0xffffffffu);
                }
            }
            gp[ecx] = flags.increment(gp[ecx], 4, false);
            flags.minus(gp[ecx], gp[eax], 4);
        } while (flags.sf != flags.of);
    }

    bool no_outside_vertices() {
        this->gp[ecx] = this->flags.logic(0u, 4);
        this->flags.minus(this->gp[edx], this->gp[ecx], 4);
        this->store(0x2437c5u, 0xcu + this->gp[esp], 4, 0u);
        return this->flags.zf;
    }

    void copy_all_and_epilogue() {
        auto &gp = this->gp;
        gp[edi] = this->read(0x2437cfu, 0xcu + gp[ebp], 4);
        gp[ecx] = gp[eax] + gp[eax];
        rep_movsd(0x2437d5u);
        gp[edi] = this->pop(0x2437d7u);
        gp[esi] = this->pop(0x2437d8u);
        gp[esp] = gp[ebp];
        gp[ebp] = this->pop(0x2437dbu);
        ret_pc = 0x2437dcu;
    }

    bool no_inside_vertices() {
        this->flags.minus(this->gp[edi], this->gp[ecx], 4);
        return this->flags.zf;
    }

    void return_zero_and_epilogue() {
        auto &gp = this->gp;
        set_low_word(gp[eax], this->flags.logic(0u, 2));
        gp[edi] = this->pop(0x2437e6u);
        gp[esi] = this->pop(0x2437e7u);
        gp[esp] = gp[ebp];
        gp[ebp] = this->pop(0x2437eau);
        ret_pc = 0x2437ebu;
    }

    bool clip_edges_and_epilogue() {
        auto &gp = this->gp;
        auto &flags = this->flags;
        auto &xmm = this->s.xmm;
        bool hit_guard = false;
        flags.minus(gp[eax], gp[ecx], 4);
        if (!flags.zf && (flags.sf == flags.of)) {
            xmm[4] = _mm_set_ss(as_f32(this->read(0x2437f6u, logic::globals::kNegEpsilonFloat, 4)));
            xmm[5] = _mm_set_ss(as_f32(this->read(0x2437feu, logic::globals::kPosEpsilonFloat, 4)));
            gp[edi] = 0xfffffffcu + gp[eax] * 4u;
            this->store(0x24380du, 0x18u + gp[esp], 4, gp[edi]);
            gp[edi] = this->read(0x243811u, 0xcu + gp[ebp], 4);
            this->store(0x243814u, 0x10u + gp[esp], 4, gp[ecx]);
            this->store(0x243818u, 0x14u + gp[esp], 4, gp[ecx]);
            gp[edx] = 0xfffffff8u + gp[eax] * 8u;
            gp[ecx] = gp[esi];
            this->store(0x243825u, 0x1cu + gp[esp], 4, gp[eax]);
            do {
                gp[eax] = this->read(0x243830u, 0x14u + gp[esp], 4);
                gp[eax] = this->read(0x243834u, 0x20u + gp[esp] + gp[eax], 4);
                flags.logic(gp[eax], 4);
                if (flags.zf) {
                    gp[eax] = this->read(0x243840u, 0x18u + gp[esp], 4);
                    flags.minus(this->read(0x243844u, 0x20u + gp[esp] + gp[eax], 4), 1u, 4);
                    if (flags.zf) {
                        xmm[1] = _mm_set_ss(as_f32(this->read(0x24384fu, gp[ecx], 4)));
                        xmm[2] = _mm_set_ss(as_f32(this->read(0x243853u, 4u + gp[ecx], 4)));
                        xmm[1] = _mm_sub_ss(xmm[1], _mm_set_ss(as_f32(this->read(0x243858u, gp[edx] + gp[esi], 4))));
                        xmm[2] = _mm_sub_ss(xmm[2], _mm_set_ss(as_f32(this->read(0x24385du, 4u + gp[edx] + gp[esi], 4))));
                        xmm[3] = _mm_set_ss(as_f32(this->read(0x243863u, gp[ebx], 4)));
                        xmm[0] = _mm_set_ss(as_f32(this->read(0x243867u, 4u + gp[ebx], 4)));
                        xmm[3] = _mm_mul_ss(xmm[3], xmm[1]);
                        xmm[0] = _mm_mul_ss(xmm[0], xmm[2]);
                        xmm[3] = _mm_add_ss(xmm[3], xmm[0]);
                        flags.scalar_compare(xmm[4], xmm[3], false);
                        bool denom_ok = !flags.cf && !flags.zf;
                        if (!denom_ok) {
                            flags.scalar_compare(xmm[3], xmm[5], false);
                            denom_ok = !flags.cf && !flags.zf;
                        }
                        if (!denom_ok) {
                            hit_guard = true;
                        } else {
                            gp[edx] = sign_extend16(this->read(0x243886u, 8u + gp[ebp], 2));
                            flags.minus(this->read(0x24388au, 0xcu + gp[esp], 4), gp[edx], 4);
                            if (flags.sf == flags.of) {
                                hit_guard = true;
                            } else {
                                xmm[0] = _mm_set_ss(as_f32(this->read(0x243894u, 4u + gp[ecx], 4)));
                                xmm[0] = _mm_mul_ss(xmm[0], _mm_set_ss(as_f32(this->read(0x243899u, 4u + gp[ebx], 4))));
                                xmm[6] = _mm_set_ss(as_f32(this->read(0x24389eu, gp[ecx], 4)));
                                xmm[6] = _mm_mul_ss(xmm[6], _mm_set_ss(as_f32(this->read(0x2438a2u, gp[ebx], 4))));
                                xmm[0] = _mm_add_ss(xmm[0], xmm[6]);
                                xmm[0] = _mm_sub_ss(xmm[0], _mm_set_ss(as_f32(this->read(0x2438aau, 8u + gp[ebx], 4))));
                                xmm[0] = _mm_div_ss(xmm[0], xmm[3]);
                                xmm[3] = _mm_set_ss(as_f32(this->read(0x2438b3u, gp[ecx], 4)));
                                xmm[1] = _mm_mul_ss(xmm[1], xmm[0]);
                                xmm[3] = _mm_sub_ss(xmm[3], xmm[1]);
                                xmm[2] = _mm_mul_ss(xmm[2], xmm[0]);
                                this->store(0x2438c3u, gp[edi], 4, as_u32(_mm_cvtss_f32(xmm[3])));
                                xmm[0] = _mm_set_ss(as_f32(this->read(0x2438c7u, 4u + gp[ecx], 4)));
                                xmm[0] = _mm_sub_ss(xmm[0], xmm[2]);
                                this->store(0x2438d0u, 4u + gp[edi], 4, as_u32(_mm_cvtss_f32(xmm[0])));
                                const std::uint32_t oc = this->read(0x243996u, 0xcu + gp[esp], 4);
                                this->store(0x243996u, 0xcu + gp[esp], 4, flags.increment(oc, 4, false));
                                gp[edi] = flags.plus(gp[edi], 8u, 4);
                            }
                        }
                    }
                } else {
                    flags.minus(gp[eax], 1u, 4);
                    if (flags.zf) {
                        gp[eax] = this->read(0x2438e3u, 0x18u + gp[esp], 4);
                        flags.minus(this->read(0x2438e7u, 0x20u + gp[esp] + gp[eax], 4), 0u, 4);
                        if (flags.zf) {
                            xmm[1] = _mm_set_ss(as_f32(this->read(0x2438f2u, gp[edx] + gp[esi], 4)));
                            xmm[2] = _mm_set_ss(as_f32(this->read(0x2438f7u, 4u + gp[edx] + gp[esi], 4)));
                            xmm[1] = _mm_sub_ss(xmm[1], _mm_set_ss(as_f32(this->read(0x2438fdu, gp[ecx], 4))));
                            xmm[2] = _mm_sub_ss(xmm[2], _mm_set_ss(as_f32(this->read(0x243901u, 4u + gp[ecx], 4))));
                            xmm[3] = _mm_set_ss(as_f32(this->read(0x243906u, gp[ebx], 4)));
                            xmm[0] = _mm_set_ss(as_f32(this->read(0x24390au, 4u + gp[ebx], 4)));
                            xmm[3] = _mm_mul_ss(xmm[3], xmm[1]);
                            xmm[0] = _mm_mul_ss(xmm[0], xmm[2]);
                            xmm[3] = _mm_add_ss(xmm[3], xmm[0]);
                            flags.scalar_compare(xmm[4], xmm[3], false);
                            bool denom_ok = !flags.cf && !flags.zf;
                            if (!denom_ok) {
                                flags.scalar_compare(xmm[3], xmm[5], false);
                                denom_ok = !flags.cf && !flags.zf;
                            }
                            if (!denom_ok) {
                                hit_guard = true;
                            } else {
                                gp[eax] = sign_extend16(this->read(0x243925u, 8u + gp[ebp], 2));
                                flags.minus(this->read(0x243929u, 0xcu + gp[esp], 4), gp[eax], 4);
                                if (flags.sf == flags.of) {
                                    hit_guard = true;
                                } else {
                                    xmm[0] = _mm_set_ss(as_f32(this->read(0x24392fu, gp[edx] + gp[esi], 4)));
                                    xmm[0] = _mm_mul_ss(xmm[0], _mm_set_ss(as_f32(this->read(0x243934u, gp[ebx], 4))));
                                    xmm[6] = _mm_set_ss(as_f32(this->read(0x243938u, 4u + gp[edx] + gp[esi], 4)));
                                    xmm[6] = _mm_mul_ss(xmm[6], _mm_set_ss(as_f32(this->read(0x24393eu, 4u + gp[ebx], 4))));
                                    gp[eax] = 4u + gp[edx] + gp[esi];
                                    xmm[0] = _mm_add_ss(xmm[0], xmm[6]);
                                    xmm[0] = _mm_sub_ss(xmm[0], _mm_set_ss(as_f32(this->read(0x24394bu, 8u + gp[ebx], 4))));
                                    xmm[0] = _mm_div_ss(xmm[0], xmm[3]);
                                    xmm[3] = _mm_set_ss(as_f32(this->read(0x243954u, gp[edx] + gp[esi], 4)));
                                    gp[edx] = this->read(0x243959u, 0xcu + gp[esp], 4);
                                    xmm[1] = _mm_mul_ss(xmm[1], xmm[0]);
                                    xmm[3] = _mm_sub_ss(xmm[3], xmm[1]);
                                    this->store(0x243965u, gp[edi], 4, as_u32(_mm_cvtss_f32(xmm[3])));
                                    xmm[2] = _mm_mul_ss(xmm[2], xmm[0]);
                                    xmm[0] = _mm_set_ss(as_f32(this->read(0x24396du, gp[eax], 4)));
                                    gp[edx] = flags.increment(gp[edx], 4, false);
                                    xmm[0] = _mm_sub_ss(xmm[0], xmm[2]);
                                    this->store(0x243976u, 4u + gp[edi], 4, as_u32(_mm_cvtss_f32(xmm[0])));
                                    this->store(0x24397bu, 0xcu + gp[esp], 4, gp[edx]);
                                    gp[edi] = flags.plus(gp[edi], 8u, 4);
                                }
                            }
                        }
                    }
                    gp[edx] = sign_extend16(this->read(0x243982u, 8u + gp[ebp], 2));
                    flags.minus(this->read(0x243986u, 0xcu + gp[esp], 4), gp[edx], 4);
                    if (flags.sf == flags.of) {
                        hit_guard = true;
                    } else {
                        gp[eax] = this->read(0x24398cu, gp[ecx], 4);
                        this->store(0x24398eu, gp[edi], 4, gp[eax]);
                        gp[edx] = this->read(0x243990u, 4u + gp[ecx], 4);
                        this->store(0x243993u, 4u + gp[edi], 4, gp[edx]);
                        const std::uint32_t oc = this->read(0x243996u, 0xcu + gp[esp], 4);
                        this->store(0x243996u, 0xcu + gp[esp], 4, flags.increment(oc, 4, false));
                        gp[edi] = flags.plus(gp[edi], 8u, 4);
                    }
                }
                gp[eax] = this->read(0x24399du, 0x14u + gp[esp], 4);
                gp[edx] = this->read(0x2439a1u, 0x10u + gp[esp], 4);
                this->store(0x2439a5u, 0x18u + gp[esp], 4, gp[eax]);
                gp[eax] = flags.plus(gp[eax], 4u, 4);
                this->store(0x2439acu, 0x14u + gp[esp], 4, gp[eax]);
                gp[eax] = flags.plus(gp[edx], 8u, 4);
                this->store(0x2439b5u, 0x10u + gp[esp], 4, gp[eax]);
                gp[eax] = this->read(0x2439b9u, 0x1cu + gp[esp], 4);
                gp[ecx] = flags.plus(gp[ecx], 8u, 4);
                gp[eax] = flags.increment(gp[eax], 4, true);
                this->store(0x2439c1u, 0x1cu + gp[esp], 4, gp[eax]);
            } while (!flags.zf);
        }
        set_low_word(gp[eax], this->read(0x2439cbu, 0xcu + gp[esp], 2));
        gp[edi] = this->pop(0x2439d0u);
        gp[esi] = this->pop(0x2439d1u);
        gp[esp] = gp[ebp];
        gp[ebp] = this->pop(0x2439d4u);
        ret_pc = 0x2439d5u;
        return hit_guard;
    }

    void run() {
        const auto outcome = logic::light_portal_clip_polygon_halfplane::clip(*this);
        this->reached(unsigned(outcome));
        this->ret(ret_pc, 8u);
        this->publish(ret_pc);
    }
};

template<class State, class Reference>
inline bool bridge(State &s, Reference &&reference) {
    return run_owner(
        s, 0x243720u, 0x2439d5u, reference_mode(), verify_mode(), coverage(), summary(),
        std::forward<Reference>(reference),
        [&](State &v, std::uint32_t *c, Trace<State> *t) {
            return Adapter<State>{v, c, t};
        });
}
} // namespace halo2::native_light_portal_clip_polygon_halfplane_detail
