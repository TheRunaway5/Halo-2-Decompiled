#pragma once
// Boundary adapter for view-space portal projection & classification, 1763B0
// (native_tu15_light_portal_project_view_portal_systems.hpp).
// ABI: custom register + stdcall (EAX=portal_idx, [ESP+4]=view_ctx), RET 4.
// HALO2_REFERENCE_LIGHT_PORTAL_PROJECT_VIEW_PORTAL=1 restores the translated body.
// HALO2_VERIFY_LIGHT_PORTAL_PROJECT_VIEW_PORTAL=1 records the native run and replays
// the unmodified translated body against it.
#include "pstencil/native_tu15_light_portal_project_view_portal_systems.hpp"
#include "gameplay/native_tu15_small_queries_common.hpp"
#include <bit>
#include <cstdint>
#include <stdexcept>
#include <xmmintrin.h>

namespace halo2::native_light_portal_project_view_portal_detail {
using native_object_tick_detail::Trace;
using namespace native_object_tick_detail::boundary;
using native_small_queries_detail::flag;
using native_small_queries_detail::VerifySummary;
using native_small_queries_detail::run_owner;
namespace logic = halo2::native_light_portal_project_view_portal;
using Outcome = logic::light_portal_project_view_portal::Outcome;

inline bool reference_mode() {
    static const bool v = flag("HALO2_REFERENCE_LIGHT_PORTAL_PROJECT_VIEW_PORTAL");
    return v;
}
inline bool verify_mode() {
    static const bool v = flag("HALO2_VERIFY_LIGHT_PORTAL_PROJECT_VIEW_PORTAL");
    return v;
}
enum Branch : unsigned {
    cache_hit,
    arena_full,
    classified_invisible,
    projected_normal,
    projected_near_hit_screen_copy,
    projected_near_miss_padded_quad,
    branch_count,
};
static_assert(unsigned(Outcome::projected_near_miss_padded_quad) + 1u == Branch::branch_count);
inline std::atomic<std::uint64_t> &coverage() { static std::atomic<std::uint64_t> v{0}; return v; }
inline VerifySummary &summary() { static VerifySummary v{"Light portal project view portal"}; return v; }

inline std::uint32_t single_spill(long double x, std::uint16_t &status) {
#if (defined(__i386__) || defined(__x86_64__)) && !defined(_MSC_VER)
    float result;
    std::uint16_t actual;
    asm volatile("fldt %2\n\tfstps %0\n\tfnstsw %1"
                 : "=m"(result), "=m"(actual) : "m"(x) : "st");
    status = std::uint16_t((status & ~0x200u) | (actual & 0x200u));
    return std::bit_cast<std::uint32_t>(result);
#else
    throw std::runtime_error("Required TU1.5 FSTP32 backend unavailable");
#endif
}

template<class State, class Route>
struct Adapter : Port<State> {
    static void set_low_word(std::uint32_t &reg, std::uint32_t v) { reg = (reg & 0xffff0000u) | (v & 0xffffu); }
    Route &route;
    std::uint32_t ret_pc = 0x176700u;

    Adapter(State &s, std::uint32_t *c, Trace<State> *t, Route &r)
        : Port<State>(s, c, t, {}), route(r) {}

    static float as_f32(std::uint32_t bits) { return std::bit_cast<float>(bits); }
    static std::uint32_t as_u32(float v) { return std::bit_cast<std::uint32_t>(v); }
    static long double ext_f32(std::uint32_t bits) { return static_cast<long double>(as_f32(bits)); }
    static std::uint32_t sign_extend16(std::uint32_t v) {
        return std::uint32_t(std::int32_t(std::int16_t(v & 0xffffu)));
    }

    bool prologue_and_check_cache_hit() {
        auto &gp = this->gp;
        auto &flags = this->flags;
        gp[esp] = flags.minus(gp[esp], logic::kFrameBytes, 4);
        this->push(0x1763b6u, gp[ebp]);
        this->push(0x1763b7u, gp[esi]);
        this->push(0x1763b8u, gp[edi]);
        gp[edi] = this->read(0x1763b9u, 0x620u + gp[esp], 4);
        gp[ecx] = gp[eax] + gp[eax] * 4u;
        gp[ebp] = 0x5cu + gp[edi] + gp[ecx] * 8u;
        gp[ecx] = flags.logic(gp[eax] & 0x1fu, 4);
        gp[edx] = flags.shift(1u, gp[ecx] & 0xffu, 4);
        gp[ecx] = flags.right(gp[eax], 5u, 4, true);
        flags.logic(this->read(0x1763d8u, 0x1cu + gp[edi] + gp[ecx] * 4u, 4) & gp[edx], 4);
        this->store(0x1763dcu, 0x10u + gp[esp], 4, gp[edx]);
        this->store(0x1763e0u, 0x14u + gp[esp], 4, gp[ecx]);
        return !flags.zf;
    }

