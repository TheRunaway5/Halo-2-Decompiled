#pragma once
// Boundary adapter for GPU occlusion-test lens flare quad submission, 2E520.
#include "rendering/effects/native_tu15_lens_query_issue_occlusion_quad_systems.hpp"
#include "gameplay/native_tu15_small_queries_common.hpp"
#include "gameplay/native_tu15_x87_helpers.hpp"
#include "physics/runtime/native_tu15_matrix_leaves.hpp"
#include "physics/runtime/physics_world_runtime_internal.hpp"
#include <bit>
#include <cstring>
#include <xmmintrin.h>

namespace halo2::native_lens_query_issue_occlusion_quad_detail {
using native_object_tick_detail::Trace;
using namespace native_object_tick_detail::boundary;
using native_small_queries_detail::flag;
using native_small_queries_detail::VerifySummary;
using native_small_queries_detail::run_owner;
using native_tu15_leaves::ordered_difference_ss;
using native_tu15_leaves::ordered_mul_ss;
using native_tu15_leaves::ordered_sum_ss;
namespace logic = halo2::native_lens_query_issue_occlusion_quad;
using Access = logic::lens_query_issue_occlusion_quad::Access;
using Outcome = logic::lens_query_issue_occlusion_quad::Outcome;

inline bool reference_mode() { static const bool v = flag("HALO2_REFERENCE_LENS_QUERY_ISSUE_OCCLUSION_QUAD"); return v; }
inline bool verify_mode() { static const bool v = flag("HALO2_VERIFY_LENS_QUERY_ISSUE_OCCLUSION_QUAD"); return v; }
enum Branch : unsigned { rejected_invalid_or_culled, rejected_offscreen_or_area, submitted_quad, branch_count };
static_assert(unsigned(Outcome::submitted_quad) + 1u == Branch::branch_count);
inline std::atomic<std::uint64_t> &coverage() { static std::atomic<std::uint64_t> v{0}; return v; }
inline VerifySummary &summary() { static VerifySummary v{"Lens query issue occlusion quad"}; return v; }

inline constexpr std::uint32_t sites[]{
    0x2e523u, 0x2e527u, 0x2e52eu, 0x2e530u, 0x2e538u, 0x2e540u, 0x2e544u, 0x2e547u,
    0x2e54au, 0x2e54eu, 0x2e556u, 0x2e55eu, 0x2e570u, 0x2e574u, 0x2e57du, 0x2e584u,
    0x2e5a2u, 0x2e5b8u, 0x2e5bcu, 0x2e5c6u, 0x2e5cau, 0x2e5ccu, 0x2e5dbu, 0x2e5dfu,
    0x2e5e5u, 0x2e5edu, 0x2e5f3u, 0x2e5fbu, 0x2e601u, 0x2e609u, 0x2e60fu, 0x2e617u,
    0x2e61du, 0x2e625u, 0x2e62bu, 0x2e633u, 0x2e639u, 0x2e646u, 0x2e655u, 0x2e661u,
    0x2e66bu, 0x2e671u, 0x2e67bu, 0x2e68du, 0x2e695u, 0x2e69bu, 0x2e6a4u, 0x2e6acu,
    0x2e6b2u, 0x2e6bau, 0x2e6c0u, 0x2e6c6u, 0x2e6e6u, 0x2e6eeu, 0x2e6f7u, 0x2e701u,
    0x2e70eu, 0x2e714u, 0x2e71fu, 0x2e72cu, 0x2e732u, 0x2e739u, 0x2e73du, 0x2e745u,
    0x2e749u, 0x2e74du, 0x2e751u, 0x2e759u, 0x2e75du, 0x2e761u, 0x2e765u, 0x2e76du,
    0x2e771u, 0x2e775u, 0x2e779u, 0x2e781u, 0x2e787u, 0x2e78du, 0x2e791u, 0x2e797u,
    0x2e7aau, 0x2e7b6u, 0x2e7c7u, 0x2e7d0u, 0x2e7dau, 0x2e7e7u, 0x2e7edu, 0x2e7f8u,
    0x2e805u, 0x2e80bu, 0x2e816u, 0x2e818u, 0x2e81du, 0x2e82cu, 0x2e832u, 0x2e839u,
    0x2e845u, 0x2e847u, 0x2e84au, 0x2e850u, 0x2e852u, 0x2e857u, 0x2e866u, 0x2e86cu,
    0x2e871u, 0x2e877u, 0x2e87cu, 0x2e882u, 0x2e887u, 0x2e88du, 0x2e893u, 0x2e89bu,
    0x2e89du, 0x2e8a3u, 0x2e8a5u, 0x2e8aau, 0x2e8b9u, 0x2e8bfu, 0x2e8c4u, 0x2e8cau,
    0x2e8cfu, 0x2e8d5u, 0x2e8dau, 0x2e8e0u, 0x2e8e6u, 0x2e8eeu, 0x2e8f0u, 0x2e8f6u,
    0x2e8f8u, 0x2e8fdu, 0x2e90cu, 0x2e912u, 0x2e917u, 0x2e91du, 0x2e922u, 0x2e928u,
    0x2e92du, 0x2e933u, 0x2e939u, 0x2e941u, 0x2e943u, 0x2e949u, 0x2e94bu, 0x2e950u,
    0x2e95fu, 0x2e965u, 0x2e96au, 0x2e970u, 0x2e975u, 0x2e97bu, 0x2e980u, 0x2e986u,
    0x2e98cu, 0x2e994u, 0x2e99bu,
};
static_assert(sizeof(sites) / sizeof(sites[0]) == unsigned(Access::area_final_r) + 1u);

template<class Adapter>
struct Memory64 : Memory<Adapter> {
    explicit Memory64(Adapter &a) : Memory<Adapter>(a) {}
    void write64_bits(Access a, std::uint32_t addr, std::uint64_t bits) {
        __m128 raw = _mm_setzero_ps();
        std::memcpy(&raw, &bits, 8);
        this->b.store_half(sites[unsigned(a)], addr, raw, 0);
    }
};

template<class State, class Route>
struct Adapter : Port<State> {
    Route &route;
    Adapter(State &s, std::uint32_t *c, Trace<State> *t, Route &r) : Port<State>(s, c, t, {}), route(r) {}
    std::uint32_t instruction(Access a, std::uint32_t) const { return sites[unsigned(a)]; }
    std::uint32_t esp_off(std::uint32_t off) const { return this->gp[Register::esp] + off; }
    std::uint32_t edx_val() const { return this->gp[edx]; }
    static __m128 from_bits(std::uint32_t bits) { return _mm_set_ss(std::bit_cast<float>(bits)); }
    std::uint32_t xmm0_bits() const { return std::bit_cast<std::uint32_t>(_mm_cvtss_f32(this->s.xmm[0])); }
    std::uint32_t xmm1_bits() const { return std::bit_cast<std::uint32_t>(_mm_cvtss_f32(this->s.xmm[1])); }
    std::uint32_t xmm2_bits() const { return std::bit_cast<std::uint32_t>(_mm_cvtss_f32(this->s.xmm[2])); }
    std::uint32_t xmm3_bits() const { return std::bit_cast<std::uint32_t>(_mm_cvtss_f32(this->s.xmm[3])); }

