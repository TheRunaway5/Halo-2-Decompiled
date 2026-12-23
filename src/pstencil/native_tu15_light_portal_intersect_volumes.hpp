#pragma once
// Boundary adapter for portal frustum volume intersection, 1677B0
// (native_tu15_light_portal_intersect_volumes_systems.hpp).
// ABI: custom register + stdcall (ECX=volA, [ESP+4]=portal_rec, [ESP+8]=volB, [ESP+C]=out_rec, [ESP+10]=build_hull), RET 16.
// HALO2_REFERENCE_LIGHT_PORTAL_INTERSECT_VOLUMES=1 restores the translated body.
// HALO2_VERIFY_LIGHT_PORTAL_INTERSECT_VOLUMES=1 records the native run and replays
// the unmodified translated body against it.
#include "pstencil/native_tu15_light_portal_intersect_volumes_systems.hpp"
#include "gameplay/native_tu15_small_queries_common.hpp"
#include <bit>
#include <cstdint>
#include <xmmintrin.h>

namespace halo2::native_light_portal_intersect_volumes_detail {
using native_object_tick_detail::Trace;
using namespace native_object_tick_detail::boundary;
using native_small_queries_detail::flag;
using native_small_queries_detail::VerifySummary;
using native_small_queries_detail::run_owner;
namespace logic = halo2::native_light_portal_intersect_volumes;
using Outcome = logic::light_portal_intersect_volumes::Outcome;

inline bool reference_mode() {
    static const bool v = flag("HALO2_REFERENCE_LIGHT_PORTAL_INTERSECT_VOLUMES");
    return v;
}
inline bool verify_mode() {
    static const bool v = flag("HALO2_VERIFY_LIGHT_PORTAL_INTERSECT_VOLUMES");
    return v;
}
enum Branch : unsigned {
    plane_frustum_rejected,
    plane_frustum_hit_no_hull,
    plane_frustum_hit_with_hull,
    direct_frustum_rejected,
    direct_frustum_hit_with_hull,
    branch_count,
};
static_assert(unsigned(Outcome::direct_frustum_hit_with_hull) + 1u == Branch::branch_count);
inline std::atomic<std::uint64_t> &coverage() { static std::atomic<std::uint64_t> v{0}; return v; }
inline VerifySummary &summary() { static VerifySummary v{"Light portal intersect volumes"}; return v; }

template<class State, class Route>
struct Adapter : Port<State> {
    static void set_low_word(std::uint32_t &reg, std::uint32_t v) { reg = (reg & 0xffff0000u) | (v & 0xffffu); }
    Route &route;
    std::uint32_t ret_pc = 0x167eddu;

    Adapter(State &s, std::uint32_t *c, Trace<State> *t, Route &r)
        : Port<State>(s, c, t, {}), route(r) {}

    static float as_f32(std::uint32_t bits) { return std::bit_cast<float>(bits); }
    static std::uint32_t as_u32(float v) { return std::bit_cast<std::uint32_t>(v); }
    static std::uint32_t sign_extend16(std::uint32_t v) {
        return std::uint32_t(std::int32_t(std::int16_t(v & 0xffffu)));
    }

    bool prologue_and_init_edge_tables() {
        auto &gp = this->gp;
        auto &flags = this->flags;
        gp[esp] = flags.minus(gp[esp], logic::kFrameBytes, 4);
        this->push(0x1677b6u, gp[ebx]);
        this->push(0x1677b7u, gp[ebp]);
        gp[edx] = 3u;
        this->push(0x1677bdu, gp[esi]);
        gp[esi] = flags.logic(0u, 4);
        gp[ebp] = 4u;
        this->push(0x1677c5u, gp[edi]);
        gp[edi] = 1u;
        gp[eax] = 2u;
        this->store(0x1677d0u, 0xb0u + gp[esp], 4, gp[edx]);
        this->store(0x1677d7u, 0xb4u + gp[esp], 4, gp[edx]);
        this->store(0x1677deu, 0xe0u + gp[esp], 4, gp[edx]);
        this->store(0x1677e5u, 0xf0u + gp[esp], 4, gp[edx]);
        this->store(0x1677ecu, 0xf4u + gp[esp], 4, gp[edx]);
        gp[ebx] = 5u;
        this->store(0x1677f8u, 0x140u + gp[esp], 4, gp[edx]);
        gp[edx] = this->read(0x1677ffu, 8u + gp[ecx], 4);
        flags.minus(gp[edx], 0xffffffffu, 4);
        this->store(0x167805u, 0xa4u + gp[esp], 4, gp[esi]);
        this->store(0x16780cu, 0xa8u + gp[esp], 4, gp[edi]);
        this->store(0x167813u, 0xacu + gp[esp], 4, gp[edi]);
        this->store(0x16781au, 0xc0u + gp[esp], 4, gp[esi]);
        this->store(0x167821u, 0xc8u + gp[esp], 4, gp[esi]);
        this->store(0x167828u, 0xd0u + gp[esp], 4, gp[edi]);
        this->store(0x16782fu, 0xe4u + gp[esp], 4, gp[esi]);
        this->store(0x167836u, 0xe8u + gp[esp], 4, gp[edi]);
        this->store(0x16783du, 0xecu + gp[esp], 4, gp[edi]);
        gp[edi] = 7u;
        this->store(0x167849u, 0x100u + gp[esp], 4, gp[esi]);
        gp[esi] = 6u;
        this->store(0x167855u, 0xb8u + gp[esp], 4, gp[eax]);
        this->store(0x16785cu, 0xbcu + gp[esp], 4, gp[eax]);
        this->store(0x167863u, 0xc4u + gp[esp], 4, gp[ebp]);
        this->store(0x16786au, 0xccu + gp[esp], 4, gp[ebp]);
        this->store(0x167871u, 0xd4u + gp[esp], 4, gp[ebp]);
        this->store(0x167878u, 0xd8u + gp[esp], 4, gp[eax]);
        this->store(0x16787fu, 0xdcu + gp[esp], 4, gp[ebp]);
        this->store(0x167886u, 0xf8u + gp[esp], 4, gp[eax]);
        this->store(0x16788du, 0xfcu + gp[esp], 4, gp[eax]);
        this->store(0x167894u, 0x104u + gp[esp], 4, gp[ebp]);
        this->store(0x16789bu, 0x108u + gp[esp], 4, gp[ebx]);
        this->store(0x1678a2u, 0x10cu + gp[esp], 4, gp[ebx]);
        this->store(0x1678a9u, 0x110u + gp[esp], 4, gp[edi]);
        this->store(0x1678b0u, 0x114u + gp[esp], 4, gp[edi]);
        this->store(0x1678b7u, 0x118u + gp[esp], 4, gp[esi]);
        this->store(0x1678beu, 0x11cu + gp[esp], 4, gp[esi]);
        this->store(0x1678c5u, 0x120u + gp[esp], 4, gp[ebp]);
        this->store(0x1678ccu, 0x124u + gp[esp], 4, gp[ebp]);
        this->store(0x1678d3u, 0x128u + gp[esp], 4, 0u);
        this->store(0x1678deu, 0x12cu + gp[esp], 4, gp[ebx]);
        this->store(0x1678e5u, 0x130u + gp[esp], 4, 1u);
        this->store(0x1678f0u, 0x134u + gp[esp], 4, gp[esi]);
        this->store(0x1678f7u, 0x138u + gp[esp], 4, gp[eax]);
        this->store(0x1678feu, 0x13cu + gp[esp], 4, gp[edi]);
        return !flags.zf;
    }