    bool check_arena_capacity() {
        auto &gp = this->gp;
        auto &flags = this->flags;
        gp[esi] = this->read(0x1763eau, 0x505cu + gp[edi], 4);
        gp[edx] = flags.minus(logic::kMaxArenaVertices, gp[esi], 4);
        flags.minus(gp[edx], logic::kReserveVertices, 4);
        return flags.sf == flags.of;
    }

    std::uint8_t transform_clip_and_classify() {
        auto &gp = this->gp;
        auto &flags = this->flags;
        auto &xmm = this->s.xmm;

        gp[ecx] = this->read(0x176400u, gp[edi], 4);
        gp[edx] = gp[eax] + gp[eax] * 8u;
        gp[eax] = this->read(0x176405u, 0x60u + gp[ecx], 4);
        this->push(0x176408u, gp[ebx]);
        gp[esi] = gp[eax] + gp[edx] * 4u;
        gp[edx] = this->read(0x17640cu, 0x20u + gp[esi], 4);
        gp[eax] = this->read(0x17640fu, 0x1cu + gp[esi], 4);
        gp[ecx] = 0x20u + gp[esp];
        this->push(0x176416u, gp[ecx]);
        gp[ecx] = this->read(0x176417u, 8u + gp[edi], 4);
        this->push(0x17641au, gp[edx]);
        this->push(0x17641bu, gp[eax]);
        gp[ecx] = flags.plus(gp[ecx], 4u, 4);
        this->push(0x17641fu, gp[ecx]);
        this->call_routed(route, 0x176420u, 0x176425u, logic::globals::kTransformPointsTarget);

        gp[ecx] = this->read(0x176425u, 0x1cu + gp[esi], 4);
        gp[edx] = 0x320u + gp[esp];
        this->push(0x17642fu, gp[edx]);
        this->push(0x176430u, 0x40u);
        gp[eax] = 0x28u + gp[esp];
        this->push(0x176436u, gp[eax]);
        this->push(0x176437u, gp[ecx]);
        this->push(0x176438u, 0x3c000000u);
        this->push(0x17643du, 1u);
        gp[edi] = flags.plus(gp[edi], 0xcu, 4);
        this->push(0x176442u, gp[edi]);
        this->call_routed(route, 0x176443u, 0x176448u, logic::kClip3dPlaneTarget);

        gp[ebx] = gp[eax];
        gp[eax] = this->read(0x17644au, 0x624u + gp[esp], 4);
        gp[edi] = 0x13u + gp[esp];
        this->call_routed(route, 0x176455u, 0x17645au, logic::kClassifyPlaneSideTarget);

        xmm[0] = _mm_set_ss(as_f32(this->read(0x17645au, logic::globals::kLargeFloat, 4)));
        gp[ecx] = this->read(0x176462u, logic::globals::kEmptyBoundsPtr, 4);
        this->store(0x176468u, 4u + gp[ebp], 1, gp[eax] & 0xffu);
        set_low_word(gp[edx], this->read(0x17646bu, gp[esi], 2));
        this->store(0x17646eu, 6u + gp[ebp], 2, gp[edx] & 0xffffu);
        set_low_word(gp[eax], this->read(0x176472u, 2u + gp[esi], 2));
        this->store(0x176476u, 8u + gp[ebp], 2, gp[eax] & 0xffffu);
        this->store(0x17647au, 0xcu + gp[ebp], 4, as_u32(_mm_cvtss_f32(xmm[0])));
        gp[edi] = this->read(0x17647fu, gp[ecx], 4);
        gp[eax] = 0x10u + gp[ebp];
        gp[edx] = gp[eax];
        this->store(0x176486u, gp[edx], 4, gp[edi]);
        gp[edi] = this->read(0x176488u, 4u + gp[ecx], 4);
        this->store(0x17648bu, 4u + gp[edx], 4, gp[edi]);
        gp[edi] = this->read(0x17648eu, 8u + gp[ecx], 4);
        this->store(0x176491u, 8u + gp[edx], 4, gp[edi]);
        gp[ecx] = this->read(0x176494u, 0xcu + gp[ecx], 4);
        this->store(0x176497u, 0xcu + gp[edx], 4, gp[ecx]);
        gp[ecx] = this->read(0x17649au, 0x624u + gp[esp], 4);
        gp[edx] = this->read(0x1764a1u, 0x505cu + gp[ecx], 4);
        gp[ecx] = flags.plus(gp[ecx], 0x505cu, 4);
        gp[edi] = 4u + gp[ecx] + gp[edx] * 8u;
        gp[edx] = flags.plus(gp[edx], logic::kReserveVertices, 4);
        this->store(0x1764b4u, gp[ecx], 4, gp[edx]);
        set_low_byte(gp[ecx], this->read(0x1764b6u, 4u + gp[ebp], 1));
        flags.logic(gp[ecx] & 0xffu, 1);
        this->store(0x1764bbu, 0x24u + gp[ebp], 4, gp[edi]);
        this->store(0x1764beu, 0x20u + gp[ebp], 2, gp[ebx] & 0xffffu);
        gp[edx] = this->read(0x1764c2u, 0x18u + gp[esi], 4);
        this->store(0x1764c5u, gp[ebp], 4, gp[edx]);
        return std::uint8_t(gp[ecx] & 0xffu);
    }

