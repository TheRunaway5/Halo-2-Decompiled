#pragma once
// Boundary adapter for 3D polygon plane clipper, 122640
// (native_tu15_light_portal_clip_polygon_3d_plane_systems.hpp).
// ABI: __stdcall(plane, front_side, eps, in_count, in_verts, max_out, out_verts), RET 28.
// HALO2_REFERENCE_LIGHT_PORTAL_CLIP_POLYGON_3D_PLANE=1 restores the translated body.
// HALO2_VERIFY_LIGHT_PORTAL_CLIP_POLYGON_3D_PLANE=1 records the native run and replays
// the unmodified translated body against it.
#include "pstencil/native_tu15_light_portal_clip_polygon_3d_plane_systems.hpp"
#include "gameplay/native_tu15_small_queries_common.hpp"
#include <bit>
#include <cstdint>
#include <xmmintrin.h>

namespace halo2::native_light_portal_clip_polygon_3d_plane_detail {
using native_object_tick_detail::Trace;
using namespace native_object_tick_detail::boundary;
using native_small_queries_detail::flag;
using native_small_queries_detail::VerifySummary;
using native_small_queries_detail::run_owner;
namespace logic = halo2::native_light_portal_clip_polygon_3d_plane;
using Outcome = logic::light_portal_clip_polygon_3d_plane::Outcome;

inline bool reference_mode() {
    static const bool v = flag("HALO2_REFERENCE_LIGHT_PORTAL_CLIP_POLYGON_3D_PLANE");
    return v;
}
inline bool verify_mode() {
    static const bool v = flag("HALO2_VERIFY_LIGHT_PORTAL_CLIP_POLYGON_3D_PLANE");
    return v;
}
enum Branch : unsigned {
    empty_input,
    scalar_only,
    unrolled_exact,
    unrolled_with_tail,
    capacity_capped,
    branch_count,
};
static_assert(unsigned(Outcome::capacity_capped) + 1u == Branch::branch_count);
inline std::atomic<std::uint64_t> &coverage() { static std::atomic<std::uint64_t> v{0}; return v; }
inline VerifySummary &summary() { static VerifySummary v{"Light portal clip polygon 3D plane"}; return v; }

template<class State>
struct Adapter : Port<State> {
    Adapter(State &s, std::uint32_t *c, Trace<State> *t)
        : Port<State>(s, c, t, {}) {}

    static float as_f32(std::uint32_t bits) { return std::bit_cast<float>(bits); }
    static std::uint32_t as_u32(float v) { return std::bit_cast<std::uint32_t>(v); }

    bool prologue_and_check_nonempty() {
        auto &gp = this->gp;
        auto &flags = this->flags;
        gp[ecx] = this->read(0x122640u, 0x14u + gp[esp], 4);
        gp[eax] = this->read(0x122644u, 4u + gp[esp], 4);
        gp[esp] = flags.minus(gp[esp], logic::kFrameBytes, 4);
        this->push(0x12264bu, gp[ebp]);
        this->push(0x12264cu, gp[esi]);
        gp[esi] = this->read(0x12264du, 0x20u + gp[esp], 4);
        gp[edx] = flags.logic(0u, 4);
        gp[ebp] = flags.logic(0u, 4);
        flags.minus(gp[esi], gp[edx], 4);
        return !flags.zf && (flags.sf == flags.of);
    }