    void build_plane_intersected_frustum() {
        auto &gp = this->gp;
        auto &flags = this->flags;
        auto &xmm = this->s.xmm;

        gp[eax] = this->read(0x16790bu, logic::globals::kLightWorldState, 4);
        gp[eax] = this->read(0x167910u, 0x18u + gp[eax], 4);
        gp[edi] = this->read(0x167913u, 0xcu + gp[eax], 4);

        // Ray 0 (0xd8, 0xdc, 0xe0) -> far vertex 0 (0x74..0x7c)
        xmm[1] = _mm_set_ss(as_f32(this->read(0x167916u, 0xdcu + gp[ecx], 4)));
        xmm[0] = _mm_set_ss(as_f32(this->read(0x16791eu, 0xe0u + gp[ecx], 4)));
        xmm[2] = _mm_xor_ps(xmm[2], xmm[2]);
        xmm[3] = _mm_set_ss(as_f32(this->read(0x167929u, logic::globals::kOneFloat, 4)));
        gp[edx] = flags.shift(gp[edx], 4u, 4);
        xmm[0] = _mm_mul_ss(xmm[0], _mm_set_ss(as_f32(this->read(0x167934u, 8u + gp[edx] + gp[edi], 4))));
        xmm[1] = _mm_mul_ss(xmm[1], _mm_set_ss(as_f32(this->read(0x16793au, 4u + gp[edx] + gp[edi], 4))));
        gp[edx] = flags.plus(gp[edx], gp[edi], 4);
        xmm[1] = _mm_add_ss(xmm[1], xmm[0]);
        xmm[0] = _mm_set_ss(as_f32(this->read(0x167946u, gp[edx], 4)));
        xmm[0] = _mm_mul_ss(xmm[0], _mm_set_ss(as_f32(this->read(0x16794au, 0xd8u + gp[ecx], 4))));
        xmm[1] = _mm_add_ss(xmm[1], xmm[0]);
        flags.scalar_compare(xmm[1], xmm[2], true);
        {
            const std::uint32_t ah = (flags.bits() | 2u) & 0xffu;
            gp[eax] = (gp[eax] & 0xffff00ffu) | (ah << 8u);
            flags.logic(ah & 0x44u, 1);
        }
        if (flags.pf) {
            xmm[0] = _mm_set_ss(as_f32(this->read(0x16795fu, 0x58u + gp[ecx], 4)));
            xmm[0] = _mm_mul_ss(xmm[0], _mm_set_ss(as_f32(this->read(0x167964u, 4u + gp[edx], 4))));
            xmm[4] = _mm_set_ss(as_f32(this->read(0x167969u, 0x5cu + gp[ecx], 4)));
            xmm[4] = _mm_mul_ss(xmm[4], _mm_set_ss(as_f32(this->read(0x16796eu, 8u + gp[edx], 4))));
            xmm[0] = _mm_add_ss(xmm[0], xmm[4]);
            xmm[4] = _mm_set_ss(as_f32(this->read(0x167977u, gp[edx], 4)));
            xmm[4] = _mm_mul_ss(xmm[4], _mm_set_ss(as_f32(this->read(0x16797bu, 0x54u + gp[ecx], 4))));
            xmm[0] = _mm_sub_ss(_mm_add_ss(xmm[0], xmm[4]), _mm_set_ss(as_f32(this->read(0x167984u, 0xcu + gp[edx], 4))));
            xmm[4] = _mm_div_ss(xmm[3], xmm[1]);
            xmm[0] = _mm_mul_ss(xmm[0], xmm[4]);
        } else {
            xmm[0] = xmm[2];
        }
        xmm[1] = _mm_set_ss(as_f32(this->read(0x167999u, 0xd8u + gp[ecx], 4)));
        xmm[1] = _mm_mul_ss(xmm[1], xmm[0]);
        xmm[1] = _mm_add_ss(xmm[1], _mm_set_ss(as_f32(this->read(0x1679a5u, 0x54u + gp[ecx], 4))));
        this->store(0x1679aau, 0x74u + gp[esp], 4, as_u32(_mm_cvtss_f32(xmm[1])));
        xmm[1] = _mm_set_ss(as_f32(this->read(0x1679b0u, 0xdcu + gp[ecx], 4)));
        xmm[1] = _mm_mul_ss(xmm[1], xmm[0]);
        xmm[1] = _mm_add_ss(xmm[1], _mm_set_ss(as_f32(this->read(0x1679bcu, 0x58u + gp[ecx], 4))));
        this->store(0x1679c1u, 0x78u + gp[esp], 4, as_u32(_mm_cvtss_f32(xmm[1])));
        xmm[1] = _mm_set_ss(as_f32(this->read(0x1679c7u, 0xe0u + gp[ecx], 4)));
        xmm[1] = _mm_mul_ss(xmm[1], xmm[0]);
        xmm[1] = _mm_add_ss(xmm[1], _mm_set_ss(as_f32(this->read(0x1679d3u, 0x5cu + gp[ecx], 4))));

        // Ray 1 (0xe4, 0xe8, 0xec) + copy near vertex 0 (0x24 -> 0x44)
        xmm[0] = _mm_set_ss(as_f32(this->read(0x1679d8u, 0xecu + gp[ecx], 4)));
        xmm[0] = _mm_mul_ss(xmm[0], _mm_set_ss(as_f32(this->read(0x1679e0u, 8u + gp[edx], 4))));
        gp[eax] = 0x24u + gp[ecx];
        gp[esi] = this->read(0x1679e8u, gp[eax], 4);
        this->store(0x1679eau, 0x7cu + gp[esp], 4, as_u32(_mm_cvtss_f32(xmm[1])));
        xmm[1] = _mm_set_ss(as_f32(this->read(0x1679f0u, 0xe8u + gp[ecx], 4)));
        xmm[1] = _mm_mul_ss(xmm[1], _mm_set_ss(as_f32(this->read(0x1679f8u, 4u + gp[edx], 4))));
        xmm[1] = _mm_add_ss(xmm[1], xmm[0]);
        xmm[0] = _mm_set_ss(as_f32(this->read(0x167a01u, gp[edx], 4)));
        xmm[0] = _mm_mul_ss(xmm[0], _mm_set_ss(as_f32(this->read(0x167a05u, 0xe4u + gp[ecx], 4))));
        this->store(0x167a0du, 0x44u + gp[esp], 4, gp[esi]);
        gp[esi] = this->read(0x167a11u, 4u + gp[eax], 4);
        gp[eax] = this->read(0x167a14u, 8u + gp[eax], 4);
        xmm[1] = _mm_add_ss(xmm[1], xmm[0]);
        flags.scalar_compare(xmm[1], xmm[2], true);
        this->store(0x167a1eu, 0x4cu + gp[esp], 4, gp[eax]);
        {
            const std::uint32_t ah = (flags.bits() | 2u) & 0xffu;
            gp[eax] = (gp[eax] & 0xffff00ffu) | (ah << 8u);
            flags.logic(ah & 0x44u, 1);
        }
        this->store(0x167a26u, 0x48u + gp[esp], 4, gp[esi]);
        if (flags.pf) {
            xmm[0] = _mm_set_ss(as_f32(this->read(0x167a2cu, 0x58u + gp[ecx], 4)));
            xmm[0] = _mm_mul_ss(xmm[0], _mm_set_ss(as_f32(this->read(0x167a31u, 4u + gp[edx], 4))));
            xmm[4] = _mm_set_ss(as_f32(this->read(0x167a36u, 0x5cu + gp[ecx], 4)));
            xmm[4] = _mm_mul_ss(xmm[4], _mm_set_ss(as_f32(this->read(0x167a3bu, 8u + gp[edx], 4))));
            xmm[0] = _mm_add_ss(xmm[0], xmm[4]);
            xmm[4] = _mm_set_ss(as_f32(this->read(0x167a44u, gp[edx], 4)));
            xmm[4] = _mm_mul_ss(xmm[4], _mm_set_ss(as_f32(this->read(0x167a48u, 0x54u + gp[ecx], 4))));
            xmm[0] = _mm_sub_ss(_mm_add_ss(xmm[0], xmm[4]), _mm_set_ss(as_f32(this->read(0x167a51u, 0xcu + gp[edx], 4))));
            xmm[4] = _mm_div_ss(xmm[3], xmm[1]);
            xmm[0] = _mm_mul_ss(xmm[0], xmm[4]);
        } else {
            xmm[0] = xmm[2];
        }
        xmm[1] = _mm_set_ss(as_f32(this->read(0x167a66u, 0xe4u + gp[ecx], 4)));
        xmm[1] = _mm_mul_ss(xmm[1], xmm[0]);
        xmm[1] = _mm_add_ss(xmm[1], _mm_set_ss(as_f32(this->read(0x167a72u, 0x54u + gp[ecx], 4))));
        this->store(0x167a77u, 0x80u + gp[esp], 4, as_u32(_mm_cvtss_f32(xmm[1])));
        xmm[1] = _mm_set_ss(as_f32(this->read(0x167a80u, 0xe8u + gp[ecx], 4)));
        xmm[1] = _mm_mul_ss(xmm[1], xmm[0]);
        xmm[1] = _mm_add_ss(xmm[1], _mm_set_ss(as_f32(this->read(0x167a8cu, 0x58u + gp[ecx], 4))));
        this->store(0x167a91u, 0x84u + gp[esp], 4, as_u32(_mm_cvtss_f32(xmm[1])));
        xmm[1] = _mm_set_ss(as_f32(this->read(0x167a9au, 0xecu + gp[ecx], 4)));
        xmm[1] = _mm_mul_ss(xmm[1], xmm[0]);
        xmm[1] = _mm_add_ss(xmm[1], _mm_set_ss(as_f32(this->read(0x167aa6u, 0x5cu + gp[ecx], 4))));

        // Ray 2 (0xf0, 0xf4, 0xf8) + copy near vertex 1 (0x30 -> 0x50)
        xmm[0] = _mm_set_ss(as_f32(this->read(0x167aabu, 0xf8u + gp[ecx], 4)));
        xmm[0] = _mm_mul_ss(xmm[0], _mm_set_ss(as_f32(this->read(0x167ab3u, 8u + gp[edx], 4))));
        gp[eax] = 0x30u + gp[ecx];
        gp[esi] = this->read(0x167abbu, gp[eax], 4);
        this->store(0x167abdu, 0x88u + gp[esp], 4, as_u32(_mm_cvtss_f32(xmm[1])));
        xmm[1] = _mm_set_ss(as_f32(this->read(0x167ac6u, 0xf4u + gp[ecx], 4)));
        xmm[1] = _mm_mul_ss(xmm[1], _mm_set_ss(as_f32(this->read(0x167aceu, 4u + gp[edx], 4))));
        xmm[1] = _mm_add_ss(xmm[1], xmm[0]);
        xmm[0] = _mm_set_ss(as_f32(this->read(0x167ad7u, gp[edx], 4)));
        xmm[0] = _mm_mul_ss(xmm[0], _mm_set_ss(as_f32(this->read(0x167adbu, 0xf0u + gp[ecx], 4))));
        this->store(0x167ae3u, 0x50u + gp[esp], 4, gp[esi]);
        gp[esi] = this->read(0x167ae7u, 4u + gp[eax], 4);
        gp[eax] = this->read(0x167aeau, 8u + gp[eax], 4);
        xmm[1] = _mm_add_ss(xmm[1], xmm[0]);
        flags.scalar_compare(xmm[1], xmm[2], true);
        this->store(0x167af4u, 0x58u + gp[esp], 4, gp[eax]);
        {
            const std::uint32_t ah = (flags.bits() | 2u) & 0xffu;
            gp[eax] = (gp[eax] & 0xffff00ffu) | (ah << 8u);
            flags.logic(ah & 0x44u, 1);
        }
        this->store(0x167afcu, 0x54u + gp[esp], 4, gp[esi]);
        if (flags.pf) {
            xmm[0] = _mm_set_ss(as_f32(this->read(0x167b02u, 0x58u + gp[ecx], 4)));
            xmm[0] = _mm_mul_ss(xmm[0], _mm_set_ss(as_f32(this->read(0x167b07u, 4u + gp[edx], 4))));
            xmm[4] = _mm_set_ss(as_f32(this->read(0x167b0cu, 0x5cu + gp[ecx], 4)));
            xmm[4] = _mm_mul_ss(xmm[4], _mm_set_ss(as_f32(this->read(0x167b11u, 8u + gp[edx], 4))));
            xmm[0] = _mm_add_ss(xmm[0], xmm[4]);
            xmm[4] = _mm_set_ss(as_f32(this->read(0x167b1au, gp[edx], 4)));
            xmm[4] = _mm_mul_ss(xmm[4], _mm_set_ss(as_f32(this->read(0x167b1eu, 0x54u + gp[ecx], 4))));
            xmm[0] = _mm_sub_ss(_mm_add_ss(xmm[0], xmm[4]), _mm_set_ss(as_f32(this->read(0x167b27u, 0xcu + gp[edx], 4))));
            xmm[4] = _mm_div_ss(xmm[3], xmm[1]);
            xmm[0] = _mm_mul_ss(xmm[0], xmm[4]);
        } else {
            xmm[0] = xmm[2];
        }
        xmm[1] = _mm_set_ss(as_f32(this->read(0x167b3cu, 0xf0u + gp[ecx], 4)));
        xmm[1] = _mm_mul_ss(xmm[1], xmm[0]);
        xmm[1] = _mm_add_ss(xmm[1], _mm_set_ss(as_f32(this->read(0x167b48u, 0x54u + gp[ecx], 4))));
        this->store(0x167b4du, 0x8cu + gp[esp], 4, as_u32(_mm_cvtss_f32(xmm[1])));
        xmm[1] = _mm_set_ss(as_f32(this->read(0x167b56u, 0xf4u + gp[ecx], 4)));
        xmm[1] = _mm_mul_ss(xmm[1], xmm[0]);
        xmm[1] = _mm_add_ss(xmm[1], _mm_set_ss(as_f32(this->read(0x167b62u, 0x58u + gp[ecx], 4))));
        this->store(0x167b67u, 0x90u + gp[esp], 4, as_u32(_mm_cvtss_f32(xmm[1])));
        xmm[1] = _mm_set_ss(as_f32(this->read(0x167b70u, 0xf8u + gp[ecx], 4)));
        xmm[1] = _mm_mul_ss(xmm[1], xmm[0]);
        xmm[1] = _mm_add_ss(xmm[1], _mm_set_ss(as_f32(this->read(0x167b7cu, 0x5cu + gp[ecx], 4))));

        // Ray 3 (0xfc, 0x100, 0x104) + copy near vertices 2 & 3 (0x3c -> 0x5c, 0x48 -> 0x68)
        xmm[0] = _mm_set_ss(as_f32(this->read(0x167b81u, 0x104u + gp[ecx], 4)));
        xmm[0] = _mm_mul_ss(xmm[0], _mm_set_ss(as_f32(this->read(0x167b89u, 8u + gp[edx], 4))));
        gp[eax] = 0x3cu + gp[ecx];
        gp[esi] = this->read(0x167b91u, gp[eax], 4);
        this->store(0x167b93u, 0x94u + gp[esp], 4, as_u32(_mm_cvtss_f32(xmm[1])));
        xmm[1] = _mm_set_ss(as_f32(this->read(0x167b9cu, 0x100u + gp[ecx], 4)));
        xmm[1] = _mm_mul_ss(xmm[1], _mm_set_ss(as_f32(this->read(0x167ba4u, 4u + gp[edx], 4))));
        xmm[1] = _mm_add_ss(xmm[1], xmm[0]);
        xmm[0] = _mm_set_ss(as_f32(this->read(0x167badu, gp[edx], 4)));
        xmm[0] = _mm_mul_ss(xmm[0], _mm_set_ss(as_f32(this->read(0x167bb1u, 0xfcu + gp[ecx], 4))));
        this->store(0x167bb9u, 0x5cu + gp[esp], 4, gp[esi]);
        gp[esi] = this->read(0x167bbdu, 4u + gp[eax], 4);
        gp[eax] = this->read(0x167bc0u, 8u + gp[eax], 4);
        xmm[1] = _mm_add_ss(xmm[1], xmm[0]);
        flags.scalar_compare(xmm[1], xmm[2], true);
        this->store(0x167bcau, 0x64u + gp[esp], 4, gp[eax]);
        {
            const std::uint32_t ah = (flags.bits() | 2u) & 0xffu;
            gp[eax] = (gp[eax] & 0xffff00ffu) | (ah << 8u);
            flags.logic(ah & 0x44u, 1);
        }
        this->store(0x167bd2u, 0x60u + gp[esp], 4, gp[esi]);
        if (flags.pf) {
            xmm[0] = _mm_set_ss(as_f32(this->read(0x167bd8u, 0x58u + gp[ecx], 4)));
            xmm[0] = _mm_mul_ss(xmm[0], _mm_set_ss(as_f32(this->read(0x167bddu, 4u + gp[edx], 4))));
            xmm[2] = _mm_set_ss(as_f32(this->read(0x167be2u, 0x5cu + gp[ecx], 4)));
            xmm[2] = _mm_mul_ss(xmm[2], _mm_set_ss(as_f32(this->read(0x167be7u, 8u + gp[edx], 4))));
            xmm[0] = _mm_add_ss(xmm[0], xmm[2]);
            xmm[2] = _mm_set_ss(as_f32(this->read(0x167bf0u, gp[edx], 4)));
            xmm[2] = _mm_mul_ss(xmm[2], _mm_set_ss(as_f32(this->read(0x167bf4u, 0x54u + gp[ecx], 4))));
            xmm[0] = _mm_sub_ss(_mm_add_ss(xmm[0], xmm[2]), _mm_set_ss(as_f32(this->read(0x167bfdu, 0xcu + gp[edx], 4))));
            xmm[3] = _mm_div_ss(xmm[3], xmm[1]);
            xmm[0] = _mm_mul_ss(xmm[0], xmm[3]);
        } else {
            xmm[0] = xmm[2];
        }
        xmm[1] = _mm_set_ss(as_f32(this->read(0x167c0fu, 0xfcu + gp[ecx], 4)));
        xmm[1] = _mm_mul_ss(xmm[1], xmm[0]);
        xmm[1] = _mm_add_ss(xmm[1], _mm_set_ss(as_f32(this->read(0x167c1bu, 0x54u + gp[ecx], 4))));
        this->store(0x167c20u, 0x98u + gp[esp], 4, as_u32(_mm_cvtss_f32(xmm[1])));
        xmm[1] = _mm_set_ss(as_f32(this->read(0x167c29u, 0x100u + gp[ecx], 4)));
        gp[edx] = 0x48u + gp[ecx];
        gp[eax] = this->read(0x167c34u, gp[edx], 4);
        xmm[1] = _mm_add_ss(_mm_mul_ss(xmm[1], xmm[0]), _mm_set_ss(as_f32(this->read(0x167c3au, 0x58u + gp[ecx], 4))));
        this->store(0x167c3fu, 0x68u + gp[esp], 4, gp[eax]);
        gp[eax] = this->read(0x167c43u, 4u + gp[edx], 4);
        gp[edx] = this->read(0x167c46u, 8u + gp[edx], 4);
        this->store(0x167c49u, 0x9cu + gp[esp], 4, as_u32(_mm_cvtss_f32(xmm[1])));
        xmm[1] = _mm_set_ss(as_f32(this->read(0x167c52u, 0x104u + gp[ecx], 4)));
        this->store(0x167c5au, 0x6cu + gp[esp], 4, gp[eax]);
        xmm[1] = _mm_add_ss(_mm_mul_ss(xmm[1], xmm[0]), _mm_set_ss(as_f32(this->read(0x167c62u, 0x5cu + gp[ecx], 4))));
        gp[eax] = 0xe4u + gp[esp];
        this->store(0x167c6eu, 0x70u + gp[esp], 4, gp[edx]);
        this->store(0x167c72u, 0xa0u + gp[esp], 4, as_u32(_mm_cvtss_f32(xmm[1])));
        gp[ecx] = 0xcu;
        this->store(0x167c80u, 0x10u + gp[esp], 4, gp[eax]);
    }

