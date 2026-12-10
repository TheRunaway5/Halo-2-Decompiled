#pragma once
// Boundary adapter for cloth spring constraint relaxation step, 119E70
// (native_tu15_cloth_relax_constraints_systems.hpp).
// ABI: [ESP+4] = cloth_handle -> RET 4.
// HALO2_REFERENCE_CLOTH_RELAX_CONSTRAINTS=1 restores the translated body.
// HALO2_VERIFY_CLOTH_RELAX_CONSTRAINTS=1 records the native run and replays
// the unmodified translated body against it.
#include "physics/native_tu15_cloth_relax_constraints_systems.hpp"
#include "gameplay/native_tu15_small_queries_common.hpp"
#include <bit>
#include <cmath>
#include <tuple>
#include <utility>
#include <xmmintrin.h>

namespace halo2::native_cloth_relax_constraints_detail {
using native_object_tick_detail::Trace;
using namespace native_object_tick_detail::boundary;
using native_small_queries_detail::flag;
using native_small_queries_detail::VerifySummary;
using native_small_queries_detail::run_owner;
namespace logic = halo2::native_cloth_relax_constraints;
using Access = logic::cloth_relax_constraints::Access;
using Outcome = logic::cloth_relax_constraints::Outcome;

inline bool reference_mode() { static const bool v = flag("HALO2_REFERENCE_CLOTH_RELAX_CONSTRAINTS"); return v; }
inline bool verify_mode() { static const bool v = flag("HALO2_VERIFY_CLOTH_RELAX_CONSTRAINTS"); return v; }
enum Branch : unsigned {
    empty_links,
    relaxed_no_reset,
    relaxed_with_reset,
    branch_count,
};
static_assert(unsigned(Outcome::relaxed_with_reset) + 1u == Branch::branch_count);
inline std::atomic<std::uint64_t> &coverage() { static std::atomic<std::uint64_t> v{0}; return v; }
inline VerifySummary &summary() { static VerifySummary v{"Cloth relax constraints"}; return v; }

inline __m128 scalar(std::uint32_t bits) { return _mm_set_ss(std::bit_cast<float>(bits)); }
inline std::uint32_t scalar_bits(__m128 v) { return std::bit_cast<std::uint32_t>(_mm_cvtss_f32(v)); }
inline long double ext_f32(std::uint32_t bits) { return physics_step_detail::ext(std::bit_cast<float>(bits)); }
inline std::uint32_t sext16(std::uint16_t v) { return std::uint32_t(std::int32_t(std::bit_cast<std::int16_t>(v))); }

inline constexpr std::uint32_t sites[]{
    0x119e73u, 0x119e78u, 0x119e7fu, 0x119e83u, 0x119e97u, 0x119ea6u, 0x119eacu,
    0x119eb5u, 0x119eb9u, 0x119ebeu, 0x119ed5u, 0x119eecu, 0x119ef4u,
    0x119f02u, 0x119f05u, 0x119f0fu,
    0x119f13u, 0x119f16u,
    0x119f1au, 0x119f25u, 0x119f29u,
    0x119f31u, 0x119f37u, 0x119f3cu, 0x119f42u, 0x119f47u, 0x119f4du,
    0x119f72u, 0x119f78u, 0x119f7cu, 0x119f8cu, 0x119f90u,
    0x119fa2u, 0x119fa6u, 0x119fd2u, 0x119fe5u, 0x119ff5u,
    0x11a009u, 0x11a00eu, 0x11a019u,
    0x11a022u, 0x11a026u, 0x11a02fu,
    0x11a034u, 0x11a047u,
    0x11a054u, 0x11a063u, 0x11a068u,
    0x11a06du, 0x11a080u,
    0x11a089u, 0x11a08du, 0x11a095u,
    0x11a09eu, 0x11a0a6u, 0x11a0abu,
    0x11a0b0u, 0x11a0c3u,
    0x11a0d8u, 0x11a0dcu, 0x11a0e1u,
    0x11a0e6u, 0x11a0ecu,
    0x11a0fau,
    0x11a104u, 0x11a104u,
    0x11a108u, 0x11a10cu, 0x11a110u, 0x11a114u,
    0x11a11du, 0x11a121u,
    0x11a12bu, 0x11a12fu,
    0x11a13au, 0x11a141u,
};
static_assert(sizeof(sites) / sizeof(sites[0]) == unsigned(Access::local_outer_write) + 1u);

template<class State, class SyncCloth, class ResetCloth> struct Adapter : Port<State> {
    SyncCloth &sync_cloth;
    ResetCloth &reset_cloth;
    Adapter(State &s, std::uint32_t *c, Trace<State> *t, SyncCloth &sc, ResetCloth &rc)
        : Port<State>(s, c, t, {}), sync_cloth(sc), reset_cloth(rc) {}

    std::uint32_t instruction(Access a, std::uint32_t) const { return sites[unsigned(a)]; }
    std::uint32_t esp_off(std::uint32_t d) const { return this->gp[esp] + d; }
    std::uint32_t ecx_val() const { return this->gp[ecx]; }
    std::uint32_t esi_val() const { return this->gp[esi]; }
    std::uint32_t xmm0_bits() const { return scalar_bits(this->s.xmm[0]); }
    std::uint32_t xmm1_bits() const { return scalar_bits(this->s.xmm[1]); }
    std::uint32_t xmm5_bits() const { return scalar_bits(this->s.xmm[5]); }

    void alloc_frame(std::uint32_t bytes) { this->gp[esp] = this->flags.minus(this->gp[esp], bytes, 4); }
    void push_ebx() { this->push(0x119e7eu, this->gp[ebx]); }
    void push_ebp() { this->push(0x119e82u, this->gp[ebp]); }
    void push_esi_edi() {
        this->push(0x119e87u, this->gp[esi]);
        this->push(0x119e88u, this->gp[edi]);
    }
    std::uint32_t compute_cloth_offset(std::uint32_t ch, std::uint32_t mask, std::uint32_t stride) {
        this->gp[edi] = this->flags.logic(ch & mask, 4);
        this->gp[edi] = this->flags.product(this->gp[edi], stride);
        return this->gp[edi];
    }
    std::uint32_t finish_inst_and_tag_off(std::uint32_t coff, std::uint32_t cdata, std::uint32_t ctag, std::uint32_t mask, std::uint32_t shift) {
        this->gp[edi] = this->flags.plus(coff, cdata, 4);
        this->gp[ecx] = this->flags.logic(ctag & mask, 4);
        this->gp[ecx] = this->flags.shift(this->gp[ecx], shift, 4);
        return this->gp[edi];
    }
    void set_eax_handle(std::uint32_t ch) { this->gp[eax] = ch; }
    void call_sync_entry() { this->call(0x119eb0u, 0x119eb5u, 0x11a160u, sync_cloth); }
    std::tuple<std::uint32_t, bool, std::uint32_t> compute_clamped_iters(std::uint16_t base_it, std::uint32_t spd, std::uint32_t sp_sc, std::uint32_t lo, std::uint32_t hi) {
        this->gp[eax] = sext16(base_it);
        this->s.xmm[1] = _mm_mul_ss(scalar(spd), scalar(sp_sc));
        this->s.xmm[0] = _mm_cvtsi32_ss(this->s.xmm[0], std::int32_t(this->gp[eax]));
        this->s.xmm[0] = _mm_add_ss(this->s.xmm[0], this->s.xmm[1]);
        this->gp[ebx] = std::uint32_t(_mm_cvttss_si32(this->s.xmm[0]));
        const std::uint32_t raw = this->gp[ebx];
        this->flags.minus(this->gp[ebx], lo, 4);
        if (this->flags.sf != this->flags.of) {
            this->gp[ebx] = lo;
            return {raw, true, lo};
        }
        this->flags.minus(this->gp[ebx], hi, 4);
        if (!this->flags.zf && (this->flags.sf == this->flags.of)) {
            this->gp[ebx] = hi;
            return {raw, true, hi};
        }
        return {raw, false, raw};
    }
    void zero_eax() { this->gp[eax] = this->flags.logic(this->gp[eax] ^ this->gp[eax], 4); }
    bool zero_eax_and_cmp_iters_gt_zero() {
        zero_eax();
        this->flags.minus(this->gp[ebx], this->gp[eax], 4);
        return !this->flags.zf && (this->flags.sf == this->flags.of);
    }
    bool cmp_lcnt_gt_zero(std::uint32_t lcnt) {
        this->flags.minus(lcnt, this->gp[eax], 4);
        return !this->flags.zf && (this->flags.sf == this->flags.of);
    }
    std::uint32_t add_lbase_loff(std::uint32_t lbase, std::uint32_t loff) {
        this->gp[eax] = this->flags.plus(lbase, loff, 4);
        return this->gp[eax];
    }
    std::uint32_t compute_v0_ptr(std::uint16_t v0, std::uint32_t first_vpos) {
        this->gp[ecx] = sext16(v0);
        this->gp[ecx] = this->gp[ecx] + this->gp[ecx] * 8u;
        this->gp[edx] = first_vpos + this->gp[ecx] * 4u;
        return this->gp[edx];
    }
    std::uint32_t compute_v1_off(std::uint16_t v1, std::uint32_t rest_b) {
        this->gp[ecx] = sext16(v1);
        this->s.xmm[0] = scalar(rest_b);
        this->gp[ecx] = this->gp[ecx] + this->gp[ecx] * 8u;
        return this->gp[ecx] * 4u;
    }
    void compute_delta_and_dsq(std::uint32_t v1y, std::uint32_t v0y, std::uint32_t v1z, std::uint32_t v0z,
                               std::uint32_t v1x, std::uint32_t v0x, std::uint32_t v1_ptr) {
        this->s.xmm[6] = _mm_sub_ss(scalar(v1y), scalar(v0y));
        this->s.xmm[4] = _mm_sub_ss(scalar(v1z), scalar(v0z));
        this->s.xmm[3] = _mm_sub_ss(scalar(v1x), scalar(v0x));
        this->gp[esi] = v1_ptr;
        this->s.xmm[1] = _mm_mul_ss(this->s.xmm[4], this->s.xmm[4]);
        this->s.xmm[2] = _mm_mul_ss(this->s.xmm[6], this->s.xmm[6]);
        this->s.xmm[1] = _mm_add_ss(this->s.xmm[1], this->s.xmm[2]);
        this->s.xmm[2] = _mm_mul_ss(this->s.xmm[3], this->s.xmm[3]);
        this->s.xmm[1] = _mm_add_ss(this->s.xmm[1], this->s.xmm[2]);
    }
    std::uint32_t fast_sqrt_bits(std::uint32_t dsq_bits, std::uint32_t eps_b, std::uint32_t magic) {
        this->s.xmm[1] = scalar(eps_b);
        this->gp[ecx] = this->flags.right(dsq_bits, 1u, 4, true);
        this->gp[ecx] = this->flags.plus(this->gp[ecx], magic, 4);
        return this->gp[ecx];
    }
    void clamp_approx_and_sq_rest(std::uint32_t approx_r) {
        this->s.xmm[5] = scalar(approx_r);
        this->flags.scalar_compare(this->s.xmm[1], this->s.xmm[5], false);
        this->s.xmm[0] = _mm_mul_ss(this->s.xmm[0], this->s.xmm[0]);
        if (!this->flags.cf && !this->flags.zf) {
            this->s.xmm[5] = this->s.xmm[1];
        }
    }
    std::uint32_t prep_dir_and_v0_pin(std::uint16_t v0_p, std::uint32_t one_b, std::uint32_t bitset_base) {
        this->gp[ebx] = sext16(v0_p);
        this->s.xmm[1] = _mm_div_ss(scalar(one_b), this->s.xmm[5]);
        this->s.xmm[2] = _mm_mul_ss(this->s.xmm[1], this->s.xmm[3]);
        this->gp[ecx] = this->gp[ebx];
        this->s.xmm[3] = this->s.xmm[1];
        this->s.xmm[4] = _mm_mul_ss(this->s.xmm[4], this->s.xmm[1]);
        this->gp[ecx] = this->flags.logic(this->gp[ecx] & 0x1fu, 4);
        this->gp[ebp] = this->flags.shift(1u, std::uint8_t(this->gp[ecx] & 0xffu), 4);
        this->s.xmm[1] = this->s.xmm[5];
        this->gp[ebx] = this->flags.right(this->gp[ebx], 5u, 4, true);
        return bitset_base + this->gp[ebx] * 4u;
    }
    bool test_v0_free(std::uint32_t pw) {
        this->flags.logic(pw & this->gp[ebp], 4);
        return this->flags.zf;
    }
    void compute_scale_pre(std::uint32_t half_b) {
        this->s.xmm[1] = _mm_mul_ss(this->s.xmm[1], this->s.xmm[5]);
        this->s.xmm[1] = _mm_add_ss(this->s.xmm[1], this->s.xmm[0]);
        this->s.xmm[0] = _mm_div_ss(this->s.xmm[0], this->s.xmm[1]);
        this->s.xmm[0] = _mm_sub_ss(this->s.xmm[0], scalar(half_b));
        this->s.xmm[0] = _mm_mul_ss(this->s.xmm[0], this->s.xmm[5]);
        this->s.xmm[3] = _mm_mul_ss(this->s.xmm[3], this->s.xmm[6]);
    }
    void scale_corr_vec() {
        this->s.xmm[2] = _mm_mul_ss(this->s.xmm[2], this->s.xmm[0]);
        this->s.xmm[3] = _mm_mul_ss(this->s.xmm[3], this->s.xmm[0]);
        this->s.xmm[4] = _mm_mul_ss(this->s.xmm[4], this->s.xmm[0]);
    }
    void sub_v0_xy(std::uint32_t p0y, std::uint32_t p0x) {
        this->s.xmm[1] = scalar(p0y);
        this->s.xmm[0] = scalar(p0x);
        this->s.xmm[5] = this->s.xmm[3];
        this->s.xmm[1] = _mm_sub_ss(this->s.xmm[1], this->s.xmm[5]);
    }
    void sub_v0_x_finish(std::uint32_t p0z) {
        this->s.xmm[5] = scalar(p0z);
        this->s.xmm[0] = _mm_sub_ss(this->s.xmm[0], this->s.xmm[2]);
    }
    void sub_v0_z() { this->s.xmm[5] = _mm_sub_ss(this->s.xmm[5], this->s.xmm[4]); }
    std::uint32_t prep_pin_addr_ebx(std::uint16_t v, std::uint32_t bitset_base) {
        this->gp[ebx] = sext16(v);
        this->gp[ecx] = this->flags.logic(this->gp[ebx] & 0x1fu, 4);
        this->gp[ebp] = this->flags.shift(1u, std::uint8_t(this->gp[ecx] & 0xffu), 4);
        this->gp[ebx] = this->flags.right(this->gp[ebx], 5u, 4, true);
        return bitset_base + this->gp[ebx] * 4u;
    }
    bool test_pinned_ebp(std::uint32_t pw) {
        this->flags.logic(pw & this->gp[ebp], 4);
        return !this->flags.zf;
    }
    void sub_v0_second_x() { this->s.xmm[0] = _mm_sub_ss(this->s.xmm[0], this->s.xmm[2]); }
    void sub_v0_second_yz() {
        this->s.xmm[0] = this->s.xmm[3];
        this->s.xmm[1] = _mm_sub_ss(this->s.xmm[1], this->s.xmm[0]);
        this->s.xmm[5] = _mm_sub_ss(this->s.xmm[5], this->s.xmm[4]);
    }
    std::uint32_t prep_pin_addr_edx(std::uint16_t v, std::uint32_t bitset_base) {
        this->gp[edx] = sext16(v);
        this->gp[ecx] = this->flags.logic(this->gp[edx] & 0x1fu, 4);
        this->gp[ebx] = this->flags.shift(1u, std::uint8_t(this->gp[ecx] & 0xffu), 4);
        this->gp[edx] = this->flags.right(this->gp[edx], 5u, 4, true);
        return bitset_base + this->gp[edx] * 4u;
    }
    bool test_free_ebx(std::uint32_t pw) {
        this->flags.logic(pw & this->gp[ebx], 4);
        return this->flags.zf;
    }
    void add_v1_xz(std::uint32_t p1x, std::uint32_t p1y, std::uint32_t p1z) {
        this->s.xmm[0] = scalar(p1x);
        this->s.xmm[1] = scalar(p1y);
        this->s.xmm[5] = _mm_add_ss(this->s.xmm[4], scalar(p1z));
        this->s.xmm[0] = _mm_add_ss(this->s.xmm[0], this->s.xmm[2]);
    }
    void add_v1_y() { this->s.xmm[1] = _mm_add_ss(this->s.xmm[1], this->s.xmm[3]); }
    std::uint32_t prep_pin_addr_eax(std::uint16_t v, std::uint32_t bitset_base) {
        this->gp[eax] = sext16(v);
        this->gp[ecx] = this->flags.logic(this->gp[eax] & 0x1fu, 4);
        this->gp[edx] = this->flags.shift(1u, std::uint8_t(this->gp[ecx] & 0xffu), 4);
        this->gp[eax] = this->flags.right(this->gp[eax], 5u, 4, true);
        return bitset_base + this->gp[eax] * 4u;
    }
    bool test_pinned_edx(std::uint32_t pw) {
        this->flags.logic(pw & this->gp[edx], 4);
        return !this->flags.zf;
    }
    void add_v1_second() {
        this->s.xmm[0] = _mm_add_ss(this->s.xmm[0], this->s.xmm[2]);
        this->s.xmm[1] = _mm_add_ss(this->s.xmm[1], this->s.xmm[3]);
        this->s.xmm[5] = _mm_add_ss(this->s.xmm[5], this->s.xmm[4]);
    }
    bool x87_abs_scale_gt_limit(std::uint32_t sc_b, std::uint32_t lim_b) {
        this->s.fp.push(ext_f32(sc_b));
        this->s.fp.status &= ~0x200u;
        this->s.fp.st(0) = std::fabs(this->s.fp.st(0));
        this->s.fp.status &= ~0x200u;
        this->s.fp.push(ext_f32(lim_b));
        this->s.fp.status &= ~0x200u;
        std::swap(this->s.fp.st(0), this->s.fp.st(1));
        this->s.fp.status &= ~0x200u;
        this->s.flags = this->flags;
        this->s.compare_and_pop(this->s.fp.st(1));
        this->flags = this->s.flags;
        this->s.fp.status &= ~0x200u;
        this->s.fp.pop();
        return !this->flags.cf && !this->flags.zf;
    }
    void call_reset(std::uint32_t ch_r) {
        this->push(0x11a0feu, ch_r);
        this->call(0x11a0ffu, 0x11a104u, 0x11ab10u, reset_cloth);
    }
    std::uint32_t dec32(std::uint32_t v) { return this->flags.increment(v, 4, true); }
    std::tuple<std::uint32_t, std::uint32_t, bool> advance_link_loop(std::uint32_t li, std::uint32_t lo, std::uint32_t lim, std::uint32_t lstride) {
        this->gp[eax] = this->flags.increment(li, 4, false);
        this->gp[edx] = this->flags.plus(lo, lstride, 4);
        this->flags.minus(this->gp[eax], lim, 4);
        return {this->gp[eax], this->gp[edx], this->flags.sf != this->flags.of};
    }
    void call_sync_iter() {
        this->gp[eax] = this->gp[ebp];
        this->call(0x11a135u, 0x11a13au, 0x11a160u, sync_cloth);
    }
    std::pair<std::uint32_t, bool> advance_outer_loop(std::uint32_t oi) {
        this->gp[eax] = this->flags.increment(oi, 4, false);
        this->flags.minus(this->gp[eax], this->gp[ebx], 4);
        return {this->gp[eax], this->flags.sf != this->flags.of};
    }
    void finish(std::uint32_t bytes, std::uint32_t ret_pop) {
        this->gp[edi] = this->pop(0x11a14bu);
        this->gp[esi] = this->pop(0x11a14cu);
        this->gp[ebp] = this->pop(0x11a14du);
        this->gp[ebx] = this->pop(0x11a14eu);
        this->gp[esp] = this->flags.plus(this->gp[esp], bytes, 4);
        this->ret(0x11a152u, ret_pop);
        this->publish(0x11a152u);
    }

    void loaded(Access a, std::uint32_t, std::uint32_t value) {
        using enum Access;
        if (a == cloth_table_read || a == links_ptr_read || a == arg_cloth_handle_reset_read ||
            a == local_link_idx_reload_read || a == local_outer_reload_read)
            this->gp[eax] = value;
        else if (a == tag_instances_read || a == local_link_off_reload_read)
            this->gp[edx] = value;
        else if (a == cloth_data_read || a == local_iters_reload_read)
            this->gp[ebx] = value;
        else if (a == arg_cloth_handle_read || a == arg_cloth_handle_sync_read)
            this->gp[ebp] = value;
        else if (a == cloth_tag_read || a == local_dsq_read || a == link_count_loop_read)
            this->gp[ecx] = value;
        else if (a == cloth_def_read || a == local_cdef_reload_read)
            this->gp[esi] = value;
    }
    void stored(Access, std::uint32_t, std::uint32_t) {}

    void run() {
        Memory<Adapter> memory{*this};
        const auto outcome = logic::cloth_relax_constraints::run(memory, *this);
        this->reached(unsigned(outcome));
    }
};

template<class State, class Reference, class SyncCloth, class ResetCloth>
bool bridge(State &s, Reference reference, SyncCloth sync_cloth, ResetCloth reset_cloth) {
    return run_owner(s, 0x119e70u, 0x11a152u, reference_mode(), verify_mode(), coverage(), summary(), reference,
        [&](State &v, std::uint32_t *c, Trace<State> *t) { return Adapter<State, SyncCloth, ResetCloth>(v, c, t, sync_cloth, reset_cloth); });
}
} // namespace halo2::native_cloth_relax_constraints_detail