    void classify_closing_vertex() {
        auto &gp = this->gp;
        auto &flags = this->flags;
        auto &xmm = this->s.xmm;

        xmm[6] = _mm_xor_ps(xmm[6], xmm[6]);
        this->push(0x122660u, gp[ebx]);
        flags.minus(this->read(0x122661u, 0x1cu + gp[esp], 1), gp[edx] & 0xffu, 1);
        if (!flags.zf) {
            xmm[5] = _mm_set_ss(as_f32(this->read(0x122667u, 0x20u + gp[esp], 4)));
        } else {
            xmm[5] = _mm_sub_ss(xmm[6], _mm_set_ss(as_f32(this->read(0x122672u, 0x20u + gp[esp], 4))));
        }
        this->push(0x122678u, gp[edi]);
        gp[edi] = gp[esi] + gp[esi] * 2u;
        xmm[0] = _mm_set_ss(as_f32(this->read(0x12267cu, 0xfffffffcu + gp[ecx] + gp[edi] * 4u, 4)));
        xmm[0] = _mm_mul_ss(xmm[0], _mm_set_ss(as_f32(this->read(0x122682u, 8u + gp[eax], 4))));
        xmm[1] = _mm_set_ss(as_f32(this->read(0x122687u, 0xfffffff8u + gp[ecx] + gp[edi] * 4u, 4)));
        xmm[1] = _mm_mul_ss(xmm[1], _mm_set_ss(as_f32(this->read(0x12268du, 4u + gp[eax], 4))));
        gp[edi] = 0xfffffff4u + gp[ecx] + gp[edi] * 4u;
        xmm[0] = _mm_add_ss(xmm[0], xmm[1]);
        xmm[1] = _mm_set_ss(as_f32(this->read(0x12269au, gp[eax], 4)));
        xmm[1] = _mm_mul_ss(xmm[1], _mm_set_ss(as_f32(this->read(0x12269eu, gp[edi], 4))));
        xmm[0] = _mm_add_ss(xmm[0], xmm[1]);
        xmm[0] = _mm_sub_ss(xmm[0], _mm_set_ss(as_f32(this->read(0x1226a6u, 0xcu + gp[eax], 4))));
        xmm[0] = _mm_sub_ss(xmm[0], xmm[5]);
        flags.scalar_compare(xmm[0], xmm[6], false);
        this->store(0x1226b2u, 0x13u + gp[esp], 1, 1u);
        if (flags.cf) {
            this->store(0x1226b9u, 0x13u + gp[esp], 1, gp[edx] & 0xffu);
        }
        flags.minus(gp[esi], 4u, 4);
        this->store(0x1226c0u, 0x14u + gp[esp], 4, gp[edx]);
    }