    void perspective_project_vertices(std::uint8_t) {
        auto &gp = this->gp;
        auto &flags = this->flags;
        auto &xmm = this->s.xmm;

        flags.minus(gp[ecx] & 0xffu, 1u, 1);
        if (flags.zf) {
            gp[esi] = 0xffffffffu + gp[ebx];
        } else {
            gp[esi] = flags.logic(0u, 4);
        }
        gp[edx] = flags.logic(0u, 4);
        flags.minus(gp[ecx] & 0xffu, 1u, 1);
        set_low_byte(gp[edx], !flags.zf ? 1u : 0u);
        flags.logic(gp[ebx], 4);
        gp[edx] = 0xffffffffu + gp[edx] + gp[edx];
        gp[ecx] = gp[edx];
        if (flags.zf || (flags.sf != flags.of)) return;

        xmm[2] = _mm_set_ss(as_f32(this->read(0x1764f0u, logic::globals::kOneFloat, 4)));
        xmm[3] = _mm_xor_ps(xmm[3], xmm[3]);
        gp[esi] = flags.shift(gp[esi], 3u, 4);
        gp[ecx] = flags.shift(gp[ecx], 3u, 4);
        this->store(0x176501u, 0x1cu + gp[esp], 4, gp[ecx]);
        gp[edx] = 0x328u + gp[esp];
        do {
            gp[ecx] = this->read(0x176510u, 0x24u + gp[ebp], 4);
            xmm[0] = _mm_set_ss(as_f32(this->read(0x176513u, 0xfffffff8u + gp[edx], 4)));
            xmm[4] = _mm_set_ss(as_f32(this->read(0x176518u, 0xfffffffcu + gp[edx], 4)));
            gp[ecx] = flags.plus(gp[ecx], gp[esi], 4);
            xmm[1] = _mm_div_ss(xmm[2], _mm_set_ss(as_f32(this->read(0x176522u, gp[edx], 4))));
            xmm[0] = _mm_mul_ss(xmm[0], xmm[1]);
            xmm[4] = _mm_mul_ss(xmm[4], xmm[1]);
            this->store(0x17652eu, gp[ecx], 4, as_u32(_mm_cvtss_f32(xmm[0])));
            this->store(0x176532u, 4u + gp[ecx], 4, as_u32(_mm_cvtss_f32(xmm[4])));
            xmm[1] = _mm_set_ss(as_f32(this->read(0x176537u, gp[eax], 4)));
            flags.scalar_compare(xmm[1], xmm[0], false);
            if (!flags.cf && !flags.zf) {
                this->store(0x176540u, gp[eax], 4, as_u32(_mm_cvtss_f32(xmm[0])));
            }
            xmm[0] = _mm_set_ss(as_f32(this->read(0x176544u, gp[ecx], 4)));
            flags.scalar_compare(xmm[0], _mm_set_ss(as_f32(this->read(0x176548u, 4u + gp[eax], 4))), false);
            if (!flags.cf && !flags.zf) {
                gp[edi] = this->read(0x17654eu, gp[ecx], 4);
                this->store(0x176550u, 4u + gp[eax], 4, gp[edi]);
            }
            xmm[0] = _mm_set_ss(as_f32(this->read(0x176553u, 8u + gp[eax], 4)));
            flags.scalar_compare(xmm[0], _mm_set_ss(as_f32(this->read(0x176558u, 4u + gp[ecx], 4))), false);
            if (!flags.cf && !flags.zf) {
                gp[edi] = this->read(0x17655eu, 4u + gp[ecx], 4);
                this->store(0x176561u, 8u + gp[eax], 4, gp[edi]);
            }
            xmm[0] = _mm_set_ss(as_f32(this->read(0x176564u, 4u + gp[ecx], 4)));
            flags.scalar_compare(xmm[0], _mm_set_ss(as_f32(this->read(0x176569u, 0xcu + gp[eax], 4))), false);
            if (!flags.cf && !flags.zf) {
                gp[ecx] = this->read(0x17656fu, 4u + gp[ecx], 4);
                this->store(0x176572u, 0xcu + gp[eax], 4, gp[ecx]);
            }
            xmm[1] = _mm_set_ss(as_f32(this->read(0x176575u, 0xcu + gp[ebp], 4)));
            xmm[0] = _mm_sub_ss(xmm[3], _mm_set_ss(as_f32(this->read(0x17657du, gp[edx], 4))));
            flags.scalar_compare(xmm[1], xmm[0], false);
            if (flags.cf || flags.zf) {
                xmm[0] = xmm[1];
            }
            gp[edi] = this->read(0x176589u, 0x1cu + gp[esp], 4);
            gp[edx] = flags.plus(gp[edx], 0xcu, 4);
            gp[esi] = flags.plus(gp[esi], gp[edi], 4);
            gp[ebx] = flags.increment(gp[ebx], 4, true);
            this->store(0x176593u, 0xcu + gp[ebp], 4, as_u32(_mm_cvtss_f32(xmm[0])));
        } while (!flags.zf);
    }