    void loaded(Access a, std::uint32_t, std::uint32_t v) {
        switch (a) {
        case Access::arg_desc_r: case Access::cam_flags_val_r:
        case Access::pb_put_0_r: case Access::pb_min_0_r:
        case Access::pb_put_v0_r: case Access::pb_min_v0_r:
        case Access::pb_put_v1_r: case Access::pb_min_v1_r:
        case Access::pb_put_v2_r: case Access::pb_min_v2_r:
        case Access::pb_put_v3_r: case Access::pb_min_v3_r:
            this->gp[eax] = v; break;
        case Access::desc_tag_r: case Access::arg_cam_flags_r: case Access::dev_flags_r:
            this->gp[edx] = v; break;
        case Access::desc_pos_x_r: case Access::desc_pos_y_r: case Access::tag_table_ptr_r:
        case Access::dev_ptr_0_r: case Access::dev_ptr_v0_r: case Access::dev_ptr_v1_r:
        case Access::dev_ptr_v2_r: case Access::dev_ptr_v3_r:
            this->gp[esi] = v; break;
        case Access::desc_pos_z_r: case Access::tag_def_2_r:
            this->gp[ecx] = v; break;
        case Access::desc_norm_x_r: case Access::desc_norm_y_r: case Access::desc_norm_z_r:
            this->gp[ecx] = v & 0xffu; break;
        case Access::tag_def_1_r:
            this->gp[ebx] = v; break;
        case Access::tag_scale_idx_r:
            this->gp[edx] = static_cast<std::uint32_t>(static_cast<std::int32_t>(static_cast<std::int16_t>(v))); break;
        case Access::tag_offset_mode_r:
            this->gp[eax] = static_cast<std::uint32_t>(static_cast<std::int32_t>(static_cast<std::int16_t>(v))); break;
        default: break;
        }
    }
    void stored(Access, std::uint32_t, std::uint32_t) {}