    void copy_direct_frustum_vertices() {
        auto &gp = this->gp;
        gp[esi] = 0x24u + gp[ecx];
        gp[ecx] = 0xfu;
        gp[edi] = 0x44u + gp[esp];
        gp[edx] = 0xa4u + gp[esp];
        const std::uint32_t d4 = (this->s.other_flags & 0x400u) ? 0xfffffffcu : 4u;
        while (gp[ecx]) {
            const std::uint32_t x = this->read(0x167c99u, gp[esi], 4);
            this->store(0x167c99u, gp[edi], 4, x);
            gp[esi] += d4;
            gp[edi] += d4;
            --gp[ecx];
        }
        gp[ecx] = 8u;
        this->store(0x167ca0u, 0x10u + gp[esp], 4, gp[edx]);
    }

    void pack_edges_and_clip_volume() {
        auto &gp = this->gp;
        auto &flags = this->flags;
        auto &xmm = this->s.xmm;

        gp[eax] = this->read(0x167ca4u, 0x38cu + gp[esp], 4);
        xmm[0] = _mm_set_ss(as_f32(this->read(0x167cabu, logic::globals::kMinDepthFloat, 4)));
        gp[edi] = flags.logic(0u, 4);
        flags.scalar_compare(xmm[0], _mm_set_ss(as_f32(this->read(0x167cb5u, 0x20u + gp[eax], 4))), false);
        this->store(0x167cb9u, 0x14u + gp[esp], 4, gp[ecx]);
        if (flags.cf || flags.zf) {
            xmm[0] = _mm_set_ss(as_f32(this->read(0x167cbfu, 0x20u + gp[eax], 4)));
        }
        gp[esi] = this->read(0x167cc4u, logic::globals::kDefaultBoundsPtr, 4);
        gp[eax] = gp[esi];
        gp[edx] = this->read(0x167cccu, gp[eax], 4);
        this->store(0x167cceu, 0x2cu + gp[esp], 4, gp[edx]);
        gp[edx] = this->read(0x167cd2u, 4u + gp[eax], 4);
        this->store(0x167cd5u, 0x30u + gp[esp], 4, gp[edx]);
        gp[edx] = this->read(0x167cd9u, 8u + gp[eax], 4);
        this->store(0x167cdcu, 0x34u + gp[esp], 4, gp[edx]);
        gp[edx] = this->read(0x167ce0u, 0xcu + gp[eax], 4);
        this->store(0x167ce3u, 0x38u + gp[esp], 4, gp[edx]);
        gp[edx] = this->read(0x167ce7u, 0x10u + gp[eax], 4);
        gp[eax] = this->read(0x167ceau, 0x14u + gp[eax], 4);
        this->store(0x167cedu, 0x40u + gp[esp], 4, gp[eax]);
        gp[eax] = flags.logic(0u, 4);
        flags.logic(gp[ecx], 4);
        this->store(0x167cf5u, 0x18u + gp[esp], 4, as_u32(_mm_cvtss_f32(xmm[0])));
        this->store(0x167cfbu, 0x3cu + gp[esp], 4, gp[edx]);
        if (!flags.zf && (flags.sf == flags.of)) {
            gp[ecx] = 0x144u + gp[esp];
            do {
                gp[edx] = this->read(0x167d10u, 0x10u + gp[esp], 4);
                gp[edx] = this->read(0x167d14u, gp[edx] + gp[eax] * 8u, 4);
                gp[edx] = gp[edx] + gp[edx] * 2u;
                gp[edx] = 0x44u + gp[esp] + gp[edx] * 4u;
                gp[ebp] = this->read(0x167d1eu, gp[edx], 4);
                gp[ebx] = gp[ecx];
                this->store(0x167d22u, gp[ebx], 4, gp[ebp]);
                gp[ebp] = this->read(0x167d24u, 4u + gp[edx], 4);
                gp[edx] = this->read(0x167d27u, 8u + gp[edx], 4);
                this->store(0x167d2au, 4u + gp[ebx], 4, gp[ebp]);
                this->store(0x167d2du, 8u + gp[ebx], 4, gp[edx]);

                gp[edx] = this->read(0x167d30u, 0x10u + gp[esp], 4);
                gp[edx] = this->read(0x167d34u, 4u + gp[edx] + gp[eax] * 8u, 4);
                gp[edx] = gp[edx] + gp[edx] * 2u;
                gp[ecx] = flags.plus(gp[ecx], 0xcu, 4);
                gp[edx] = 0x44u + gp[esp] + gp[edx] * 4u;
                gp[ebp] = this->read(0x167d42u, gp[edx], 4);
                gp[ebx] = gp[ecx];
                this->store(0x167d46u, gp[ebx], 4, gp[ebp]);
                gp[ebp] = this->read(0x167d48u, 4u + gp[edx], 4);
                gp[edx] = this->read(0x167d4bu, 8u + gp[edx], 4);
                gp[edi] = flags.increment(gp[edi], 4, false);
                this->store(0x167d4fu, 4u + gp[ebx], 4, gp[ebp]);
                gp[edi] = flags.increment(gp[edi], 4, false);
                gp[ecx] = flags.plus(gp[ecx], 0xcu, 4);
                this->store(0x167d56u, 8u + gp[ebx], 4, gp[edx]);

                gp[edx] = this->read(0x167d59u, 0x14u + gp[esp], 4);
                gp[eax] = flags.increment(gp[eax], 4, false);
                flags.minus(gp[eax], gp[edx], 4);
            } while (flags.sf != flags.of);
            gp[ebp] = 4u;
        }

        this->push(0x167d67u, 1u);
        this->push(0x167d69u, 1u);
        gp[eax] = 0x34u + gp[esp];
        this->push(0x167d6fu, gp[eax]);
        gp[ecx] = 0x1cu + gp[esp];
        this->push(0x167d74u, gp[ecx]);
        gp[ecx] = this->read(0x167d75u, 0x28u + gp[esp], 4);
        gp[edx] = 0x274u + gp[esp];
        this->push(0x167d80u, gp[edx]);
        gp[edx] = this->read(0x167d81u, 0x39cu + gp[esp], 4);
        this->push(0x167d88u, gp[edi]);
        gp[eax] = 0x15cu + gp[esp];
        this->push(0x167d90u, gp[eax]);
        this->push(0x167d91u, gp[ecx]);
        this->push(0x167d92u, gp[edx]);
        this->call_routed(route, 0x167d93u, 0x167d98u, logic::globals::kClipFrustumVolumeTarget);
    }