    // Returns 0 = normal, 1 = near-plane hit screen copy, 2 = near-plane miss padded quad
    int handle_straddling_and_far_clip() {
        auto &gp = this->gp;
        auto &flags = this->flags;
        auto &fp = this->s.fp;
        auto &xmm = this->s.xmm;
        int mode = 0;

        flags.minus(this->read(0x17659eu, 4u + gp[ebp], 1), 3u, 1);
        if (flags.zf) {
            set_low_byte(gp[ecx], this->read(0x1765a8u, 0x13u + gp[esp], 1));
            flags.logic(gp[ecx] & 0xffu, 1);
            if (!flags.zf) {
                mode = 1;
                fp.push(static_cast<long double>(std::bit_cast<double>(this->read64(0x1765b0u, logic::globals::kNearClipDouble))));
                fp.status &= ~0x200u;
                fp.push(ext_f32(this->read(0x1765b6u, 0xcu + gp[ebp], 4)));
                fp.status &= ~0x200u;
                this->s.flags = flags;
                this->s.compare_and_pop(fp.st(1));
                flags = this->s.flags;
                fp.status &= ~0x200u;
                fp.pop();
                if (!flags.cf && !flags.zf) {
                    fp.push(static_cast<long double>(std::bit_cast<double>(this->read64(0x1765bfu, logic::globals::kNearClipDouble))));
                    fp.status &= ~0x200u;
                } else {
                    fp.push(ext_f32(this->read(0x1765c7u, 0xcu + gp[ebp], 4)));
                    fp.status &= ~0x200u;
                }
                gp[edx] = this->read(0x1765cau, 0x624u + gp[esp], 4);
                this->store(0x1765d1u, 0xcu + gp[ebp], 4, single_spill(fp.st(0), fp.status));
                fp.pop();
                gp[ecx] = this->read(0x1765d4u, 8u + gp[edx], 4);
                gp[ecx] = flags.plus(gp[ecx], 0xa0u, 4);
                gp[esi] = this->read(0x1765ddu, gp[ecx], 4);
                this->store(0x1765dfu, gp[eax], 4, gp[esi]);
                gp[esi] = this->read(0x1765e1u, 4u + gp[ecx], 4);
                gp[edi] = this->read(0x1765e4u, 0x24u + gp[ebp], 4);
                this->store(0x1765e7u, 4u + gp[eax], 4, gp[esi]);
                gp[esi] = this->read(0x1765eau, 8u + gp[ecx], 4);
                this->store(0x1765edu, 8u + gp[eax], 4, gp[esi]);
                gp[ecx] = this->read(0x1765f0u, 0xcu + gp[ecx], 4);
                this->store(0x1765f3u, 0xcu + gp[eax], 4, gp[ecx]);
                gp[eax] = this->read(0x1765f6u, 8u + gp[edx], 4);
                set_low_word(gp[ecx], this->read(0x1765f9u, 0x198u + gp[eax], 2));
                this->store(0x176600u, 0x20u + gp[ebp], 2, gp[ecx] & 0xffffu);
                gp[eax] = this->read(0x176604u, 8u + gp[edx], 4);
                gp[ecx] = this->read(0x176607u, 0x198u + gp[eax], 4);
                gp[ecx] = flags.shift(gp[ecx], 3u, 4);
                gp[esi] = 0x19cu + gp[eax];
                gp[eax] = gp[ecx];
                gp[ecx] = flags.right(gp[ecx], 2u, 4, false);
                const std::uint32_t d4 = (this->s.other_flags & 0x400u) ? 0xfffffffcu : 4u;
                while (gp[ecx]) {
                    const std::uint32_t x = this->read(0x17661bu, gp[esi], 4);
                    this->store(0x17661bu, gp[edi], 4, x);
                    gp[esi] += d4;
                    gp[edi] += d4;
                    --gp[ecx];
                }
                gp[ecx] = flags.logic(gp[eax] & 3u, 4);
                const std::uint32_t d1 = (this->s.other_flags & 0x400u) ? 0xffffffffu : 1u;
                while (gp[ecx]) {
                    const std::uint32_t x = this->read(0x176622u, gp[esi], 1);
                    this->store(0x176622u, gp[edi], 1, x);
                    gp[esi] += d1;
                    gp[edi] += d1;
                    --gp[ecx];
                }
            } else {
                mode = 2;
                xmm[1] = _mm_set_ss(as_f32(this->read(0x176626u, gp[eax], 4)));
                xmm[0] = _mm_set_ss(as_f32(this->read(0x17662au, logic::globals::kPadEpsilonFloat, 4)));
                xmm[1] = _mm_sub_ss(xmm[1], xmm[0]);
                this->store(0x176636u, gp[eax], 4, as_u32(_mm_cvtss_f32(xmm[1])));
                xmm[1] = _mm_add_ss(_mm_set_ss(as_f32(this->read(0x17663au, 4u + gp[eax], 4))), xmm[0]);
                this->store(0x176643u, 4u + gp[eax], 4, as_u32(_mm_cvtss_f32(xmm[1])));
                xmm[1] = _mm_sub_ss(_mm_set_ss(as_f32(this->read(0x176648u, 8u + gp[eax], 4))), xmm[0]);
                this->store(0x176651u, 8u + gp[eax], 4, as_u32(_mm_cvtss_f32(xmm[1])));
                xmm[1] = _mm_add_ss(_mm_set_ss(as_f32(this->read(0x176656u, 0xcu + gp[eax], 4))), xmm[0]);
                this->store(0x17665fu, 0xcu + gp[eax], 4, as_u32(_mm_cvtss_f32(xmm[1])));
                gp[edx] = this->read(0x176664u, gp[eax], 4);
                gp[ecx] = this->read(0x176666u, 0x24u + gp[ebp], 4);
                this->store(0x176669u, gp[ecx], 4, gp[edx]);
                gp[edx] = this->read(0x17666bu, 8u + gp[eax], 4);
                this->store(0x17666eu, 4u + gp[ecx], 4, gp[edx]);
                gp[edx] = this->read(0x176671u, 4u + gp[eax], 4);
                this->store(0x176674u, 8u + gp[ecx], 4, gp[edx]);
                gp[edx] = this->read(0x176677u, 8u + gp[eax], 4);
                this->store(0x17667au, 0xcu + gp[ecx], 4, gp[edx]);
                gp[edx] = this->read(0x17667du, 4u + gp[eax], 4);
                this->store(0x176680u, 0x10u + gp[ecx], 4, gp[edx]);
                gp[edx] = this->read(0x176683u, 0xcu + gp[eax], 4);
                this->store(0x176686u, 0x14u + gp[ecx], 4, gp[edx]);
                gp[edx] = this->read(0x176689u, gp[eax], 4);
                this->store(0x17668bu, 0x18u + gp[ecx], 4, gp[edx]);
                gp[eax] = this->read(0x17668eu, 0xcu + gp[eax], 4);
                this->store(0x176691u, 0x1cu + gp[ecx], 4, gp[eax]);
                this->store(0x176694u, 0x20u + gp[ebp], 2, 4u);
                gp[edx] = this->read(0x17669au, 0x624u + gp[esp], 4);
            }
        } else {
            gp[edx] = this->read(0x17669au, 0x624u + gp[esp], 4);
        }

        gp[eax] = this->read(0x1766a1u, 8u + gp[edx], 4);
        set_low_byte(gp[ecx], this->read(0x1766a4u, 0x84u + gp[eax], 1));
        flags.logic(gp[ecx] & 0xffu, 1);
        if (!flags.zf) {
            xmm[0] = _mm_set_ss(as_f32(this->read(0x1766aeu, 0xcu + gp[ebp], 4)));
            flags.scalar_compare(xmm[0], _mm_set_ss(as_f32(this->read(0x1766b3u, 0x88u + gp[eax], 4))), false);
            if (!flags.cf && !flags.zf) {
                this->store(0x1766bcu, 4u + gp[ebp], 1, 0u);
            }
        }
        return mode;
    }