    void enter() { this->gp[Register::esp] = this->flags.minus(this->gp[Register::esp], 0x34u, 4); }
    std::uint32_t push_ebx_esi_pos_ptr(std::uint32_t desc) {
        this->push(0x2e529u, this->gp[ebx]);
        this->push(0x2e52au, this->gp[esi]);
        this->gp[ecx] = desc + 4u;
        return this->gp[ecx];
    }
    void load_unpack_consts(std::uint32_t unp, std::uint32_t one) {
        this->s.xmm[4] = from_bits(unp);
        this->s.xmm[3] = from_bits(one);
    }
    void cvtsi_xmm0(std::uint8_t v) { this->s.xmm[0] = _mm_cvtsi32_ss(this->s.xmm[0], static_cast<std::int32_t>(v)); }
    void cvtsi_xmm1(std::uint8_t v) { this->s.xmm[1] = _mm_cvtsi32_ss(this->s.xmm[1], static_cast<std::int32_t>(v)); }
    std::uint32_t cvtsi_xmm2_and_tag_idx(std::uint8_t v, std::uint32_t tag_h) {
        this->s.xmm[2] = _mm_cvtsi32_ss(this->s.xmm[2], static_cast<std::int32_t>(v));
        this->gp[ecx] = this->flags.logic(tag_h & 0xffffu, 4);
        this->gp[ebx] = this->gp[ecx];
        return this->gp[ecx];
    }
    std::uint32_t shift_tag_off(std::uint32_t idx) {
        this->gp[ebx] = this->flags.shift(idx, 4u, 4);
        return this->gp[ebx];
    }
    std::uint32_t shift_tag_off_ecx(std::uint32_t idx) {
        this->gp[ecx] = this->flags.shift(idx, 4u, 4);
        return this->gp[ecx];
    }
    void push_edi_zero() {
        this->push(0x2e581u, this->gp[edi]);
        this->gp[edi] = this->flags.logic(this->gp[edi] ^ this->gp[edi], 4);
    }
    bool unpack_normal_and_test_scaled(std::uint8_t tf1) {
        this->flags.logic(tf1 & 0x40u, 1);
        this->s.xmm[0] = ordered_difference_ss(ordered_mul_ss(this->s.xmm[0], this->s.xmm[4]), this->s.xmm[3]);
        this->s.xmm[1] = ordered_difference_ss(ordered_mul_ss(this->s.xmm[1], this->s.xmm[4]), this->s.xmm[3]);
        this->s.xmm[2] = ordered_difference_ss(ordered_mul_ss(this->s.xmm[2], this->s.xmm[4]), this->s.xmm[3]);
        return !this->flags.zf;
    }
    void set_xmm4_bits(std::uint32_t v) { this->s.xmm[4] = from_bits(v); }
    void copy_xmm3_to_xmm4() { this->s.xmm[4] = this->s.xmm[3]; }
    bool is_invalid_tag(std::uint32_t th) {
        this->flags.minus(th, 0xffffffffu, 4);
        return this->flags.zf;
    }
    bool flag_bit1_set(std::uint8_t f) {
        this->flags.logic(f & 2u, 1);
        return !this->flags.zf;
    }
    bool apply_rad_scale_and_check_mode(std::uint32_t cam_flags, std::uint32_t tag_rad) {
        this->s.xmm[7] = from_bits(tag_rad);
        const auto al = this->flags.logic((cam_flags & 0xffu) & 0x38u, 1);
        this->gp[eax] = (this->gp[eax] & ~0xffu) | al;
        this->flags.minus(al, 0x20u, 1);
        this->s.xmm[7] = ordered_mul_ss(this->s.xmm[7], this->s.xmm[4]);
        return this->flags.zf;
    }
    std::uint32_t load_xmm3(std::uint32_t v) { this->s.xmm[3] = from_bits(v); return xmm3_bits(); }
    void mul_xmm7_by_factor(std::uint32_t f) {
        this->s.xmm[3] = ordered_mul_ss(from_bits(f), this->s.xmm[7]);
        this->s.xmm[7] = this->s.xmm[3];
    }
    int classify_offset_mode(std::uint16_t omode) {
        const auto sx = static_cast<std::uint32_t>(static_cast<std::int32_t>(static_cast<std::int16_t>(omode)));
        this->gp[eax] = this->flags.minus(sx, 0u, 4);
        if (this->flags.zf) return 0;
        this->gp[eax] = this->flags.increment(this->gp[eax], 4, true);
        return this->flags.zf ? 1 : 2;
    }
    void offset_bb_xz(std::uint32_t bbs, std::uint32_t px0, std::uint32_t pz0) {
        this->s.xmm[3] = ordered_mul_ss(this->s.xmm[7], from_bits(bbs));
        this->s.xmm[0] = ordered_sum_ss(ordered_mul_ss(this->s.xmm[0], this->s.xmm[3]), from_bits(px0));
        this->s.xmm[2] = ordered_sum_ss(ordered_mul_ss(this->s.xmm[2], this->s.xmm[3]), from_bits(pz0));
    }
    void offset_bb_y() { this->s.xmm[1] = ordered_mul_ss(this->s.xmm[1], this->s.xmm[3]); }
    std::uint32_t offset_cam_x(std::uint32_t cfx, std::uint32_t px0) {
        this->s.xmm[0] = _mm_xor_ps(this->s.xmm[0], this->s.xmm[0]);
        this->s.xmm[0] = ordered_difference_ss(this->s.xmm[0], this->s.xmm[7]);
        this->s.xmm[1] = ordered_sum_ss(ordered_mul_ss(this->s.xmm[0], from_bits(cfx)), from_bits(px0));
        return xmm1_bits();
    }
    std::uint32_t offset_cam_zy(std::uint32_t cfz, std::uint32_t pz0, std::uint32_t cfy) {
        this->s.xmm[1] = this->s.xmm[0];
        this->s.xmm[0] = ordered_sum_ss(ordered_mul_ss(this->s.xmm[0], from_bits(cfz)), from_bits(pz0));
        this->s.xmm[1] = ordered_mul_ss(this->s.xmm[1], from_bits(cfy));
        return xmm0_bits();
    }
    std::uint32_t add_xmm1_y(std::uint32_t py0) {
        this->s.xmm[1] = ordered_sum_ss(this->s.xmm[1], from_bits(py0));
        return xmm1_bits();
    }
    bool call_project_viewport() {
        this->gp[eax] = this->gp[Register::esp] + 0xcu;
        this->push(0x2e6d0u, this->gp[eax]);
        this->gp[esi] = this->gp[Register::esp] + 0x28u;
        this->gp[eax] = this->gp[Register::esp] + 0x18u;
        this->call_routed(route, 0x2e6d9u, 0x2e6deu, logic::kProjectViewportTarget);
        const auto al = this->gp[eax] & 0xffu;
        this->flags.logic(al & al, 1);
        return !this->flags.zf;
    }
    int clamp_rad_first(std::uint32_t minr, std::uint32_t rx, std::uint32_t maxr) {
        this->s.xmm[0] = from_bits(minr);
        this->s.xmm[1] = from_bits(rx);
        this->flags.scalar_compare(this->s.xmm[0], this->s.xmm[1], false);
        this->s.xmm[2] = from_bits(maxr);
        if (!this->flags.cf && !this->flags.zf) return -1;
        this->flags.scalar_compare(this->s.xmm[1], this->s.xmm[2], false);
        if (!this->flags.cf && !this->flags.zf) return 1;
        return 0;
    }
    int clamp_rad_second(std::uint32_t ry) {
        this->s.xmm[1] = from_bits(ry);
        this->flags.scalar_compare(this->s.xmm[0], this->s.xmm[1], false);
        if (!this->flags.cf && !this->flags.zf) return -1;
        this->flags.scalar_compare(this->s.xmm[1], this->s.xmm[2], false);
        if (!this->flags.cf && !this->flags.zf) return 1;
        return 0;
    }
    void fp_push_and_sub_esp8(std::uint32_t f) {
        this->s.fp.push(physics_world_runtime_detail::ext(std::bit_cast<float>(f)));
        this->gp[Register::esp] = this->flags.minus(this->gp[Register::esp], 8u, 4);
    }
    std::uint64_t fp_sub_double_spill(std::uint32_t r) {
        this->s.fp.st(0) = physics_world_runtime_detail::sub(this->s.fp.st(0), physics_world_runtime_detail::ext(std::bit_cast<float>(r)));
        const auto out = native_tu15_x87::double_spill(this->s.fp.st(0), this->s.fp.status);
        this->s.fp.pop();
        return out;
    }
    std::uint64_t fp_push_sub_double_spill(std::uint32_t a, std::uint32_t b) {
        this->s.fp.push(physics_world_runtime_detail::ext(std::bit_cast<float>(a)));
        this->s.fp.st(0) = physics_world_runtime_detail::sub(this->s.fp.st(0), physics_world_runtime_detail::ext(std::bit_cast<float>(b)));
        const auto out = native_tu15_x87::double_spill(this->s.fp.st(0), this->s.fp.status);
        this->s.fp.pop();
        return out;
    }
    std::uint64_t fp_push_add_double_spill(std::uint32_t a, std::uint32_t b) {
        this->s.fp.push(physics_world_runtime_detail::ext(std::bit_cast<float>(a)));
        this->s.fp.st(0) = physics_world_runtime_detail::add(this->s.fp.st(0), physics_world_runtime_detail::ext(std::bit_cast<float>(b)));
        const auto out = native_tu15_x87::double_spill(this->s.fp.st(0), this->s.fp.status);
        this->s.fp.pop();
        return out;
    }
    std::uint32_t call_floor_and_single_spill(std::uint32_t call_site, std::uint32_t ret_site) {
        this->call_routed(route, call_site, ret_site, logic::kFloorDoubleTarget);
        const auto res = native_tu15_x87::single_spill(this->s.fp.st(0), this->s.fp.status);
        this->s.fp.pop();
        return res;
    }
    void call_floor_only(std::uint32_t call_site, std::uint32_t ret_site) {
        this->call_routed(route, call_site, ret_site, logic::kFloorDoubleTarget);
    }
    void sub_x_area(std::uint32_t x1, std::uint32_t x0) {
        this->s.xmm[1] = ordered_difference_ss(from_bits(x1), from_bits(x0));
    }
    std::uint32_t fp_pop_single_spill() {
        const auto res = native_tu15_x87::single_spill(this->s.fp.st(0), this->s.fp.status);
        this->s.fp.pop();
        return res;
    }
    bool compute_area_add_esp8(std::uint32_t y1, std::uint32_t y0) {
        this->s.xmm[0] = ordered_mul_ss(ordered_difference_ss(from_bits(y1), from_bits(y0)), this->s.xmm[1]);
        this->s.xmm[1] = _mm_xor_ps(this->s.xmm[1], this->s.xmm[1]);
        this->gp[Register::esp] = this->flags.plus(this->gp[Register::esp], 8u, 4);
        this->flags.scalar_compare(this->s.xmm[0], this->s.xmm[1], false);
        return !this->flags.cf && !this->flags.zf;
    }
    bool area_exceeds_max(std::uint32_t max_a) {
        this->s.xmm[2] = from_bits(max_a);
        this->flags.scalar_compare(this->s.xmm[2], this->s.xmm[0], false);
        return this->flags.cf;
    }
    int clamp_depth_first(std::uint32_t sz, std::uint32_t max_d) {
        this->s.xmm[2] = from_bits(sz);
        this->flags.scalar_compare(this->s.xmm[1], this->s.xmm[2], false);
        this->s.xmm[0] = from_bits(max_d);
        if (!this->flags.cf && !this->flags.zf) return -1;
        this->flags.scalar_compare(this->s.xmm[2], this->s.xmm[0], false);
        if (!this->flags.cf && !this->flags.zf) return 1;
        return 0;
    }
    int clamp_depth_second(std::uint32_t sw) {
        this->s.xmm[2] = from_bits(sw);
        this->flags.scalar_compare(this->s.xmm[1], this->s.xmm[2], false);
        if (!this->flags.cf && !this->flags.zf) return -1;
        this->flags.scalar_compare(this->s.xmm[2], this->s.xmm[0], false);
        if (!this->flags.cf && !this->flags.zf) return 1;
        return 0;
    }
    void call_flush_dirty_states() {
        this->call_routed(route, 0x2e811u, 0x2e816u, logic::kFlushDirtyStatesTarget);
    }
    bool needs_flush(std::uint32_t put, std::uint32_t lim) {
        this->flags.minus(put, lim, 4);
        return !this->flags.cf;
    }
    std::uint32_t flush_pb_ecx(std::uint32_t ms, std::uint32_t push_site, std::uint32_t call_site, std::uint32_t ret_site) {
        this->gp[ecx] = this->flags.right(ms, 1u, 4, false);
        this->push(push_site, this->gp[ecx]);
        this->call_routed(route, call_site, ret_site, logic::kFlushPushBufferTarget);
        return this->gp[eax];
    }
    std::uint32_t flush_pb_edx(std::uint32_t ms, std::uint32_t push_site, std::uint32_t call_site, std::uint32_t ret_site) {
        this->gp[edx] = this->flags.right(ms, 1u, 4, false);
        this->push(push_site, this->gp[edx]);
        this->call_routed(route, call_site, ret_site, logic::kFlushPushBufferTarget);
        return this->gp[eax];
    }
    std::uint32_t advance_put_and_or_flag(std::uint32_t put, std::uint32_t dflags) {
        this->gp[eax] = this->flags.plus(put, 8u, 4);
        this->gp[edx] = this->flags.logic(dflags | 0x800u, 4);
        return this->gp[eax];
    }
    std::uint32_t load_xmm0(std::uint32_t v) { this->s.xmm[0] = from_bits(v); return xmm0_bits(); }
    std::uint32_t advance_put_20(std::uint32_t put) {
        this->gp[eax] = this->flags.plus(put, 0x14u, 4);
        return this->gp[eax];
    }
    void call_end_visibility_query() {
        this->call_routed(route, 0x2e996u, 0x2e99bu, logic::kEndVisibilityQueryTarget);
    }
    void epilog_submitted(std::uint32_t area_f) {
        this->gp[eax] = static_cast<std::uint32_t>(_mm_cvttss_si32(from_bits(area_f)));
        this->gp[edi] = this->pop(0x2e9a1u);
        this->gp[esi] = this->pop(0x2e9a2u);
        this->gp[ebx] = this->pop(0x2e9a3u);
        this->gp[Register::esp] = this->flags.plus(this->gp[Register::esp], 0x34u, 4);
        this->ret(0x2e9a7u, 8u);
        this->publish(0x2e9a7u);
    }
    void epilog_rejected() {
        this->gp[eax] = this->gp[edi];
        this->gp[edi] = this->pop(0x2e9acu);
        this->gp[esi] = this->pop(0x2e9adu);
        this->gp[ebx] = this->pop(0x2e9aeu);
        this->gp[Register::esp] = this->flags.plus(this->gp[Register::esp], 0x34u, 4);
        this->ret(0x2e9b2u, 8u);
        this->publish(0x2e9b2u);
    }
    void run() {
        Memory64<Adapter> memory{*this};
        this->reached(unsigned(logic::lens_query_issue_occlusion_quad::run(memory, *this)));
    }
};

template<class State, class Reference, class Route>
bool bridge(State &s, Reference reference, Route route) {
    return run_owner(s, 0x2e520u, 0x2e9b2u, reference_mode(), verify_mode(), coverage(), summary(), reference,
        [&](State &v, std::uint32_t *c, Trace<State> *t) { return Adapter<State, Route>(v, c, t, route); });
}
} // namespace halo2::native_lens_query_issue_occlusion_quad_detail
