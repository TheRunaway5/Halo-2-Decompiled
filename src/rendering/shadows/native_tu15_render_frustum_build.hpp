#pragma once
// Boundary adapter for render frustum builder, 166C90
// (native_tu15_render_frustum_build_systems.hpp).
// ABI: ECX = bounds rect, EDI = out frustum, [ESP+4] = camera, [ESP+8] = tag;
// returns bool in AL, RET 8. Direct callees: 1454D0, 122130, 30BD0.
// HALO2_REFERENCE_RENDER_FRUSTUM_BUILD=1 restores the translated body.
// HALO2_VERIFY_RENDER_FRUSTUM_BUILD=1 records the native run and replays the
// unmodified translated body against it.
#include "gameplay/native_tu15_small_queries_common.hpp"
#include "physics/runtime/native_tu15_matrix_leaves.hpp"
#include "physics/runtime/native_tu15_world_leaves.hpp"
#include "rendering/shadows/native_tu15_render_frustum_build_systems.hpp"
#include <cmath>
#include <cstring>

namespace halo2::native_render_frustum_build_detail {
using native_object_tick_detail::Trace;
using namespace native_object_tick_detail::boundary;
using native_small_queries_detail::flag;
using native_small_queries_detail::VerifySummary;
using native_small_queries_detail::run_owner;
using native_world_leaves_detail::ordered_add_ss;
using native_tu15_leaves::ordered_mul_ss;
namespace logic = halo2::native_render_frustum_build;
using LogicBranch = logic::render_frustum_build::Branch;
using PlaneSchedule = logic::render_frustum_build::PlaneSchedule;

inline bool reference_mode() { static const bool v = flag("HALO2_REFERENCE_RENDER_FRUSTUM_BUILD"); return v; }
inline bool verify_mode() { static const bool v = flag("HALO2_VERIFY_RENDER_FRUSTUM_BUILD"); return v; }
enum Branch : unsigned {
    invalid_x_bounds,
    invalid_y_bounds,
    near_custom_clip,
    near_default_plane,
    g1_fail_plane0,
    g1_fail_plane2,
    g1_fail_plane5,
    g1_pass,
    g2_fail_plane1,
    g2_fail_plane2,
    g2_fail_plane5,
    g2_pass,
    g3_fail_plane0,
    g3_fail_plane3,
    g3_fail_plane5,
    g3_pass,
    g4_fail_plane1,
    g4_fail_plane3,
    g4_fail_plane5,
    g4_pass,
    g5_fail_plane0,
    g5_fail_plane1,
    g5_fail_plane2,
    g5_fail_plane3,
    g5_pass,
    debug_flag_off,
    debug_flag_no_error,
    debug_flag_cleared,
    branch_count
};
static_assert(unsigned(LogicBranch::branch_count) == Branch::branch_count);
inline std::atomic<std::uint64_t> &coverage() { static std::atomic<std::uint64_t> v{0}; return v; }
inline VerifySummary &summary() { static VerifySummary v{"Render frustum build"}; return v; }

inline __m128 lane0(std::uint32_t bits) {
    float value{};
    std::memcpy(&value, &bits, sizeof(value));
    return _mm_set_ss(value);
}
inline std::uint32_t low_bits(__m128 reg) {
    const float value = _mm_cvtss_f32(reg);
    std::uint32_t bits{};
    std::memcpy(&bits, &value, sizeof(bits));
    return bits;
}
inline long double ext_f32(std::uint32_t bits) {
    float value{};
    std::memcpy(&value, &bits, sizeof(value));
    return static_cast<long double>(value);
}
inline long double x87_mul(long double a, long double b) { volatile long double r = a * b; return r; }
inline long double x87_add(long double a, long double b) { volatile long double r = a + b; return r; }
inline long double x87_sub(long double a, long double b) { volatile long double r = a - b; return r; }

struct PlaneTransformPcs {
    PlaneSchedule sched;
    std::uint32_t pc[23];
};

inline constexpr PlaneTransformPcs kPlaneTransformTable[6]{
    {PlaneSchedule::p04, {
        0x166dfdu, 0x166e02u, 0x166e07u, 0x166e0bu, 0x166e10u, 0x166e21u, 0x166e2eu,
        0x166e32u, 0x166e37u, 0x166e48u, 0x166e55u, 0x166e5au, 0x166e63u, 0x166e6cu,
        0x166e7du, 0x166e82u, 0x166e87u, 0x166e8cu, 0x166e91u, 0x166e99u, 0x166ea2u,
        0x166ea7u, 0x166eb3u}},
    {PlaneSchedule::p1, {
        0x166eecu, 0x166ef1u, 0x166ef6u, 0x166efbu, 0x166f00u, 0x166f11u, 0x166f1eu,
        0x166f23u, 0x166f28u, 0x166f39u, 0x166f46u, 0x166f4bu, 0x166f54u, 0x166f5du,
        0x166f6eu, 0x166f73u, 0x166f78u, 0x166f7du, 0x166f82u, 0x166f8au, 0x166f93u,
        0x166f98u, 0x166fa5u}},
    {PlaneSchedule::p23, {
        0x166fe6u, 0x166febu, 0x166ff0u, 0x166ff4u, 0x166ff9u, 0x16700au, 0x167017u,
        0x16701bu, 0x167020u, 0x167031u, 0x16703eu, 0x167043u, 0x16704cu, 0x167055u,
        0x167066u, 0x16706bu, 0x167074u, 0x167079u, 0x167082u, 0x167087u, 0x16708fu,
        0x167093u, 0x16709cu}},
    {PlaneSchedule::p23, {
        0x1670d2u, 0x1670dau, 0x1670e2u, 0x1670eau, 0x1670efu, 0x167106u, 0x167113u,
        0x167117u, 0x16711cu, 0x167131u, 0x16713eu, 0x167143u, 0x16714cu, 0x167155u,
        0x167166u, 0x16716bu, 0x167174u, 0x167179u, 0x167182u, 0x167187u, 0x16718fu,
        0x167193u, 0x16719cu}},
    {PlaneSchedule::p04, {
        0x167218u, 0x167220u, 0x167228u, 0x167230u, 0x167235u, 0x167246u, 0x167253u,
        0x16725bu, 0x167260u, 0x167271u, 0x16727eu, 0x167286u, 0x16728fu, 0x167298u,
        0x1672a9u, 0x1672b1u, 0x1672b6u, 0x1672beu, 0x1672c6u, 0x1672ceu, 0x1672d7u,
        0x1672dcu, 0x1672ecu}},
    {PlaneSchedule::p5, {
        0x167320u, 0x167328u, 0x167330u, 0x167338u, 0x16733du, 0x16734eu, 0x16735bu,
        0x167363u, 0x167368u, 0x167379u, 0x167386u, 0x16738eu, 0x167397u, 0x1673a0u,
        0x1673b1u, 0x1673b9u, 0x1673beu, 0x1673c6u, 0x1673ceu, 0x1673d9u, 0x1673e2u,
        0x1673e7u, 0x1673f7u}},
};

inline constexpr std::uint32_t kRayPcs[12][3]{
    {0x1673ffu, 0x167404u, 0x167408u}, {0x167410u, 0x167415u, 0x16741au}, {0x167422u, 0x167427u, 0x16742cu},
    {0x167434u, 0x167439u, 0x16743du}, {0x167445u, 0x16744au, 0x16744fu}, {0x167457u, 0x16745cu, 0x167461u},
    {0x167469u, 0x16746eu, 0x167472u}, {0x16747au, 0x16747fu, 0x167484u}, {0x16748cu, 0x167491u, 0x167496u},
    {0x16749eu, 0x1674a3u, 0x1674a7u}, {0x1674afu, 0x1674b4u, 0x1674b9u}, {0x1674c1u, 0x1674c6u, 0x1674cbu},
};

struct IncidenceCheckPcs {
    bool swap_x_reads;
    std::uint32_t pc[8];
};

inline constexpr IncidenceCheckPcs kCheckTable[16]{
    {false, {0x1674d3u, 0x1674d6u, 0x1674ddu, 0x1674e2u, 0x1674e7u, 0x1674e9u, 0x1674eeu, 0x1674f3u}},
    {false, {0x1674ffu, 0x167502u, 0x167505u, 0x167508u, 0x16750du, 0x16750fu, 0x167514u, 0x167519u}},
    {false, {0x167525u, 0x16752bu, 0x16752eu, 0x167534u, 0x167539u, 0x16753fu, 0x167544u, 0x16754cu}},
    {false, {0x16755du, 0x167560u, 0x167563u, 0x167566u, 0x16756bu, 0x16756eu, 0x167573u, 0x167578u}},
    {true,  {0x167584u, 0x167587u, 0x16758au, 0x16758du, 0x167592u, 0x167595u, 0x167599u, 0x16759eu}},
    {false, {0x1675aau, 0x1675b0u, 0x1675b3u, 0x1675b9u, 0x1675beu, 0x1675c4u, 0x1675c9u, 0x1675d1u}},
    {false, {0x1675e2u, 0x1675e5u, 0x1675e8u, 0x1675ebu, 0x1675f0u, 0x1675f2u, 0x1675f7u, 0x1675fcu}},
    {false, {0x167608u, 0x16760bu, 0x16760eu, 0x167611u, 0x167616u, 0x167618u, 0x16761du, 0x167622u}},
    {false, {0x16762eu, 0x167634u, 0x167637u, 0x16763du, 0x167642u, 0x167648u, 0x16764du, 0x167655u}},
    {false, {0x167666u, 0x167669u, 0x16766cu, 0x16766fu, 0x167674u, 0x167677u, 0x16767cu, 0x167681u}},
    {false, {0x16768du, 0x167690u, 0x167693u, 0x167696u, 0x16769bu, 0x16769du, 0x1676a2u, 0x1676a7u}},
    {false, {0x1676b3u, 0x1676b9u, 0x1676bcu, 0x1676c2u, 0x1676c7u, 0x1676cdu, 0x1676d2u, 0x1676dau}},
    {true,  {0x1676ebu, 0x1676eeu, 0x1676f1u, 0x1676f4u, 0x1676f9u, 0x1676fbu, 0x1676ffu, 0x167704u}},
    {false, {0x167710u, 0x167713u, 0x167716u, 0x167719u, 0x16771eu, 0x167721u, 0x167725u, 0x16772au}},
    {false, {0x167736u, 0x167739u, 0x16773cu, 0x16773fu, 0x167744u, 0x167746u, 0x16774au, 0x16774fu}},
    {false, {0x16775bu, 0x16775eu, 0x167761u, 0x167764u, 0x167769u, 0x16776bu, 0x16776fu, 0x167774u}},
};

template<class State, class Direct> struct Adapter : Port<State> {
    Direct &direct;
    Adapter(State &s, std::uint32_t *c, Trace<State> *t, Direct &d)
        : Port<State>(s, c, t, {}), direct(d) {}

    void mark(LogicBranch b) { this->reached(unsigned(b)); }

    std::uint32_t r32(std::uint32_t pc, std::uint32_t addr) { return this->read(pc, addr, 4); }
    std::uint32_t r8(std::uint32_t pc, std::uint32_t addr) { return this->read(pc, addr, 1); }
    void w32(std::uint32_t pc, std::uint32_t addr, std::uint32_t val) { this->store(pc, addr, 4, val); }
    void w8(std::uint32_t pc, std::uint32_t addr, std::uint32_t val) { this->store(pc, addr, 1, val & 0xffu); }

    void call_direct(std::uint32_t pc, std::uint32_t target) {
        auto child = [&](State &v) { direct(v, target); };
        this->call(pc, pc + 5u, target, child);
    }

    bool validate_x_bounds(std::uint32_t bounds_ptr) {
        auto &x = this->s.xmm;
        x[0] = lane0(r32(0x166c90u, bounds_ptr + 0x4u));
        set_low_byte(this->gp[eax], this->flags.logic(0u, 1));
        this->flags.scalar_compare(x[0], lane0(r32(0x166c97u, bounds_ptr + 0x0u)), false);
        return !this->flags.cf && !this->flags.zf;
    }

    bool validate_y_bounds(std::uint32_t bounds_ptr) {
        auto &x = this->s.xmm;
        x[0] = lane0(r32(0x166ca0u, bounds_ptr + 0xcu));
        this->flags.scalar_compare(x[0], lane0(r32(0x166ca5u, bounds_ptr + 0x8u)), false);
        return !this->flags.cf && !this->flags.zf;
    }

    void return_invalid() {
        this->ret(0x16779eu, 8u);
        this->publish(0x16779eu);
    }

    std::uint32_t enter_and_copy_bounds(std::uint32_t bounds_ptr, std::uint32_t frustum_ptr) {
        auto &gp = this->gp;
        auto &x = this->s.xmm;
        x[7] = _mm_xor_ps(x[7], x[7]);
        this->push(0x166cb2u, gp[ebx]);
        this->push(0x166cb3u, gp[ebp]);
        gp[ebp] = r32(0x166cb4u, gp[esp] + 0xcu);
        this->push(0x166cb8u, gp[esi]);

        gp[esi] = r32(0x166cb9u, bounds_ptr + 0x0u);
        gp[eax] = frustum_ptr + 0x10u;
        gp[edx] = gp[eax];
        w32(0x166cc0u, gp[edx] + 0x0u, gp[esi]);
        gp[esi] = r32(0x166cc2u, bounds_ptr + 0x4u);
        w32(0x166cc5u, gp[edx] + 0x4u, gp[esi]);
        gp[esi] = r32(0x166cc8u, bounds_ptr + 0x8u);
        w32(0x166ccbu, gp[edx] + 0x8u, gp[esi]);
        gp[ecx] = r32(0x166cceu, bounds_ptr + 0xcu);
        w32(0x166cd1u, gp[edx] + 0xcu, gp[ecx]);

        gp[edx] = r32(0x166cd4u, gp[esp] + 0x14u);
        w32(0x166cd8u, frustum_ptr + 0x0u, gp[edx]);
        return gp[ebp];
    }

    void build_and_transform_near_corners(std::uint32_t camera_ptr, std::uint32_t frustum_ptr) {
        auto &gp = this->gp;
        auto &x = this->s.xmm;
        const std::uint32_t bounds_dst = gp[eax];
        x[0] = lane0(r32(0x166cdau, camera_ptr + 0x88u));
        x[1] = lane0(r32(0x166ce2u, bounds_dst + 0x0u));
        x[2] = lane0(r32(0x166ce6u, bounds_dst + 0x4u));
        x[3] = lane0(r32(0x166cebu, bounds_dst + 0x8u));
        x[4] = lane0(r32(0x166cf0u, bounds_dst + 0xcu));
        x[1] = ordered_mul_ss(x[1], x[0]);
        x[2] = ordered_mul_ss(x[2], x[0]);
        x[3] = ordered_mul_ss(x[3], x[0]);
        x[4] = ordered_mul_ss(x[4], x[0]);

        gp[ebx] = frustum_ptr + 0x24u;
        x[0] = _mm_sub_ss(x[7], lane0(r32(0x166d0bu, camera_ptr + 0x88u)));
        w32(0x166d13u, frustum_ptr + 0x38u, low_bits(x[0]));
        w32(0x166d18u, frustum_ptr + 0x30u, low_bits(x[1]));
        w32(0x166d1du, frustum_ptr + 0x34u, low_bits(x[3]));
        this->push(0x166d22u, gp[ebx]);

        x[0] = _mm_sub_ss(x[7], lane0(r32(0x166d26u, camera_ptr + 0x88u)));
        w32(0x166d2eu, frustum_ptr + 0x50u, low_bits(x[0]));
        w32(0x166d33u, frustum_ptr + 0x48u, low_bits(x[2]));
        w32(0x166d38u, frustum_ptr + 0x4cu, low_bits(x[3]));
        this->push(0x166d3du, gp[ebx]);

        x[0] = _mm_sub_ss(x[7], lane0(r32(0x166d41u, camera_ptr + 0x88u)));
        w32(0x166d49u, gp[ebx] + 0x8u, low_bits(x[0]));
        w32(0x166d4eu, gp[ebx] + 0x0u, low_bits(x[1]));
        w32(0x166d52u, gp[ebx] + 0x4u, low_bits(x[4]));
        this->push(0x166d57u, 4u);

        x[0] = _mm_sub_ss(x[7], lane0(r32(0x166d5cu, camera_ptr + 0x88u)));
        gp[esi] = camera_ptr + 0x38u;
        this->push(0x166d67u, gp[esi]);
        w32(0x166d68u, frustum_ptr + 0x3cu, low_bits(x[2]));
        w32(0x166d6du, frustum_ptr + 0x40u, low_bits(x[4]));
        w32(0x166d72u, frustum_ptr + 0x44u, low_bits(x[0]));

        call_direct(0x166d77u, logic::transform_points_target);
    }

    void copy_origin_and_expand_bounds(std::uint32_t frustum_ptr) {
        auto &gp = this->gp;
        gp[ebp] = this->flags.plus(gp[ebp], 0x60u, 4);
        gp[ecx] = r32(0x166d7fu, gp[ebp] + 0x0u);
        gp[eax] = frustum_ptr + 0x54u;
        w32(0x166d85u, gp[eax] + 0x0u, gp[ecx]);
        gp[edx] = r32(0x166d87u, gp[ebp] + 0x4u);
        w32(0x166d8au, gp[eax] + 0x4u, gp[edx]);
        gp[ecx] = r32(0x166d8du, gp[ebp] + 0x8u);
        gp[edx] = r32(0x166d90u, logic::init_bounds_ptr_global);
        w32(0x166d96u, gp[eax] + 0x8u, gp[ecx]);

        gp[ebp] = r32(0x166d99u, gp[edx] + 0x0u);
        gp[eax] = frustum_ptr + 0x60u;
        gp[ecx] = gp[eax];
        w32(0x166da0u, gp[ecx] + 0x0u, gp[ebp]);
        gp[ebp] = r32(0x166da2u, gp[edx] + 0x4u);
        w32(0x166da5u, gp[ecx] + 0x4u, gp[ebp]);
        gp[ebp] = r32(0x166da8u, gp[edx] + 0x8u);
        w32(0x166dabu, gp[ecx] + 0x8u, gp[ebp]);
        gp[ebp] = r32(0x166daeu, gp[edx] + 0xcu);
        w32(0x166db1u, gp[ecx] + 0xcu, gp[ebp]);
        gp[ebp] = r32(0x166db4u, gp[edx] + 0x10u);
        w32(0x166db7u, gp[ecx] + 0x10u, gp[ebp]);
        gp[edx] = r32(0x166dbau, gp[edx] + 0x14u);
        w32(0x166dbdu, gp[ecx] + 0x14u, gp[edx]);
        gp[edx] = 5u;

        call_direct(0x166dc5u, logic::expand_bounds_target);
    }

    void transform_plane(unsigned idx, std::uint32_t plane_addr, std::uint32_t matrix_addr) {
        auto &gp = this->gp;
        auto &x = this->s.xmm;
        const auto &tbl = kPlaneTransformTable[idx];
        const auto *pc = tbl.pc;
        const unsigned scratch_reg = (tbl.sched == PlaneSchedule::p5) ? 4u : 5u;

        // Read plane (y, z, x) and first row of rotation (m1c, m10)
        x[2] = lane0(r32(pc[0], plane_addr + 0x4u));
        x[3] = lane0(r32(pc[1], plane_addr + 0x8u));
        if (tbl.sched == PlaneSchedule::p1) {
            x[0] = lane0(r32(pc[2], matrix_addr + 0x1cu));
            x[scratch_reg] = lane0(r32(pc[3], matrix_addr + 0x10u));
            x[1] = lane0(r32(pc[4], plane_addr + 0x0u));
            x[scratch_reg] = ordered_mul_ss(x[scratch_reg], x[2]);
            x[0] = ordered_mul_ss(x[0], x[3]);
        } else {
            x[1] = lane0(r32(pc[2], plane_addr + 0x0u));
            x[0] = lane0(r32(pc[3], matrix_addr + 0x1cu));
            x[scratch_reg] = lane0(r32(pc[4], matrix_addr + 0x10u));
            x[0] = ordered_mul_ss(x[0], x[3]);
            if (idx == 3u) gp[eax] = gp[edi] + 0xa8u;
            x[scratch_reg] = ordered_mul_ss(x[scratch_reg], x[2]);
        }
        x[0] = ordered_add_ss(x[0], x[scratch_reg]);
        x[scratch_reg] = lane0(r32(pc[5], matrix_addr + 0x4u));
        x[scratch_reg] = ordered_mul_ss(x[scratch_reg], x[1]);
        x[0] = ordered_add_ss(x[0], x[scratch_reg]);
        w32(pc[6], plane_addr + 0x0u, low_bits(x[0]));

        // Row 1 -> ny
        x[0] = lane0(r32(pc[7], matrix_addr + 0x20u));
        x[scratch_reg] = lane0(r32(pc[8], matrix_addr + 0x14u));
        if (tbl.sched == PlaneSchedule::p1) {
            x[scratch_reg] = ordered_mul_ss(x[scratch_reg], x[2]);
            x[0] = ordered_mul_ss(x[0], x[3]);
        } else {
            x[0] = ordered_mul_ss(x[0], x[3]);
            if (idx == 3u) gp[ecx] = r32(0x167125u, gp[esp] + 0x10u);
            x[scratch_reg] = ordered_mul_ss(x[scratch_reg], x[2]);
        }
        x[0] = ordered_add_ss(x[0], x[scratch_reg]);
        x[scratch_reg] = lane0(r32(pc[9], matrix_addr + 0x8u));
        x[scratch_reg] = ordered_mul_ss(x[scratch_reg], x[1]);
        x[0] = ordered_add_ss(x[0], x[scratch_reg]);
        w32(pc[10], plane_addr + 0x4u, low_bits(x[0]));

        // Row 2 -> nz
        x[0] = lane0(r32(pc[11], matrix_addr + 0x24u));
        x[0] = ordered_mul_ss(x[0], x[3]);
        x[3] = lane0(r32(pc[12], matrix_addr + 0x18u));
        x[3] = ordered_mul_ss(x[3], x[2]);
        x[2] = lane0(r32(pc[13], matrix_addr + 0xcu));
        if (idx == 2u || idx == 3u || idx == 5u) {
            x[0] = ordered_add_ss(x[0], x[3]);
            x[2] = ordered_mul_ss(x[2], x[1]);
        } else {
            x[2] = ordered_mul_ss(x[2], x[1]);
            x[0] = ordered_add_ss(x[0], x[3]);
        }
        x[0] = ordered_add_ss(x[0], x[2]);
        w32(pc[14], plane_addr + 0x8u, low_bits(x[0]));

        // Plane distance d
        if (tbl.sched == PlaneSchedule::p23) {
            x[1] = lane0(r32(pc[15], matrix_addr + 0x30u));
            x[1] = ordered_mul_ss(x[1], x[0]);
            x[0] = lane0(r32(pc[16], matrix_addr + 0x2cu));
            x[0] = ordered_mul_ss(x[0], lane0(r32(pc[17], plane_addr + 0x4u)));
            x[1] = ordered_add_ss(x[1], x[0]);
            x[0] = lane0(r32(pc[18], plane_addr + 0xcu));
            x[0] = ordered_mul_ss(x[0], lane0(r32(pc[19], matrix_addr + 0x0u)));
            x[1] = ordered_add_ss(x[1], x[0]);
            x[0] = lane0(r32(pc[20], plane_addr + 0x0u));
            x[0] = ordered_mul_ss(x[0], lane0(r32(pc[21], matrix_addr + 0x28u)));
            x[1] = ordered_add_ss(x[1], x[0]);
            w32(pc[22], plane_addr + 0xcu, low_bits(x[1]));
        } else {
            x[1] = lane0(r32(pc[15], matrix_addr + 0x2cu));
            x[1] = ordered_mul_ss(x[1], lane0(r32(pc[16], plane_addr + 0x4u)));
            x[2] = lane0(r32(pc[17], plane_addr + 0xcu));
            x[2] = ordered_mul_ss(x[2], lane0(r32(pc[18], matrix_addr + 0x0u)));
            if (tbl.sched == PlaneSchedule::p5) gp[ecx] = gp[edi] + 0x54u;
            x[1] = ordered_add_ss(x[1], x[2]);
            x[2] = lane0(r32(pc[19], matrix_addr + 0x30u));
            x[2] = ordered_mul_ss(x[2], x[0]);
            if (tbl.sched == PlaneSchedule::p1) {
                x[0] = lane0(r32(pc[20], plane_addr + 0x0u));
                x[0] = ordered_mul_ss(x[0], lane0(r32(pc[21], matrix_addr + 0x28u)));
            } else {
                x[0] = lane0(r32(pc[20], matrix_addr + 0x28u));
                x[0] = ordered_mul_ss(x[0], lane0(r32(pc[21], plane_addr + 0x0u)));
            }
            x[1] = ordered_add_ss(x[1], x[2]);
            x[1] = ordered_add_ss(x[1], x[0]);
            w32(pc[22], plane_addr + 0xcu, low_bits(x[1]));
        }
    }

    void build_plane0(std::uint32_t frustum_ptr) {
        auto &gp = this->gp;
        auto &x = this->s.xmm;
        x[0] = _mm_sub_ss(x[7], lane0(r32(0x166dcdu, frustum_ptr + 0x10u)));
        gp[ebx] = frustum_ptr + 0x78u;
        x[1] = lane0(r32(0x166dd5u, logic::neg_one_global));
        gp[eax] = gp[ebx];
        w32(0x166ddfu, gp[ebx] + 0x0u, low_bits(x[1]));
        w32(0x166de3u, gp[ebx] + 0x4u, low_bits(x[7]));
        w32(0x166de8u, gp[ebx] + 0x8u, low_bits(x[0]));
        call_direct(0x166dedu, logic::normalize3d_target);
        x[4] = _mm_xor_ps(x[4], x[4]);
        w32(0x166df5u, gp[edi] + 0x84u, low_bits(x[4]));
        transform_plane(0u, gp[ebx], gp[esi]);
    }

    void build_plane1(std::uint32_t frustum_ptr) {
        auto &gp = this->gp;
        auto &x = this->s.xmm;
        x[0] = lane0(r32(0x166eb8u, frustum_ptr + 0x14u));
        x[1] = lane0(r32(0x166ebdu, logic::one_global));
        gp[ebp] = frustum_ptr + 0x88u;
        gp[eax] = gp[ebp];
        w32(0x166ecdu, gp[ebp] + 0x0u, low_bits(x[1]));
        w32(0x166ed2u, gp[ebp] + 0x4u, low_bits(x[4]));
        w32(0x166ed7u, gp[ebp] + 0x8u, low_bits(x[0]));
        call_direct(0x166edcu, logic::normalize3d_target);
        x[4] = _mm_xor_ps(x[4], x[4]);
        w32(0x166ee4u, gp[edi] + 0x94u, low_bits(x[4]));
        transform_plane(1u, gp[ebp], gp[esi]);
    }

    void build_plane2(std::uint32_t frustum_ptr) {
        auto &gp = this->gp;
        auto &x = this->s.xmm;
        x[1] = lane0(r32(0x166faau, logic::neg_one_global));
        gp[eax] = frustum_ptr + 0x98u;
        x[0] = _mm_sub_ss(x[4], lane0(r32(0x166fbbu, frustum_ptr + 0x18u)));
        w32(0x166fc0u, gp[esp] + 0x14u, gp[eax]);
        w32(0x166fc4u, gp[eax] + 0x0u, low_bits(x[4]));
        w32(0x166fc8u, gp[eax] + 0x4u, low_bits(x[1]));
        w32(0x166fcdu, gp[eax] + 0x8u, low_bits(x[0]));
        call_direct(0x166fd2u, logic::normalize3d_target);
        gp[eax] = r32(0x166fd7u, gp[esp] + 0x14u);
        x[4] = _mm_xor_ps(x[4], x[4]);
        w32(0x166fdeu, gp[edi] + 0xa4u, low_bits(x[4]));
        transform_plane(2u, gp[eax], gp[esi]);
    }

    std::uint32_t build_plane3(std::uint32_t frustum_ptr) {
        auto &gp = this->gp;
        auto &x = this->s.xmm;
        x[0] = lane0(r32(0x1670a1u, frustum_ptr + 0x1cu));
        x[1] = lane0(r32(0x1670a6u, logic::one_global));
        gp[eax] = frustum_ptr + 0xa8u;
        w32(0x1670b4u, gp[eax] + 0x0u, low_bits(x[4]));
        w32(0x1670b8u, gp[eax] + 0x4u, low_bits(x[1]));
        w32(0x1670bdu, gp[eax] + 0x8u, low_bits(x[0]));
        call_direct(0x1670c2u, logic::normalize3d_target);
        x[4] = _mm_xor_ps(x[4], x[4]);
        w32(0x1670cau, gp[edi] + 0xb4u, low_bits(x[4]));
        transform_plane(3u, gp[edi] + 0xa8u, gp[esi]);
        return gp[ecx];
    }

    bool has_custom_clip(std::uint32_t camera_ptr) {
        const std::uint32_t v = r8(0x1671a1u, camera_ptr + 0x6cu);
        set_low_byte(this->gp[edx], v);
        this->flags.logic(v & 0xffu, 1);
        return !this->flags.zf;
    }

    void build_plane4_custom(std::uint32_t camera_ptr, std::uint32_t frustum_ptr) {
        auto &x = this->s.xmm;
        x[0] = _mm_sub_ss(x[4], lane0(r32(0x1671abu, camera_ptr + 0x74u)));
        w32(0x1671b0u, frustum_ptr + 0xb8u, low_bits(x[0]));
        x[0] = _mm_sub_ss(x[4], lane0(r32(0x1671bbu, camera_ptr + 0x78u)));
        w32(0x1671c0u, frustum_ptr + 0xbcu, low_bits(x[0]));
        x[0] = _mm_sub_ss(x[4], lane0(r32(0x1671cbu, camera_ptr + 0x7cu)));
        w32(0x1671d0u, frustum_ptr + 0xc0u, low_bits(x[0]));
        x[0] = _mm_sub_ss(x[4], lane0(r32(0x1671dbu, camera_ptr + 0x80u)));
        w32(0x1671e3u, frustum_ptr + 0xc4u, low_bits(x[0]));
    }

    void build_plane4_default(std::uint32_t frustum_ptr) {
        auto &x = this->s.xmm;
        x[0] = lane0(r32(0x1671f0u, logic::one_global));
        w32(0x1671f8u, frustum_ptr + 0xc0u, low_bits(x[0]));
        w32(0x167200u, frustum_ptr + 0xb8u, low_bits(x[4]));
        w32(0x167208u, frustum_ptr + 0xbcu, low_bits(x[4]));
        w32(0x167210u, frustum_ptr + 0xc4u, low_bits(x[4]));
        transform_plane(4u, frustum_ptr + 0xb8u, this->gp[esi]);
    }

    void build_plane5(std::uint32_t camera_ptr, std::uint32_t frustum_ptr) {
        auto &gp = this->gp;
        auto &x = this->s.xmm;
        w32(0x1672f4u, frustum_ptr + 0xc8u, low_bits(x[4]));
        w32(0x1672fcu, frustum_ptr + 0xccu, low_bits(x[4]));
        x[0] = lane0(r32(0x167304u, logic::neg_one_global));
        w32(0x16730cu, frustum_ptr + 0xd0u, low_bits(x[0]));
        gp[ecx] = r32(0x167314u, camera_ptr + 0x88u);
        w32(0x16731au, frustum_ptr + 0xd4u, gp[ecx]);
        transform_plane(5u, frustum_ptr + 0xc8u, gp[esi]);
    }

    void compute_corner_rays(std::uint32_t frustum_ptr) {
        auto &x = this->s.xmm;
        const std::uint32_t origin = this->gp[ecx];
        for (unsigned i = 0u; i < 4u; ++i) {
            for (unsigned c = 0u; c < 3u; ++c) {
                const unsigned idx = i * 3u + c;
                const std::uint32_t corner_off = 0x24u + idx * 4u;
                const std::uint32_t ray_off = 0xd8u + idx * 4u;
                x[0] = lane0(r32(kRayPcs[idx][0], frustum_ptr + corner_off));
                x[0] = _mm_sub_ss(x[0], lane0(r32(kRayPcs[idx][1], origin + c * 4u)));
                w32(kRayPcs[idx][2], frustum_ptr + ray_off, low_bits(x[0]));
            }
        }
    }

    std::uint32_t plane0_ptr() const { return this->gp[ebx]; }
    std::uint32_t plane1_ptr() const { return this->gp[ebp]; }
    std::uint32_t plane3_ptr() const { return this->gp[eax]; }
    std::uint32_t origin_ptr() const { return this->gp[ecx]; }

    bool check_incidence_x0(std::uint32_t plane_addr, std::uint32_t pt_addr, std::uint32_t &out_plane2) {
        auto &fp = this->s.fp;
        const auto *pc = kCheckTable[0].pc;
        fp.push(ext_f32(r32(pc[0], plane_addr + 0x8u)));
        fp.status &= ~0x200u;
        fp.st(0) = x87_mul(fp.st(0), ext_f32(r32(pc[1], pt_addr + 0x8u)));
        out_plane2 = r32(0x1674d9u, this->gp[esp] + 0x14u);
        this->gp[edx] = out_plane2;
        fp.push(ext_f32(r32(pc[2], plane_addr + 0x4u)));
        fp.status &= ~0x200u;
        this->gp[esi] = this->flags.logic(0u, 4);
        fp.st(0) = x87_mul(fp.st(0), ext_f32(r32(pc[3], pt_addr + 0x4u)));
        fp.st(1) = x87_add(fp.st(1), fp.st(0));
        fp.pop();
        fp.push(ext_f32(r32(pc[4], plane_addr + 0x0u)));
        fp.status &= ~0x200u;
        fp.st(0) = x87_mul(fp.st(0), ext_f32(r32(pc[5], pt_addr + 0x0u)));
        fp.st(1) = x87_add(fp.st(1), fp.st(0));
        fp.pop();
        fp.st(0) = x87_sub(fp.st(0), ext_f32(r32(pc[6], plane_addr + 0xcu)));
        fp.st(0) = std::fabs(fp.st(0));
        fp.status &= ~0x200u;
        fp.push(ext_f32(r32(pc[7], logic::check_epsilon_global)));
        fp.status &= ~0x200u;
        this->s.flags = this->flags;
        this->s.compare_and_pop(fp.st(1));
        this->flags = this->s.flags;
        fp.status &= ~0x200u;
        fp.pop();
        return this->flags.cf || this->flags.zf;
    }

    bool check_incidence(unsigned idx, std::uint32_t plane_addr, std::uint32_t pt_addr) {
        auto &fp = this->s.fp;
        const auto &tbl = kCheckTable[idx];
        const auto *pc = tbl.pc;
        fp.push(ext_f32(r32(pc[0], plane_addr + 0x8u)));
        fp.status &= ~0x200u;
        fp.st(0) = x87_mul(fp.st(0), ext_f32(r32(pc[1], pt_addr + 0x8u)));
        fp.push(ext_f32(r32(pc[2], plane_addr + 0x4u)));
        fp.status &= ~0x200u;
        fp.st(0) = x87_mul(fp.st(0), ext_f32(r32(pc[3], pt_addr + 0x4u)));
        fp.st(1) = x87_add(fp.st(1), fp.st(0));
        fp.pop();
        if (tbl.swap_x_reads) {
            fp.push(ext_f32(r32(pc[4], pt_addr + 0x0u)));
            fp.status &= ~0x200u;
            fp.st(0) = x87_mul(fp.st(0), ext_f32(r32(pc[5], plane_addr + 0x0u)));
        } else {
            fp.push(ext_f32(r32(pc[4], plane_addr + 0x0u)));
            fp.status &= ~0x200u;
            fp.st(0) = x87_mul(fp.st(0), ext_f32(r32(pc[5], pt_addr + 0x0u)));
        }
        fp.st(1) = x87_add(fp.st(1), fp.st(0));
        fp.pop();
        fp.st(0) = x87_sub(fp.st(0), ext_f32(r32(pc[6], plane_addr + 0xcu)));
        fp.st(0) = std::fabs(fp.st(0));
        fp.status &= ~0x200u;
        fp.push(ext_f32(r32(pc[7], logic::check_epsilon_global)));
        fp.status &= ~0x200u;
        this->s.flags = this->flags;
        this->s.compare_and_pop(fp.st(1));
        this->flags = this->s.flags;
        fp.status &= ~0x200u;
        fp.pop();
        return this->flags.cf || this->flags.zf;
    }

    void set_error_str(std::uint32_t addr) { this->gp[esi] = addr; }

    void update_debug_flag() {
        auto &gp = this->gp;
        const std::uint32_t v = r8(0x167785u, logic::debug_flag_global);
        set_low_byte(gp[eax], v);
        this->flags.logic(v & 0xffu, 1);
        if (this->flags.zf) {
            mark(LogicBranch::debug_flag_off);
            return;
        }
        this->flags.logic(gp[esi] & gp[esi], 4);
        if (this->flags.zf) {
            mark(LogicBranch::debug_flag_no_error);
            return;
        }
        mark(LogicBranch::debug_flag_cleared);
        w8(0x167792u, logic::debug_flag_global, 0u);
    }

    void return_valid() {
        auto &gp = this->gp;
        gp[esi] = this->pop(0x167799u);
        gp[ebp] = this->pop(0x16779au);
        set_low_byte(gp[eax], 1u);
        gp[ebx] = this->pop(0x16779du);
        this->ret(0x16779eu, 8u);
        this->publish(0x16779eu);
    }

    void run() {
        logic::render_frustum_build::build(*this, this->gp[ecx], this->gp[edi]);
    }
};

template<class State, class Reference, class Direct>
bool bridge(State &s, Reference reference, Direct direct) {
    return run_owner(s, 0x166c90u, 0x16779eu, reference_mode(), verify_mode(), coverage(), summary(), reference,
        [&](State &v, std::uint32_t *c, Trace<State> *t) { return Adapter<State, Direct>(v, c, t, direct); });
}
} // namespace halo2::native_render_frustum_build_detail