    // Returns -1 on capacity cap, 0 if skipped (< 4 verts), 1 if ran unrolled
    int clip_unrolled_blocks() {
        auto &gp = this->gp;
        auto &flags = this->flags;
        auto &xmm = this->s.xmm;
        if (flags.sf != flags.of) return 0;

        gp[esi] = this->read(0x1226cau, 0x34u + gp[esp], 4);
        gp[ecx] = flags.plus(gp[ecx], 0x14u, 4);
        do {
            // Vertex 0: [ecx - 0x14]
            xmm[2] = _mm_set_ss(as_f32(this->read(0x1226d1u, gp[eax], 4)));
            xmm[2] = _mm_mul_ss(xmm[2], _mm_set_ss(as_f32(this->read(0x1226d5u, 0xffffffecu + gp[ecx], 4))));
            xmm[1] = _mm_set_ss(as_f32(this->read(0x1226dau, 8u + gp[eax], 4)));
            xmm[1] = _mm_mul_ss(xmm[1], _mm_set_ss(as_f32(this->read(0x1226dfu, 0xfffffff4u + gp[ecx], 4))));
            xmm[2] = _mm_add_ss(xmm[2], xmm[1]);
            xmm[1] = _mm_set_ss(as_f32(this->read(0x1226e8u, 0xfffffff0u + gp[ecx], 4)));
            xmm[1] = _mm_mul_ss(xmm[1], _mm_set_ss(as_f32(this->read(0x1226edu, 4u + gp[eax], 4))));
            xmm[2] = _mm_add_ss(xmm[2], xmm[1]);
            xmm[2] = _mm_sub_ss(xmm[2], _mm_set_ss(as_f32(this->read(0x1226f6u, 0xcu + gp[eax], 4))));
            xmm[2] = _mm_sub_ss(xmm[2], xmm[5]);
            flags.scalar_compare(xmm[2], xmm[6], false);
            if (!flags.cf) set_low_byte(gp[edx], 1u);
            else set_low_byte(gp[edx], flags.logic(0u, 1));
            flags.minus(gp[edx] & 0xffu, this->read(0x12270au, 0x13u + gp[esp], 1), 1);
            this->store(0x12270eu, 0x24u + gp[esp], 1, gp[edx] & 0xffu);
            if (!flags.zf) {
                flags.minus(gp[ebp], this->read(0x122714u, 0x30u + gp[esp], 4), 4);
                if (flags.sf == flags.of) return -1;
                xmm[1] = _mm_set_ss(as_f32(this->read(0x12271eu, 0xffffffecu + gp[ecx], 4)));
                xmm[1] = _mm_sub_ss(xmm[1], _mm_set_ss(as_f32(this->read(0x122723u, gp[edi], 4))));
                xmm[3] = _mm_set_ss(as_f32(this->read(0x122727u, 0xfffffff0u + gp[ecx], 4)));
                xmm[4] = _mm_set_ss(as_f32(this->read(0x12272cu, 0xfffffff4u + gp[ecx], 4)));
                xmm[3] = _mm_sub_ss(xmm[3], _mm_set_ss(as_f32(this->read(0x122731u, 4u + gp[edi], 4))));
                xmm[4] = _mm_sub_ss(xmm[4], _mm_set_ss(as_f32(this->read(0x122736u, 8u + gp[edi], 4))));
                xmm[7] = _mm_sub_ss(xmm[0], xmm[2]);
                xmm[0] = _mm_div_ss(xmm[0], xmm[7]);
                xmm[1] = _mm_add_ss(_mm_mul_ss(xmm[1], xmm[0]), _mm_set_ss(as_f32(this->read(0x12274au, gp[edi], 4))));
                this->store(0x12274eu, gp[esi], 4, as_u32(_mm_cvtss_f32(xmm[1])));
                xmm[1] = _mm_add_ss(_mm_mul_ss(xmm[0], xmm[3]), _mm_set_ss(as_f32(this->read(0x122759u, 4u + gp[edi], 4))));
                this->store(0x12275eu, 4u + gp[esi], 4, as_u32(_mm_cvtss_f32(xmm[1])));
                xmm[0] = _mm_add_ss(_mm_mul_ss(xmm[0], xmm[4]), _mm_set_ss(as_f32(this->read(0x122767u, 8u + gp[edi], 4))));
                this->store(0x12276cu, 8u + gp[esi], 4, as_u32(_mm_cvtss_f32(xmm[0])));
                gp[ebp] = flags.increment(gp[ebp], 4, false);
                gp[esi] = flags.plus(gp[esi], 0xcu, 4);
            }
            flags.minus(gp[edx] & 0xffu, this->read(0x122775u, 0x20u + gp[esp], 1), 1);
            if (flags.zf) {
                flags.minus(gp[ebp], this->read(0x12277bu, 0x30u + gp[esp], 4), 4);
                if (flags.sf == flags.of) return -1;
                gp[edx] = 0xffffffecu + gp[ecx];
                gp[ebx] = this->read(0x122788u, gp[edx], 4);
                gp[edi] = gp[esi];
                this->store(0x12278cu, gp[edi], 4, gp[ebx]);
                gp[ebx] = this->read(0x12278eu, 4u + gp[edx], 4);
                this->store(0x122791u, 4u + gp[edi], 4, gp[ebx]);
                gp[edx] = this->read(0x122794u, 8u + gp[edx], 4);
                this->store(0x122797u, 8u + gp[edi], 4, gp[edx]);
                set_low_byte(gp[edx], this->read(0x12279au, 0x24u + gp[esp], 1));
                gp[ebp] = flags.increment(gp[ebp], 4, false);
                gp[esi] = flags.plus(gp[esi], 0xcu, 4);
            }

            // Vertex 1: [ecx - 8]
            xmm[0] = _mm_set_ss(as_f32(this->read(0x1227a2u, gp[eax], 4)));
            xmm[0] = _mm_mul_ss(xmm[0], _mm_set_ss(as_f32(this->read(0x1227a6u, 0xfffffff8u + gp[ecx], 4))));
            xmm[1] = _mm_set_ss(as_f32(this->read(0x1227abu, 0xfffffffcu + gp[ecx], 4)));
            xmm[1] = _mm_mul_ss(xmm[1], _mm_set_ss(as_f32(this->read(0x1227b0u, 4u + gp[eax], 4))));
            xmm[0] = _mm_add_ss(xmm[0], xmm[1]);
            xmm[1] = _mm_set_ss(as_f32(this->read(0x1227b9u, gp[ecx], 4)));
            xmm[1] = _mm_mul_ss(xmm[1], _mm_set_ss(as_f32(this->read(0x1227bdu, 8u + gp[eax], 4))));
            gp[edi] = 0xfffffff8u + gp[ecx];
            xmm[0] = _mm_add_ss(xmm[0], xmm[1]);
            xmm[0] = _mm_sub_ss(xmm[0], _mm_set_ss(as_f32(this->read(0x1227c9u, 0xcu + gp[eax], 4))));
            xmm[0] = _mm_sub_ss(xmm[0], xmm[5]);
            flags.scalar_compare(xmm[0], xmm[6], false);
            if (!flags.cf) set_low_byte(gp[ebx], 1u);
            else set_low_byte(gp[ebx], flags.logic(0u, 1));
            flags.minus(gp[ebx] & 0xffu, gp[edx] & 0xffu, 1);
            this->store(0x1227dfu, 0x24u + gp[esp], 1, gp[ebx] & 0xffu);
            if (!flags.zf) {
                flags.minus(gp[ebp], this->read(0x1227e5u, 0x30u + gp[esp], 4), 4);
                if (flags.sf == flags.of) return -1;
                xmm[1] = _mm_set_ss(as_f32(this->read(0x1227efu, gp[edi], 4)));
                xmm[1] = _mm_sub_ss(xmm[1], _mm_set_ss(as_f32(this->read(0x1227f3u, 0xffffffecu + gp[ecx], 4))));
                xmm[3] = _mm_set_ss(as_f32(this->read(0x1227f8u, 0xfffffffcu + gp[ecx], 4)));
                xmm[4] = _mm_set_ss(as_f32(this->read(0x1227fdu, gp[ecx], 4)));
                xmm[3] = _mm_sub_ss(xmm[3], _mm_set_ss(as_f32(this->read(0x122801u, 0xfffffff0u + gp[ecx], 4))));
                xmm[4] = _mm_sub_ss(xmm[4], _mm_set_ss(as_f32(this->read(0x122806u, 0xfffffff4u + gp[ecx], 4))));
                xmm[7] = _mm_sub_ss(xmm[2], xmm[0]);
                xmm[2] = _mm_div_ss(xmm[2], xmm[7]);
                xmm[1] = _mm_add_ss(_mm_mul_ss(xmm[1], xmm[2]), _mm_set_ss(as_f32(this->read(0x12281au, 0xffffffecu + gp[ecx], 4))));
                this->store(0x12281fu, gp[esi], 4, as_u32(_mm_cvtss_f32(xmm[1])));
                xmm[1] = _mm_add_ss(_mm_mul_ss(xmm[2], xmm[3]), _mm_set_ss(as_f32(this->read(0x12282au, 0xfffffff0u + gp[ecx], 4))));
                this->store(0x12282fu, 4u + gp[esi], 4, as_u32(_mm_cvtss_f32(xmm[1])));
                xmm[2] = _mm_add_ss(_mm_mul_ss(xmm[2], xmm[4]), _mm_set_ss(as_f32(this->read(0x122838u, 0xfffffff4u + gp[ecx], 4))));
                this->store(0x12283du, 8u + gp[esi], 4, as_u32(_mm_cvtss_f32(xmm[2])));
                gp[ebp] = flags.increment(gp[ebp], 4, false);
                gp[esi] = flags.plus(gp[esi], 0xcu, 4);
            }
            flags.minus(gp[ebx] & 0xffu, this->read(0x122846u, 0x20u + gp[esp], 1), 1);
            if (flags.zf) {
                flags.minus(gp[ebp], this->read(0x12284cu, 0x30u + gp[esp], 4), 4);
                if (flags.sf == flags.of) return -1;
                gp[ebx] = this->read(0x122856u, gp[edi], 4);
                gp[edx] = gp[esi];
                this->store(0x12285au, gp[edx], 4, gp[ebx]);
                gp[ebx] = this->read(0x12285cu, 4u + gp[edi], 4);
                this->store(0x12285fu, 4u + gp[edx], 4, gp[ebx]);
                gp[edi] = this->read(0x122862u, 8u + gp[edi], 4);
                set_low_byte(gp[ebx], this->read(0x122865u, 0x24u + gp[esp], 1));
                gp[ebp] = flags.increment(gp[ebp], 4, false);
                this->store(0x12286au, 8u + gp[edx], 4, gp[edi]);
                gp[esi] = flags.plus(gp[esi], 0xcu, 4);
            }

            // Vertex 2: [ecx + 4]
            xmm[1] = _mm_set_ss(as_f32(this->read(0x122870u, 8u + gp[ecx], 4)));
            xmm[1] = _mm_mul_ss(xmm[1], _mm_set_ss(as_f32(this->read(0x122875u, 4u + gp[eax], 4))));
            xmm[2] = xmm[0];
            xmm[0] = _mm_set_ss(as_f32(this->read(0x12287du, gp[eax], 4)));
            xmm[0] = _mm_mul_ss(xmm[0], _mm_set_ss(as_f32(this->read(0x122881u, 4u + gp[ecx], 4))));
            xmm[0] = _mm_add_ss(xmm[0], xmm[1]);
            xmm[1] = _mm_set_ss(as_f32(this->read(0x12288au, 0xcu + gp[ecx], 4)));
            xmm[1] = _mm_mul_ss(xmm[1], _mm_set_ss(as_f32(this->read(0x12288fu, 8u + gp[eax], 4))));
            xmm[0] = _mm_add_ss(xmm[0], xmm[1]);
            xmm[0] = _mm_sub_ss(xmm[0], _mm_set_ss(as_f32(this->read(0x122898u, 0xcu + gp[eax], 4))));
            xmm[0] = _mm_sub_ss(xmm[0], xmm[5]);
            flags.scalar_compare(xmm[0], xmm[6], false);
            if (!flags.cf) set_low_byte(gp[edx], 1u);
            else set_low_byte(gp[edx], flags.logic(0u, 1));
            flags.minus(gp[edx] & 0xffu, gp[ebx] & 0xffu, 1);
            this->store(0x1228aeu, 0x24u + gp[esp], 1, gp[edx] & 0xffu);
            if (!flags.zf) {
                flags.minus(gp[ebp], this->read(0x1228b4u, 0x30u + gp[esp], 4), 4);
                if (flags.sf == flags.of) return -1;
                xmm[1] = _mm_set_ss(as_f32(this->read(0x1228beu, 4u + gp[ecx], 4)));
                xmm[1] = _mm_sub_ss(xmm[1], _mm_set_ss(as_f32(this->read(0x1228c3u, 0xfffffff8u + gp[ecx], 4))));
                xmm[3] = _mm_set_ss(as_f32(this->read(0x1228c8u, 8u + gp[ecx], 4)));
                xmm[4] = _mm_set_ss(as_f32(this->read(0x1228cdu, 0xcu + gp[ecx], 4)));
                xmm[3] = _mm_sub_ss(xmm[3], _mm_set_ss(as_f32(this->read(0x1228d2u, 0xfffffffcu + gp[ecx], 4))));
                xmm[4] = _mm_sub_ss(xmm[4], _mm_set_ss(as_f32(this->read(0x1228d7u, gp[ecx], 4))));
                xmm[7] = _mm_sub_ss(xmm[2], xmm[0]);
                xmm[2] = _mm_div_ss(xmm[2], xmm[7]);
                xmm[1] = _mm_add_ss(_mm_mul_ss(xmm[1], xmm[2]), _mm_set_ss(as_f32(this->read(0x1228eau, 0xfffffff8u + gp[ecx], 4))));
                this->store(0x1228efu, gp[esi], 4, as_u32(_mm_cvtss_f32(xmm[1])));
                xmm[1] = _mm_add_ss(_mm_mul_ss(xmm[2], xmm[3]), _mm_set_ss(as_f32(this->read(0x1228fau, 0xfffffffcu + gp[ecx], 4))));
                this->store(0x1228ffu, 4u + gp[esi], 4, as_u32(_mm_cvtss_f32(xmm[1])));
                xmm[2] = _mm_add_ss(_mm_mul_ss(xmm[2], xmm[4]), _mm_set_ss(as_f32(this->read(0x122908u, gp[ecx], 4))));
                this->store(0x12290cu, 8u + gp[esi], 4, as_u32(_mm_cvtss_f32(xmm[2])));
                gp[ebp] = flags.increment(gp[ebp], 4, false);
                gp[esi] = flags.plus(gp[esi], 0xcu, 4);
            }
            flags.minus(gp[edx] & 0xffu, this->read(0x122915u, 0x20u + gp[esp], 1), 1);
            if (flags.zf) {
                flags.minus(gp[ebp], this->read(0x12291bu, 0x30u + gp[esp], 4), 4);
                if (flags.sf == flags.of) return -1;
                gp[edx] = 4u + gp[ecx];
                gp[ebx] = this->read(0x122928u, gp[edx], 4);
                gp[edi] = gp[esi];
                this->store(0x12292cu, gp[edi], 4, gp[ebx]);
                gp[ebx] = this->read(0x12292eu, 4u + gp[edx], 4);
                this->store(0x122931u, 4u + gp[edi], 4, gp[ebx]);
                gp[edx] = this->read(0x122934u, 8u + gp[edx], 4);
                this->store(0x122937u, 8u + gp[edi], 4, gp[edx]);
                set_low_byte(gp[edx], this->read(0x12293au, 0x24u + gp[esp], 1));
                gp[ebp] = flags.increment(gp[ebp], 4, false);
                gp[esi] = flags.plus(gp[esi], 0xcu, 4);
            }

            // Vertex 3: [ecx + 0x10]
            xmm[1] = _mm_set_ss(as_f32(this->read(0x122942u, 0x14u + gp[ecx], 4)));
            xmm[1] = _mm_mul_ss(xmm[1], _mm_set_ss(as_f32(this->read(0x122947u, 4u + gp[eax], 4))));
            xmm[2] = xmm[0];
            xmm[0] = _mm_set_ss(as_f32(this->read(0x12294fu, gp[eax], 4)));
            xmm[0] = _mm_mul_ss(xmm[0], _mm_set_ss(as_f32(this->read(0x122953u, 0x10u + gp[ecx], 4))));
            xmm[0] = _mm_add_ss(xmm[0], xmm[1]);
            xmm[1] = _mm_set_ss(as_f32(this->read(0x12295cu, 0x18u + gp[ecx], 4)));
            xmm[1] = _mm_mul_ss(xmm[1], _mm_set_ss(as_f32(this->read(0x122961u, 8u + gp[eax], 4))));
            gp[edi] = 0x10u + gp[ecx];
            xmm[0] = _mm_add_ss(xmm[0], xmm[1]);
            xmm[0] = _mm_sub_ss(xmm[0], _mm_set_ss(as_f32(this->read(0x12296du, 0xcu + gp[eax], 4))));
            xmm[0] = _mm_sub_ss(xmm[0], xmm[5]);
            flags.scalar_compare(xmm[0], xmm[6], false);
            if (!flags.cf) set_low_byte(gp[ebx], 1u);
            else set_low_byte(gp[ebx], flags.logic(0u, 1));
            flags.minus(gp[ebx] & 0xffu, gp[edx] & 0xffu, 1);
            this->store(0x122983u, 0x24u + gp[esp], 1, gp[ebx] & 0xffu);
            if (!flags.zf) {
                flags.minus(gp[ebp], this->read(0x122989u, 0x30u + gp[esp], 4), 4);
                if (flags.sf == flags.of) return -1;
                xmm[1] = _mm_set_ss(as_f32(this->read(0x122993u, gp[edi], 4)));
                xmm[1] = _mm_sub_ss(xmm[1], _mm_set_ss(as_f32(this->read(0x122997u, 4u + gp[ecx], 4))));
                xmm[3] = _mm_set_ss(as_f32(this->read(0x12299cu, 0x14u + gp[ecx], 4)));
                xmm[4] = _mm_set_ss(as_f32(this->read(0x1229a1u, 0x18u + gp[ecx], 4)));
                xmm[3] = _mm_sub_ss(xmm[3], _mm_set_ss(as_f32(this->read(0x1229a6u, 8u + gp[ecx], 4))));
                xmm[4] = _mm_sub_ss(xmm[4], _mm_set_ss(as_f32(this->read(0x1229abu, 0xcu + gp[ecx], 4))));
                xmm[7] = _mm_sub_ss(xmm[2], xmm[0]);
                xmm[2] = _mm_div_ss(xmm[2], xmm[7]);
                xmm[1] = _mm_add_ss(_mm_mul_ss(xmm[1], xmm[2]), _mm_set_ss(as_f32(this->read(0x1229bfu, 4u + gp[ecx], 4))));
                this->store(0x1229c4u, gp[esi], 4, as_u32(_mm_cvtss_f32(xmm[1])));
                xmm[1] = _mm_add_ss(_mm_mul_ss(xmm[2], xmm[3]), _mm_set_ss(as_f32(this->read(0x1229cfu, 8u + gp[ecx], 4))));
                this->store(0x1229d4u, 4u + gp[esi], 4, as_u32(_mm_cvtss_f32(xmm[1])));
                xmm[2] = _mm_add_ss(_mm_mul_ss(xmm[2], xmm[4]), _mm_set_ss(as_f32(this->read(0x1229ddu, 0xcu + gp[ecx], 4))));
                this->store(0x1229e2u, 8u + gp[esi], 4, as_u32(_mm_cvtss_f32(xmm[2])));
                gp[ebp] = flags.increment(gp[ebp], 4, false);
                gp[esi] = flags.plus(gp[esi], 0xcu, 4);
            }
            flags.minus(gp[ebx] & 0xffu, this->read(0x1229ebu, 0x20u + gp[esp], 1), 1);
            if (flags.zf) {
                flags.minus(gp[ebp], this->read(0x1229f1u, 0x30u + gp[esp], 4), 4);
                if (flags.sf == flags.of) return -1;
                gp[eax] = gp[edi];
                gp[ebx] = this->read(0x1229fdu, gp[eax], 4);
                gp[edx] = gp[esi];
                this->store(0x122a01u, gp[edx], 4, gp[ebx]);
                gp[ebx] = this->read(0x122a03u, 4u + gp[eax], 4);
                this->store(0x122a06u, 4u + gp[edx], 4, gp[ebx]);
                gp[eax] = this->read(0x122a09u, 8u + gp[eax], 4);
                set_low_byte(gp[ebx], this->read(0x122a0cu, 0x24u + gp[esp], 1));
                this->store(0x122a10u, 8u + gp[edx], 4, gp[eax]);
                gp[eax] = this->read(0x122a13u, 0x1cu + gp[esp], 4);
                gp[ebp] = flags.increment(gp[ebp], 4, false);
                gp[esi] = flags.plus(gp[esi], 0xcu, 4);
            }

            gp[edx] = this->read(0x122a1bu, 0x14u + gp[esp], 4);
            this->store(0x122a1fu, 0x13u + gp[esp], 1, gp[ebx] & 0xffu);
            gp[ebx] = this->read(0x122a23u, 0x28u + gp[esp], 4);
            gp[edx] = flags.plus(gp[edx], 4u, 4);
            gp[ebx] = flags.plus(gp[ebx], 0xfffffffdu, 4);
            gp[ecx] = flags.plus(gp[ecx], 0x30u, 4);
            flags.minus(gp[edx], gp[ebx], 4);
            this->store(0x122a32u, 0x14u + gp[esp], 4, gp[edx]);
        } while (flags.sf != flags.of);
        gp[ecx] = this->read(0x122a3cu, 0x2cu + gp[esp], 4);
        gp[esi] = this->read(0x122a40u, 0x28u + gp[esp], 4);
        return 1;
    }