    // Returns 0 = rejected, 1 = hit without hull, 2 = hit with hull
    int finalize_bounds_and_optional_hull() {
        auto &gp = this->gp;
        auto &flags = this->flags;
        auto &xmm = this->s.xmm;

        gp[ebx] = this->read(0x167d98u, 0x390u + gp[esp], 4);
        gp[eax] = gp[esi];
        gp[edx] = this->read(0x167da1u, gp[eax], 4);
        gp[ecx] = gp[ebx];
        this->store(0x167da5u, gp[ecx], 4, gp[edx]);
        gp[edx] = this->read(0x167da7u, 4u + gp[eax], 4);
        this->store(0x167daau, 4u + gp[ecx], 4, gp[edx]);
        gp[edx] = this->read(0x167dadu, 8u + gp[eax], 4);
        this->store(0x167db0u, 8u + gp[ecx], 4, gp[edx]);
        gp[edx] = this->read(0x167db3u, 0xcu + gp[eax], 4);
        this->store(0x167db6u, 0xcu + gp[ecx], 4, gp[edx]);
        gp[edx] = this->read(0x167db9u, 0x10u + gp[eax], 4);
        this->store(0x167dbcu, 0x10u + gp[ecx], 4, gp[edx]);
        gp[eax] = this->read(0x167dbfu, 0x14u + gp[eax], 4);
        this->store(0x167dc2u, 0x14u + gp[ecx], 4, gp[eax]);

        gp[edx] = this->read(0x167dc5u, gp[esi], 4);
        gp[ecx] = 0x18u + gp[ebx];
        this->store(0x167dcau, gp[ecx], 4, gp[edx]);
        gp[eax] = this->read(0x167dccu, 4u + gp[esi], 4);
        this->store(0x167dcfu, 4u + gp[ecx], 4, gp[eax]);
        gp[edx] = this->read(0x167dd2u, 8u + gp[esi], 4);
        this->store(0x167dd5u, 8u + gp[ecx], 4, gp[edx]);
        gp[eax] = this->read(0x167dd8u, 0xcu + gp[esi], 4);
        this->store(0x167ddbu, 0xcu + gp[ecx], 4, gp[eax]);
        gp[edx] = this->read(0x167ddeu, 0x10u + gp[esi], 4);
        this->store(0x167de1u, 0x10u + gp[ecx], 4, gp[edx]);
        gp[eax] = this->read(0x167de4u, 0x14u + gp[esi], 4);
        this->store(0x167de7u, 0x14u + gp[ecx], 4, gp[eax]);

        set_low_word(gp[ecx], this->read(0x167deau, 0x10u + gp[esp], 2));
        flags.minus(gp[ecx] & 0xffffu, gp[ebp] & 0xffffu, 2);
        this->store(0x167df2u, 0x90u + gp[ebx], 2, 0u);
        if (flags.sf != flags.of) {
            epilogue_reject();
            return 0;
        }

        xmm[0] = _mm_set_ss(as_f32(this->read(0x167e01u, 0x2cu + gp[esp], 4)));
        gp[eax] = this->read(0x167e07u, 0x38cu + gp[esp], 4);
        flags.scalar_compare(xmm[0], _mm_set_ss(as_f32(this->read(0x167e0eu, 0x10u + gp[eax], 4))), false);
        xmm[3] = xmm[0];
        if (flags.cf || flags.zf) {
            xmm[3] = _mm_set_ss(as_f32(this->read(0x167e17u, 0x10u + gp[eax], 4)));
        }
        xmm[0] = _mm_set_ss(as_f32(this->read(0x167e1cu, 0x30u + gp[esp], 4)));
        flags.scalar_compare(xmm[0], _mm_set_ss(as_f32(this->read(0x167e22u, 0x14u + gp[eax], 4))), false);
        this->store(0x167e26u, 0x1cu + gp[esp], 4, as_u32(_mm_cvtss_f32(xmm[3])));
        if (!flags.cf && !flags.zf) {
            xmm[2] = _mm_set_ss(as_f32(this->read(0x167e2eu, 0x14u + gp[eax], 4)));
        } else {
            xmm[2] = xmm[0];
        }
        xmm[0] = _mm_set_ss(as_f32(this->read(0x167e38u, 0x34u + gp[esp], 4)));
        flags.scalar_compare(xmm[0], _mm_set_ss(as_f32(this->read(0x167e3eu, 0x18u + gp[eax], 4))), false);
        this->store(0x167e42u, 0x20u + gp[esp], 4, as_u32(_mm_cvtss_f32(xmm[2])));
        xmm[1] = xmm[0];
        if (flags.cf || flags.zf) {
            xmm[1] = _mm_set_ss(as_f32(this->read(0x167e4du, 0x18u + gp[eax], 4)));
        }
        xmm[0] = _mm_set_ss(as_f32(this->read(0x167e52u, 0x38u + gp[esp], 4)));
        flags.scalar_compare(xmm[0], _mm_set_ss(as_f32(this->read(0x167e58u, 0x1cu + gp[eax], 4))), false);
        this->store(0x167e5cu, 0x24u + gp[esp], 4, as_u32(_mm_cvtss_f32(xmm[1])));
        if (!flags.cf && !flags.zf) {
            xmm[0] = _mm_set_ss(as_f32(this->read(0x167e64u, 0x1cu + gp[eax], 4)));
        }
        flags.scalar_compare(xmm[3], xmm[2], false);
        this->store(0x167e6cu, 0x28u + gp[esp], 4, as_u32(_mm_cvtss_f32(xmm[0])));
        if (!flags.cf && !flags.zf) {
            epilogue_reject();
            return 0;
        }
        flags.scalar_compare(xmm[1], xmm[0], false);
        if (!flags.cf && !flags.zf) {
            epilogue_reject();
            return 0;
        }

        gp[eax] = this->read(0x167e79u, 0x1cu + gp[esp], 4);
        gp[edx] = gp[ebx];
        this->store(0x167e7fu, gp[edx], 4, gp[eax]);
        gp[eax] = this->read(0x167e81u, 0x20u + gp[esp], 4);
        this->store(0x167e85u, 4u + gp[edx], 4, gp[eax]);
        gp[eax] = this->read(0x167e88u, 0x24u + gp[esp], 4);
        this->store(0x167e8cu, 8u + gp[edx], 4, gp[eax]);
        gp[eax] = this->read(0x167e8fu, 0x28u + gp[esp], 4);
        this->store(0x167e93u, 0xcu + gp[edx], 4, gp[eax]);

        int result = 1;
        set_low_byte(gp[eax], this->read(0x167e96u, 0x394u + gp[esp], 1));
        flags.logic(gp[eax] & 0xffu, 1);
        if (!flags.zf) {
            gp[edx] = 0x30u + gp[ebx];
            gp[eax] = sign_extend16(gp[ecx]);
            this->push(0x167ea7u, gp[edx]);
            gp[edi] = 0x268u + gp[esp];
            this->call_routed(route, 0x167eafu, 0x167eb4u, logic::kProjectPoly2dTarget);
            this->store(0x167eb4u, 0x90u + gp[ebx], 2, gp[eax] & 0xffffu);
            result = 2;
        }
        xmm[0] = _mm_set_ss(as_f32(this->read(0x167ebbu, 0x3cu + gp[esp], 4)));
        gp[edi] = this->pop(0x167ec1u);
        gp[esi] = this->pop(0x167ec2u);
        this->store(0x167ec3u, 0x10u + gp[ebx], 4, as_u32(_mm_cvtss_f32(xmm[0])));
        xmm[0] = _mm_set_ss(as_f32(this->read(0x167ec8u, 0x38u + gp[esp], 4)));
        gp[ebp] = this->pop(0x167eceu);
        this->store(0x167ecfu, 0x14u + gp[ebx], 4, as_u32(_mm_cvtss_f32(xmm[0])));
        set_low_byte(gp[eax], 1u);
        gp[ebx] = this->pop(0x167ed6u);
        gp[esp] = flags.plus(gp[esp], logic::kFrameBytes, 4);
        ret_pc = 0x167eddu;
        return result;
    }

    void epilogue_reject() {
        auto &gp = this->gp;
        gp[edi] = this->pop(0x167ee0u);
        gp[esi] = this->pop(0x167ee1u);
        gp[ebp] = this->pop(0x167ee2u);
        set_low_byte(gp[eax], this->flags.logic(0u, 1));
        gp[ebx] = this->pop(0x167ee5u);
        gp[esp] = this->flags.plus(gp[esp], logic::kFrameBytes, 4);
        ret_pc = 0x167eecu;
    }

    void run() {
        const auto outcome = logic::light_portal_intersect_volumes::intersect(*this);
        this->reached(unsigned(outcome));
        this->ret(ret_pc, 16u);
        this->publish(ret_pc);
    }
};

template<class State, class Reference, class Route>
inline bool bridge(State &s, Reference &&reference, Route &&route) {
    return run_owner(
        s, 0x1677b0u, 0x167eecu, reference_mode(), verify_mode(), coverage(), summary(),
        std::forward<Reference>(reference),
        [&](State &v, std::uint32_t *c, Trace<State> *t) {
            return Adapter<State, std::decay_t<Route>>{v, c, t, route};
        });
}
} // namespace halo2::native_light_portal_intersect_volumes_detail
