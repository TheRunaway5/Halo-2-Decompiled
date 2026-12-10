#pragma once
// Boundary adapter for cloth attachment sync and teleport offset, 11A160
// (native_tu15_cloth_attachment_sync_systems.hpp).
// ABI: EAX = cloth_handle -> RET 0.
// HALO2_REFERENCE_CLOTH_ATTACHMENT_SYNC=1 restores the translated body.
// HALO2_VERIFY_CLOTH_ATTACHMENT_SYNC=1 records the native run and replays
// the unmodified translated body against it.
#include "physics/native_tu15_cloth_attachment_sync_systems.hpp"
#include "gameplay/native_tu15_small_queries_common.hpp"
#include "gameplay/native_tu15_x87_helpers.hpp"
#include <bit>
#include <utility>
#include <xmmintrin.h>

namespace halo2::native_cloth_attachment_sync_detail {
using native_object_tick_detail::Trace;
using namespace native_object_tick_detail::boundary;
using native_small_queries_detail::flag;
using native_small_queries_detail::VerifySummary;
using native_small_queries_detail::run_owner;
namespace logic = halo2::native_cloth_attachment_sync;
using Access = logic::cloth_attachment_sync::Access;
using Outcome = logic::cloth_attachment_sync::Outcome;

inline bool reference_mode() { static const bool v = flag("HALO2_REFERENCE_CLOTH_ATTACHMENT_SYNC"); return v; }
inline bool verify_mode() { static const bool v = flag("HALO2_VERIFY_CLOTH_ATTACHMENT_SYNC"); return v; }
enum Branch : unsigned {
    no_shift_no_attachments,
    no_shift_with_attachments,
    shifted_no_attachments,
    shifted_with_attachments,
    branch_count,
};
static_assert(unsigned(Outcome::shifted_with_attachments) + 1u == Branch::branch_count);
inline std::atomic<std::uint64_t> &coverage() { static std::atomic<std::uint64_t> v{0}; return v; }
inline VerifySummary &summary() { static VerifySummary v{"Cloth attachment sync"}; return v; }

inline __m128 scalar(std::uint32_t bits) { return _mm_set_ss(std::bit_cast<float>(bits)); }
inline std::uint32_t scalar_bits(__m128 v) { return std::bit_cast<std::uint32_t>(_mm_cvtss_f32(v)); }
inline long double ext_f32(std::uint32_t bits) { return physics_step_detail::ext(std::bit_cast<float>(bits)); }
inline std::uint32_t sext16(std::uint16_t v) { return std::uint32_t(std::int32_t(std::bit_cast<std::int16_t>(v))); }

inline constexpr std::uint32_t sites[]{
    0x11a166u, 0x11a171u, 0x11a176u, 0x11a185u, 0x11a189u,
    0x11a18du, 0x11a193u, 0x11a19bu, 0x11a1a9u,
    0x11a1adu, 0x11a1b3u, 0x11a1beu,
    0x11a1c6u, 0x11a1c8u, 0x11a1cbu,
    0x11a1ceu, 0x11a1d2u, 0x11a1e3u, 0x11a1e7u, 0x11a1f4u, 0x11a1f8u,
    0x11a215u,
    0x11a21eu,
    0x11a221u, 0x11a226u, 0x11a22bu,
    0x11a240u, 0x11a249u, 0x11a24eu, 0x11a257u, 0x11a25cu, 0x11a264u,
    0x11a268u, 0x11a26eu, 0x11a270u, 0x11a273u, 0x11a276u, 0x11a278u,
    0x11a27bu,
    0x11a286u,
    0x11a294u, 0x11a298u, 0x11a2a0u,
    0x11a2a4u, 0x11a2a8u, 0x11a2acu,
    0x11a2b0u,
    0x11a2b4u, 0x11a2b7u, 0x11a2bcu,
    0x11a2bfu, 0x11a2c3u, 0x11a2cbu,
    0x11a2d3u,
    0x11a2e0u, 0x11a2e3u,
    0x11a2fau, 0x11a2feu,
    0x11a312u, 0x11a314u, 0x11a316u, 0x11a319u, 0x11a31cu, 0x11a31fu,
    0x11a322u,
    0x11a33bu, 0x11a33bu,
    0x11a33du, 0x11a341u, 0x11a34eu,
};
static_assert(sizeof(sites) / sizeof(sites[0]) == unsigned(Access::local_idx_write) + 1u);

template<class State, class Route> struct Adapter : Port<State> {
    Route &route;
    Adapter(State &s, std::uint32_t *c, Trace<State> *t, Route &r) : Port<State>(s, c, t, {}), route(r) {}

    std::uint32_t instruction(Access a, std::uint32_t) const { return sites[unsigned(a)]; }
    std::uint32_t esp_off(std::uint32_t d) const { return this->gp[esp] + d; }
    std::uint32_t eax_val() const { return this->gp[eax]; }
    std::uint32_t edi_val() const { return this->gp[edi]; }
    std::uint32_t xmm0_bits() const { return scalar_bits(this->s.xmm[0]); }

    void alloc_frame(std::uint32_t bytes) { this->gp[esp] = this->flags.minus(this->gp[esp], bytes, 4); }
    void push_ebx_ebp_esi_save_handle() {
        this->push(0x11a16cu, this->gp[ebx]);
        this->push(0x11a16du, this->gp[ebp]);
        this->push(0x11a16eu, this->gp[esi]);
        this->gp[esi] = this->gp[eax];
    }
    std::uint32_t compute_cloth_offset(std::uint32_t mask, std::uint32_t stride) {
        this->gp[esi] = this->flags.logic(this->gp[esi] & mask, 4);
        this->gp[esi] = this->flags.product(this->gp[esi], stride);
        return this->gp[esi];
    }
    std::uint32_t finish_inst_and_load_loyz(std::uint32_t coff, std::uint32_t cdata, std::uint32_t loz, std::uint32_t loy) {
        this->s.xmm[2] = scalar(loz);
        this->s.xmm[1] = scalar(loy);
        this->gp[esi] = this->flags.plus(coff, cdata, 4);
        return this->gp[esi];
    }
    std::uint32_t set_lox_and_tag_off(std::uint32_t lox, std::uint32_t ctag, std::uint32_t mask, std::uint32_t shift) {
        this->s.xmm[0] = scalar(lox);
        this->gp[ecx] = this->flags.logic(ctag & mask, 4);
        this->gp[ecx] = this->flags.shift(this->gp[ecx], shift, 4);
        return this->gp[ecx];
    }
    std::uint32_t compute_obj_off(std::uint32_t obj_h, std::uint32_t mask) {
        this->gp[eax] = this->flags.logic(obj_h & mask, 4);
        this->gp[eax] = this->gp[eax] + this->gp[eax] * 2u;
        return this->gp[eax] * 4u;
    }
    std::uint32_t add_obj_pos_and_push_edi(std::uint32_t obj, std::uint32_t off) {
        this->gp[eax] = this->flags.plus(obj, off, 4);
        this->push(0x11a1c5u, this->gp[edi]);
        return this->gp[eax];
    }
    void accum_dz_sq(std::uint32_t pz_r) {
        this->s.xmm[5] = scalar(pz_r);
        this->s.xmm[2] = _mm_sub_ss(this->s.xmm[2], this->s.xmm[5]);
        this->s.xmm[6] = _mm_mul_ss(this->s.xmm[2], this->s.xmm[2]);
    }
    void accum_dy_prep(std::uint32_t py_r) {
        this->s.xmm[4] = scalar(py_r);
        this->s.xmm[1] = _mm_sub_ss(this->s.xmm[1], this->s.xmm[4]);
        this->s.xmm[2] = this->s.xmm[1];
    }
    bool finish_disp_sq_and_exceeds(std::uint32_t px_r, std::uint32_t thresh) {
        this->s.xmm[3] = scalar(px_r);
        this->s.xmm[2] = _mm_mul_ss(this->s.xmm[2], this->s.xmm[1]);
        this->s.xmm[0] = _mm_sub_ss(this->s.xmm[0], this->s.xmm[3]);
        this->s.xmm[1] = this->s.xmm[0];
        this->s.xmm[6] = _mm_add_ss(this->s.xmm[6], this->s.xmm[2]);
        this->s.xmm[1] = _mm_mul_ss(this->s.xmm[1], this->s.xmm[0]);
        this->s.xmm[6] = _mm_add_ss(this->s.xmm[6], this->s.xmm[1]);
        this->flags.scalar_compare(this->s.xmm[6], scalar(thresh), false);
        return !this->flags.cf && !this->flags.zf;
    }
    bool compute_shift_delta_and_has_verts(std::uint32_t vcnt, std::uint32_t sx, std::uint32_t sy, std::uint32_t sz) {
        this->s.xmm[3] = _mm_sub_ss(this->s.xmm[3], scalar(sx));
        this->s.xmm[4] = _mm_sub_ss(this->s.xmm[4], scalar(sy));
        this->s.xmm[5] = _mm_sub_ss(this->s.xmm[5], scalar(sz));
        this->gp[ecx] = this->flags.logic(this->gp[ecx] ^ this->gp[ecx], 4);
        this->flags.logic(vcnt & vcnt, 4);
        return !this->flags.zf && (this->flags.sf == this->flags.of);
    }
    void init_shift_cursor(std::uint32_t p) { this->gp[eax] = p; }
    void add_dx(std::uint32_t vx) { this->s.xmm[0] = _mm_add_ss(scalar(vx), this->s.xmm[3]); }
    void add_dy(std::uint32_t vy) { this->s.xmm[0] = _mm_add_ss(scalar(vy), this->s.xmm[4]); }
    void add_dz(std::uint32_t vz) { this->s.xmm[0] = _mm_add_ss(scalar(vz), this->s.xmm[5]); }
    std::uint32_t set_edx_prev(std::uint32_t p) { this->gp[edx] = p; return p; }
    bool advance_shift_loop(std::uint32_t lim, std::uint32_t stride) {
        this->gp[ecx] = this->flags.increment(this->gp[ecx], 4, false);
        this->gp[eax] = this->flags.plus(this->gp[eax], stride, 4);
        this->flags.minus(this->gp[ecx], lim, 4);
        return this->flags.sf != this->flags.of;
    }
    void call_object_velocity(std::uint32_t obj_h, std::uint32_t target) {
        this->gp[eax] = obj_h;
        this->push(0x11a289u, 0u);
        this->gp[ecx] = this->gp[esp] + 0x24u;
        this->call_routed(route, 0x11a28fu, 0x11a294u, target);
    }
    void x87_push_f32(std::uint32_t b) {
        this->s.fp.push(ext_f32(b));
        this->s.fp.status &= ~0x200u;
    }
    bool cmp_attach_gt_zero(std::uint16_t acnt) {
        this->flags.minus(acnt, 0u, 2);
        return !this->flags.zf && (this->flags.sf == this->flags.of);
    }
    void x87_mul_f32(std::uint32_t b) { this->s.fp.st(0) = physics_step_detail::mul(this->s.fp.st(0), ext_f32(b)); }
    void x87_addp() {
        this->s.fp.st(1) = physics_step_detail::add(this->s.fp.st(1), this->s.fp.st(0));
        this->s.fp.pop();
    }
    std::uint32_t x87_finish_speed(std::uint32_t vx2) {
        this->s.fp.st(0) = physics_step_detail::mul(this->s.fp.st(0), ext_f32(vx2));
        x87_addp();
        this->s.fp.st(0) = native_tu15_x87::root(this->s.fp.st(0));
        const std::uint32_t out = native_tu15_x87::single_spill(this->s.fp.st(0), this->s.fp.status);
        this->s.fp.pop();
        return out;
    }
    void init_attach_cursor(std::uint32_t p) { this->gp[edi] = p; }
    bool call_get_markers_gt_zero(std::uint32_t max_m, std::uint32_t mname, std::uint32_t obj_h, std::uint32_t target) {
        this->push(0x11a2e6u, max_m);
        this->push(0x11a2e8u, mname);
        this->push(0x11a2e9u, obj_h);
        const std::uint8_t cl = std::uint8_t(this->gp[ecx] & 0xffu);
        const std::uint8_t z = std::uint8_t(this->flags.logic(cl ^ cl, 1));
        this->gp[ecx] = (this->gp[ecx] & ~0xffu) | z;
        this->gp[ebx] = this->gp[esp] + 0x38u;
        this->call_routed(route, 0x11a2f0u, 0x11a2f5u, target);
        const std::uint16_t ax = std::uint16_t(this->gp[eax] & 0xffffu);
        this->flags.logic(ax & ax, 2);
        return !this->flags.zf && (this->flags.sf == this->flags.of);
    }
    std::pair<std::uint32_t, std::uint32_t> compute_marker_and_vert_ptrs(std::uint16_t midx, std::uint16_t vidx, std::uint32_t mbytes, std::uint32_t first_vpos) {
        this->gp[edx] = sext16(midx);
        this->gp[eax] = sext16(vidx);
        this->gp[edx] = this->flags.product(this->gp[edx], mbytes);
        this->gp[ecx] = this->gp[esp] + 0x8cu + this->gp[edx];
        this->gp[edx] = this->gp[eax] + this->gp[eax] * 8u;
        this->gp[eax] = first_vpos + this->gp[edx] * 4u;
        return {this->gp[ecx], this->gp[eax]};
    }
    std::uint32_t compute_pin_word_addr(std::uint16_t vidx, std::uint32_t bitset_base) {
        this->gp[ecx] = sext16(vidx);
        this->gp[edx] = this->flags.right(this->gp[ecx], 5u, 4, true);
        this->gp[eax] = bitset_base + this->gp[edx] * 4u;
        this->gp[ecx] = this->flags.logic(this->gp[ecx] & 0x1fu, 4);
        this->gp[edx] = this->flags.shift(1u, std::uint8_t(this->gp[ecx] & 0xffu), 4);
        return this->gp[eax];
    }
    std::uint32_t or_pin_bit(std::uint32_t pw) { return this->flags.logic(pw | this->gp[edx], 4); }
    std::pair<std::uint32_t, bool> advance_attach_loop(std::uint32_t cur_i, std::uint16_t lim_a, std::uint32_t astride) {
        this->gp[ecx] = sext16(lim_a);
        this->gp[eax] = this->flags.increment(cur_i, 4, false);
        this->gp[edi] = this->flags.plus(this->gp[edi], astride, 4);
        this->flags.minus(this->gp[eax], this->gp[ecx], 4);
        return {this->gp[eax], this->flags.sf != this->flags.of};
    }
    void finish(std::uint32_t bytes) {
        this->gp[edi] = this->pop(0x11a354u);
        this->gp[esi] = this->pop(0x11a355u);
        this->gp[ebp] = this->pop(0x11a356u);
        this->gp[ebx] = this->pop(0x11a357u);
        this->gp[esp] = this->flags.plus(this->gp[esp], bytes, 4);
        this->ret(0x11a35eu, 0u);
        this->publish(0x11a35eu);
    }

    void loaded(Access a, std::uint32_t, std::uint32_t value) {
        using enum Access;
        if (a == tag_instances_read || a == object_data_read || a == obj_pos_z_read ||
            a == vertex_count_loop_read || a == marker_pos_x_read || a == marker_pos_y_read)
            this->gp[edx] = value;
        else if (a == cloth_table_read || a == cloth_obj_read || a == object_ptr_read ||
                 a == vertex_count_shift_read || a == cloth_obj_vel_read || a == local_pos_y_store_read ||
                 a == def_marker_name_read || a == local_idx_read)
            this->gp[eax] = value;
        else if (a == cloth_data_read || a == shift_copy_x_read || a == shift_copy_y_read || a == shift_copy_z_read)
            this->gp[ebx] = value;
        else if (a == cloth_tag_read || a == object_table_read || a == obj_pos_y_read ||
                 a == local_pos_z_store_read || a == cloth_obj_mark_read || a == marker_pos_z_read)
            this->gp[ecx] = value;
        else if (a == cloth_def_read)
            this->gp[ebp] = value;
        else if (a == obj_pos_x_read)
            this->gp[edi] = value;
    }
    void stored(Access, std::uint32_t, std::uint32_t) {}

    void run() {
        Memory<Adapter> memory{*this};
        const auto outcome = logic::cloth_attachment_sync::run(memory, *this);
        this->reached(unsigned(outcome));
    }
};

template<class State, class Reference, class Route>
bool bridge(State &s, Reference reference, Route route) {
    return run_owner(s, 0x11a160u, 0x11a35eu, reference_mode(), verify_mode(), coverage(), summary(), reference,
        [&](State &v, std::uint32_t *c, Trace<State> *t) { return Adapter<State, Route>(v, c, t, route); });
}
} // namespace halo2::native_cloth_attachment_sync_detail