    // Returns -1 on capacity cap, 0 if skipped, 1 if ran tail
    int clip_scalar_tail() {
        auto &gp = this->gp;
        auto &flags = this->flags;
        auto &xmm = this->s.xmm;
        flags.minus(gp[edx], gp[esi], 4);
        if (flags.sf == flags.of) return 0;

        gp[ebx] = this->read(0x122a4cu, 0x34u + gp[esp], 4);
        gp[esi] = gp[ebp] + gp[ebp] * 2u;
        gp[edx] = gp[edx] + gp[edx] * 2u;
        gp[esi] = gp[ebx] + gp[esi] * 4u;
        set_low_byte(gp[ebx], this->read(0x122a5au, 0x13u + gp[esp], 1));
        gp[ecx] = gp[ecx] + gp[edx] * 4u;
        do {
            xmm[2] = _mm_set_ss(as_f32(this->read(0x122a61u, gp[eax], 4)));
            xmm[2] = _mm_mul_ss(xmm[2], _mm_set_ss(as_f32(this->read(0x122a65u, gp[ecx], 4))));
            xmm[1] = _mm_set_ss(as_f32(this->read(0x122a69u, 8u + gp[ecx], 4)));
            xmm[1] = _mm_mul_ss(xmm[1], _mm_set_ss(as_f32(this->read(0x122a6eu, 8u + gp[eax], 4))));
            xmm[2] = _mm_add_ss(xmm[2], xmm[1]);
            xmm[1] = _mm_set_ss(as_f32(this->read(0x122a77u, 4u + gp[ecx], 4)));
            xmm[1] = _mm_mul_ss(xmm[1], _mm_set_ss(as_f32(this->read(0x122a7cu, 4u + gp[eax], 4))));
            xmm[2] = _mm_add_ss(xmm[2], xmm[1]);
            xmm[2] = _mm_sub_ss(xmm[2], _mm_set_ss(as_f32(this->read(0x122a85u, 0xcu + gp[eax], 4))));
            xmm[2] = _mm_sub_ss(xmm[2], xmm[5]);
            flags.scalar_compare(xmm[2], xmm[6], false);
            if (!flags.cf) set_low_byte(gp[edx], 1u);
            else set_low_byte(gp[edx], flags.logic(0u, 1));
            flags.minus(gp[edx] & 0xffu, gp[ebx] & 0xffu, 1);
            this->store(0x122a9bu, 0x24u + gp[esp], 1, gp[edx] & 0xffu);
            if (!flags.zf) {
                flags.minus(gp[ebp], this->read(0x122aa1u, 0x30u + gp[esp], 4), 4);
                if (flags.sf == flags.of) return -1;
                xmm[1] = _mm_set_ss(as_f32(this->read(0x122aabu, gp[ecx], 4)));
                xmm[1] = _mm_sub_ss(xmm[1], _mm_set_ss(as_f32(this->read(0x122aafu, gp[edi], 4))));
                xmm[3] = _mm_set_ss(as_f32(this->read(0x122ab3u, 4u + gp[ecx], 4)));
                xmm[4] = _mm_set_ss(as_f32(this->read(0x122ab8u, 8u + gp[ecx], 4)));
                xmm[3] = _mm_sub_ss(xmm[3], _mm_set_ss(as_f32(this->read(0x122abdu, 4u + gp[edi], 4))));
                xmm[4] = _mm_sub_ss(xmm[4], _mm_set_ss(as_f32(this->read(0x122ac2u, 8u + gp[edi], 4))));
                xmm[7] = _mm_sub_ss(xmm[0], xmm[2]);
                xmm[0] = _mm_div_ss(xmm[0], xmm[7]);
                xmm[1] = _mm_add_ss(_mm_mul_ss(xmm[1], xmm[0]), _mm_set_ss(as_f32(this->read(0x122ad6u, gp[edi], 4))));
                this->store(0x122adau, gp[esi], 4, as_u32(_mm_cvtss_f32(xmm[1])));
                xmm[1] = _mm_add_ss(_mm_mul_ss(xmm[0], xmm[3]), _mm_set_ss(as_f32(this->read(0x122ae5u, 4u + gp[edi], 4))));
                this->store(0x122aeau, 4u + gp[esi], 4, as_u32(_mm_cvtss_f32(xmm[1])));
                xmm[0] = _mm_add_ss(_mm_mul_ss(xmm[0], xmm[4]), _mm_set_ss(as_f32(this->read(0x122af3u, 8u + gp[edi], 4))));
                this->store(0x122af8u, 8u + gp[esi], 4, as_u32(_mm_cvtss_f32(xmm[0])));
                gp[ebp] = flags.increment(gp[ebp], 4, false);
                gp[esi] = flags.plus(gp[esi], 0xcu, 4);
            }
            flags.minus(gp[edx] & 0xffu, this->read(0x122b01u, 0x20u + gp[esp], 1), 1);
            if (flags.zf) {
                flags.minus(gp[ebp], this->read(0x122b07u, 0x30u + gp[esp], 4), 4);
                if (flags.sf == flags.of) return -1;
                gp[edx] = gp[ecx];
                gp[ebx] = this->read(0x122b0fu, gp[edx], 4);
                gp[edi] = gp[esi];
                this->store(0x122b13u, gp[edi], 4, gp[ebx]);
                gp[ebx] = this->read(0x122b15u, 4u + gp[edx], 4);
                this->store(0x122b18u, 4u + gp[edi], 4, gp[ebx]);
                gp[edx] = this->read(0x122b1bu, 8u + gp[edx], 4);
                this->store(0x122b1eu, 8u + gp[edi], 4, gp[edx]);
                set_low_byte(gp[edx], this->read(0x122b21u, 0x24u + gp[esp], 1));
                gp[ebp] = flags.increment(gp[ebp], 4, false);
                gp[esi] = flags.plus(gp[esi], 0xcu, 4);
            }
            set_low_byte(gp[ebx], gp[edx] & 0xffu);
            gp[edx] = this->read(0x122b2bu, 0x14u + gp[esp], 4);
            gp[edx] = flags.increment(gp[edx], 4, false);
            gp[edi] = gp[ecx];
            gp[ecx] = flags.plus(gp[ecx], 0xcu, 4);
            flags.minus(gp[edx], this->read(0x122b35u, 0x28u + gp[esp], 4), 4);
            xmm[0] = xmm[2];
            this->store(0x122b3cu, 0x14u + gp[esp], 4, gp[edx]);
        } while (flags.sf != flags.of);
        return 1;
    }

    void epilogue_normal() {
        this->gp[edi] = this->pop(0x122b46u);
        this->gp[ebx] = this->pop(0x122b47u);
        epilogue_empty();
    }

    void epilogue_empty() {
        auto &gp = this->gp;
        gp[esi] = this->pop(0x122b48u);
        gp[eax] = gp[ebp];
        gp[ebp] = this->pop(0x122b4bu);
        gp[esp] = this->flags.plus(gp[esp], logic::kFrameBytes, 4);
    }

    void run() {
        const auto outcome = logic::light_portal_clip_polygon_3d_plane::clip(*this);
        this->reached(unsigned(outcome));
        this->ret(0x122b4fu, 28u);
        this->publish(0x122b4fu);
    }
};

template<class State, class Reference>
inline bool bridge(State &s, Reference &&reference) {
    return run_owner(
        s, 0x122640u, 0x122b4fu, reference_mode(), verify_mode(), coverage(), summary(),
        std::forward<Reference>(reference),
        [&](State &v, std::uint32_t *c, Trace<State> *t) {
            return Adapter<State>{v, c, t};
        });
}
} // namespace halo2::native_light_portal_clip_polygon_3d_plane_detail