    void trim_arena_and_mark_cached() {
        auto &gp = this->gp;
        auto &flags = this->flags;
        gp[esi] = this->read(0x1766c0u, 0x24u + gp[ebp], 4);
        gp[ecx] = sign_extend16(this->read(0x1766c3u, 0x20u + gp[ebp], 2));
        gp[eax] = 0x505cu + gp[edx];
        gp[esi] = flags.minus(gp[esi], gp[eax], 4);
        gp[esi] = flags.minus(gp[esi], 4u, 4);
        gp[esi] = flags.right(gp[esi], 3u, 4, true);
        gp[esi] = flags.plus(gp[esi], gp[ecx], 4);
        this->store(0x1766d7u, gp[eax], 4, gp[esi]);
        mark_cached_common();
    }

    void mark_cached_after_invisible() {
        this->gp[edx] = this->read(0x1766dbu, 0x624u + this->gp[esp], 4);
        mark_cached_common();
    }

    void mark_cached_common() {
        auto &gp = this->gp;
        auto &flags = this->flags;
        gp[eax] = this->read(0x1766e2u, 0x18u + gp[esp], 4);
        gp[esi] = this->read(0x1766e6u, 0x1cu + gp[edx] + gp[eax] * 4u, 4);
        gp[ecx] = this->read(0x1766eau, 0x14u + gp[esp], 4);
        gp[esi] = flags.logic(gp[esi] | gp[ecx], 4);
        this->store(0x1766f0u, 0x1cu + gp[edx] + gp[eax] * 4u, 4, gp[esi]);
        gp[ebx] = this->pop(0x1766f4u);
    }

    void epilogue_hit() {
        auto &gp = this->gp;
        gp[edi] = this->pop(0x1766f5u);
        gp[esi] = this->pop(0x1766f6u);
        gp[eax] = gp[ebp];
        gp[ebp] = this->pop(0x1766f9u);
        gp[esp] = this->flags.plus(gp[esp], logic::kFrameBytes, 4);
        ret_pc = 0x176700u;
    }

    void epilogue_null() {
        auto &gp = this->gp;
        gp[edi] = this->pop(0x176703u);
        gp[esi] = this->pop(0x176704u);
        gp[eax] = this->flags.logic(0u, 4);
        gp[ebp] = this->pop(0x176707u);
        gp[esp] = this->flags.plus(gp[esp], logic::kFrameBytes, 4);
        ret_pc = 0x17670eu;
    }

    void run() {
        const auto outcome = logic::light_portal_project_view_portal::project(*this);
        this->reached(unsigned(outcome));
        this->ret(ret_pc, 4u);
        this->publish(ret_pc);
    }
};

template<class State, class Reference, class Route>
inline bool bridge(State &s, Reference &&reference, Route &&route) {
    return run_owner(
        s, 0x1763b0u, 0x17670eu, reference_mode(), verify_mode(), coverage(), summary(),
        std::forward<Reference>(reference),
        [&](State &v, std::uint32_t *c, Trace<State> *t) {
            return Adapter<State, std::decay_t<Route>>{v, c, t, route};
        });
}
} // namespace halo2::native_light_portal_project_view_portal_detail
