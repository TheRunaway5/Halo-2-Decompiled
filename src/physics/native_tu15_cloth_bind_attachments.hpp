#pragma once
// Boundary adapter for cloth attachment marker sorter and binder, 119880
// (native_tu15_cloth_bind_attachments_systems.hpp).
// ABI: EAX = cloth_handle -> AL = (attachment_count > 0), RET 0.
// HALO2_REFERENCE_CLOTH_BIND_ATTACHMENTS=1 restores the translated body.
// HALO2_VERIFY_CLOTH_BIND_ATTACHMENTS=1 records the native run and replays
// the unmodified translated body against it.
#include "physics/native_tu15_cloth_bind_attachments_systems.hpp"
#include "gameplay/native_tu15_small_queries_common.hpp"
#include "gameplay/native_tu15_x87_helpers.hpp"
#include <bit>
#include <cstring>
#include <utility>
#include <xmmintrin.h>

namespace halo2::native_cloth_bind_attachments_detail {
using native_object_tick_detail::Trace;
using namespace native_object_tick_detail::boundary;
using native_small_queries_detail::flag;
using native_small_queries_detail::VerifySummary;
using native_small_queries_detail::run_owner;
namespace logic = halo2::native_cloth_bind_attachments;
using Access = logic::cloth_bind_attachments::Access;
using Outcome = logic::cloth_bind_attachments::Outcome;

inline bool reference_mode() { static const bool v = flag("HALO2_REFERENCE_CLOTH_BIND_ATTACHMENTS"); return v; }
inline bool verify_mode() { static const bool v = flag("HALO2_VERIFY_CLOTH_BIND_ATTACHMENTS"); return v; }
enum Branch : unsigned {
    no_attachments,
    single_attachment,
    two_attachments_sorted,
    three_plus_attachments_interior,
    branch_count,
};
static_assert(unsigned(Outcome::three_plus_attachments_interior) + 1u == Branch::branch_count);
inline std::atomic<std::uint64_t> &coverage() { static std::atomic<std::uint64_t> v{0}; return v; }
inline VerifySummary &summary() { static VerifySummary v{"Cloth bind attachments"}; return v; }

inline __m128 scalar(std::uint32_t bits) { return _mm_set_ss(std::bit_cast<float>(bits)); }
inline std::uint32_t scalar_bits(__m128 v) { return std::bit_cast<std::uint32_t>(_mm_cvtss_f32(v)); }
inline long double ext_f32(std::uint32_t bits) { return physics_step_detail::ext(std::bit_cast<float>(bits)); }
inline std::uint32_t sext16(std::uint16_t v) { return std::uint32_t(std::int32_t(std::bit_cast<std::int16_t>(v))); }

inline constexpr std::uint32_t sites[]{
    0x11988cu, 0x119896u, 0x11989bu, 0x1198acu, 0x1198b9u, 0x1198bdu,
    0x1198c2u, 0x1198c6u, 0x1198cau,
    0x1198dau, 0x1198deu,
    0x1198e2u, 0x1198eau, 0x1198f2u, 0x1198fau,
    0x119907u, 0x11990eu,
    0x119934u, 0x119938u, 0x119943u,
    0x119950u,
    0x11995du, 0x119967u,
    0x119970u, 0x119974u, 0x119978u, 0x11997cu,
    0x1199a6u, 0x1199aau, 0x1199acu,
    0x1199b0u, 0x1199b2u, 0x1199b6u, 0x1199bau,
    0x1199beu, 0x1199beu,
    0x1199c3u,
    0x1199d2u,
    0x1199d6u, 0x1199d6u,
    0x1199dbu, 0x1199e3u,
    0x1199e7u, 0x1199f6u,
    0x119a00u,
    0x119a10u,
    0x119a27u, 0x119a2du,
    0x119a3fu,
    0x119a49u,
    0x119a55u, 0x119a59u,
    0x119a63u, 0x119a6au,
    0x119a76u, 0x119a7au,
    0x119a81u, 0x119a8au,
    0x119a8eu,
    0x119a93u, 0x119a97u,
    0x119a9au, 0x119aa4u,
    0x119aacu,
};
static_assert(sizeof(sites) / sizeof(sites[0]) == unsigned(Access::final_count_read) + 1u);

template<class State, class Route> struct Adapter : Port<State> {
    Route &route;
    Adapter(State &s, std::uint32_t *c, Trace<State> *t, Route &r) : Port<State>(s, c, t, {}), route(r) {}

    std::uint32_t instruction(Access a, std::uint32_t) const { return sites[unsigned(a)]; }
    std::uint32_t esp_off(std::uint32_t d) const { return this->gp[esp] + d; }
    std::uint32_t eax_val() const { return this->gp[eax]; }
    std::uint32_t edx_val() const { return this->gp[edx]; }
    std::uint32_t ebx_val() const { return this->gp[ebx]; }
    std::uint32_t xmm0_bits() const { return scalar_bits(this->s.xmm[0]); }

    void prologue(std::uint32_t bytes) {
        this->push(0x119880u, this->gp[ebp]);
        this->gp[ebp] = this->gp[esp];
        this->gp[esp] = this->flags.logic(this->gp[esp] & 0xfffffff8u, 4);
        this->gp[esp] = this->flags.minus(this->gp[esp], bytes, 4);
    }
    void push_ebx_esi_save_handle() {
        this->push(0x119892u, this->gp[ebx]);
        this->push(0x119893u, this->gp[esi]);
        this->gp[esi] = this->gp[eax];
    }
    std::uint32_t compute_inst_ptr(std::uint32_t cdata, std::uint32_t mask, std::uint32_t stride) {
        this->gp[esi] = this->flags.logic(this->gp[esi] & mask, 4);
        this->gp[esi] = this->flags.product(this->gp[esi], stride);
        this->gp[esi] = this->flags.plus(this->gp[esi], cdata, 4);
        return this->gp[esi];
    }
    std::uint32_t push_edi_and_tag_off(std::uint32_t ctag, std::uint32_t mask, std::uint32_t shift) {
        this->gp[ecx] = this->flags.logic(ctag & mask, 4);
        this->push(0x1198b5u, this->gp[edi]);
        this->gp[ecx] = this->flags.shift(this->gp[ecx], shift, 4);
        return this->gp[ecx];
    }
    void zero_eax() { this->gp[eax] = this->flags.logic(this->gp[eax] ^ this->gp[eax], 4); }
    std::uint32_t zero_eax_val() { zero_eax(); return 0u; }
    void push_marker_args(std::uint32_t max_m, std::uint32_t mname, std::uint32_t obj_h) {
        this->push(0x1198cdu, max_m);
        this->push(0x1198cfu, mname);
        this->push(0x1198d0u, obj_h);
        const std::uint8_t cl = std::uint8_t(this->gp[ecx] & 0xffu);
        const std::uint8_t z = std::uint8_t(this->flags.logic(cl ^ cl, 1));
        this->gp[ecx] = (this->gp[ecx] & ~0xffu) | z;
        this->gp[ebx] = this->gp[esp] + 0xbcu;
    }
    std::uint16_t call_get_markers(std::uint32_t target) {
        this->call_routed(route, 0x119902u, 0x119907u, target);
        return std::uint16_t(this->gp[eax] & 0xffffu);
    }
    bool select_sort_axis_and_test_count(std::uint8_t dflags, std::uint8_t flag_bit, std::uint16_t cnt) {
        this->gp[edx] = 2u;
        this->flags.logic(flag_bit & dflags, 1);
        if (!this->flags.zf) {
            this->gp[edx] = this->flags.logic(this->gp[edx] ^ this->gp[edx], 4);
        }
        this->flags.logic(cnt & cnt, 2);
        return !this->flags.zf && (this->flags.sf == this->flags.of);
    }
    void init_sort_outer() {
        this->gp[ecx] = 1u;
        this->gp[eax] = this->gp[esp] + 0x28u;
        this->gp[edx] = this->gp[esp] + 0x110u + this->gp[edx] * 4u;
    }
    void set_ebx_markers() { this->gp[ebx] = this->gp[esp] + 0xb0u; }
    bool has_inner_sort(std::uint16_t cnt) {
        this->gp[eax] = sext16(cnt);
        this->flags.minus(this->gp[ecx], this->gp[eax], 4);
        this->gp[edx] = this->gp[ecx];
        return this->flags.sf != this->flags.of;
    }
    std::uint32_t init_inner_sort(std::uint32_t ki_p, std::uint32_t mbytes) {
        this->gp[edi] = this->flags.plus(ki_p, mbytes, 4);
        this->gp[eax] = this->gp[ebx] + mbytes;
        return this->gp[edi];
    }
    bool is_gt_float(std::uint32_t vi, std::uint32_t vj) {
        this->s.xmm[0] = scalar(vi);
        this->flags.scalar_compare(this->s.xmm[0], scalar(vj), false);
        return !this->flags.cf && !this->flags.zf;
    }
    void rep_movsd_at(std::uint32_t pc, std::uint32_t cnt) {
        const std::uint32_t delta = (this->s.other_flags & 1024u) ? 0xfffffffcu : 4u;
        this->gp[ecx] = cnt;
        while (this->gp[ecx]) {
            const std::uint32_t val = this->read(pc, this->gp[esi], 4);
            this->store(pc, this->gp[edi], 4, val);
            this->gp[esi] += delta;
            this->gp[edi] += delta;
            --this->gp[ecx];
        }
    }
    void swap_marker_transforms(std::uint32_t dwords) {
        this->gp[esi] = this->gp[ebx];
        this->gp[edi] = this->gp[esp] + 0x40u;
        rep_movsd_at(0x11998cu, dwords);
        this->gp[esi] = this->gp[eax];
        this->gp[edi] = this->gp[ebx];
        rep_movsd_at(0x119997u, dwords);
        this->gp[esi] = this->gp[esp] + 0x40u;
        this->gp[edi] = this->gp[eax];
        rep_movsd_at(0x1199a4u, dwords);
    }
    std::uint32_t plus32(std::uint32_t a, std::uint32_t b) { return this->flags.plus(a, b, 4); }
    bool advance_inner_sort(std::uint16_t cnt, std::uint32_t mbytes) {
        this->gp[edi] = sext16(cnt);
        this->gp[edx] = this->flags.increment(this->gp[edx], 4, false);
        this->gp[eax] = this->flags.plus(this->gp[eax], mbytes, 4);
        this->flags.minus(this->gp[edx], this->gp[edi], 4);
        return this->flags.sf != this->flags.of;
    }
    std::uint32_t advance_outer_idx_ptr(std::uint32_t ip) {
        this->gp[eax] = this->flags.plus(ip, 4u, 4);
        this->gp[ecx] = this->flags.increment(this->gp[ecx], 4, false);
        return this->gp[eax];
    }
    std::pair<std::uint32_t, bool> advance_outer_sort(std::uint16_t cnt, std::uint32_t mbytes) {
        this->gp[eax] = sext16(cnt);
        this->gp[edx] = this->gp[ecx] - 1u;
        this->gp[ebx] = this->flags.plus(this->gp[ebx], mbytes, 4);
        this->flags.minus(this->gp[edx], this->gp[eax], 4);
        return {this->gp[ecx], this->flags.sf != this->flags.of};
    }
    bool test_bind_count_gt_zero(std::uint16_t cnt) {
        this->gp[eax] = (this->gp[eax] & ~0xffffu) | cnt;
        this->flags.logic(cnt & cnt, 2);
        return !this->flags.zf && (this->flags.sf == this->flags.of);
    }
    bool compute_grid_step(std::uint16_t gh, std::uint16_t cnt) {
        this->gp[ecx] = sext16(gh);
        this->gp[eax] = sext16(cnt);
        this->gp[ebx] = this->flags.logic(this->gp[ebx] ^ this->gp[ebx], 4);
        this->flags.logic(this->gp[eax] & this->gp[eax], 4);
        this->s.xmm[0] = _mm_cvtsi32_ss(this->s.xmm[0], std::int32_t(this->gp[ecx]));
        this->s.xmm[1] = _mm_cvtsi32_ss(this->s.xmm[1], std::int32_t(this->gp[eax]));
        this->s.xmm[0] = _mm_div_ss(this->s.xmm[0], this->s.xmm[1]);
        return !this->flags.zf && (this->flags.sf == this->flags.of);
    }
    std::uint32_t compute_attach_ptr(std::uint32_t base_attach) {
        this->flags.logic(this->gp[ebx] & this->gp[ebx], 4);
        this->gp[edx] = 0x918u + this->gp[ebx] + this->gp[ebx] * 2u;
        this->gp[ecx] = base_attach + this->gp[ebx] * 6u;
        return this->gp[ecx];
    }
    bool is_k_zero() const { return this->flags.zf; }
    bool is_k_last(std::uint16_t cnt) {
        this->gp[eax] = sext16(cnt);
        this->gp[eax] = this->flags.increment(this->gp[eax], 4, true);
        this->flags.minus(this->gp[ebx], this->gp[eax], 4);
        return this->flags.zf;
    }
    std::uint32_t compute_last_vert(std::uint16_t gh, std::uint16_t gw) {
        this->gp[eax] = sext16(gh);
        this->gp[edx] = sext16(gw);
        this->gp[eax] = this->flags.increment(this->gp[eax], 4, true);
        this->gp[eax] = this->flags.product(this->gp[eax], this->gp[edx]);
        return this->gp[eax];
    }
    void fild_and_alloc_double(std::uint32_t k_val) {
        this->s.fp.push(static_cast<long double>(std::bit_cast<std::int32_t>(k_val)));
        this->s.fp.status &= ~0x200u;
        this->gp[esp] = this->flags.minus(this->gp[esp], 8u, 4);
    }
    void fmul_spill_and_call_round(std::uint32_t step_b, std::uint32_t target) {
        this->s.fp.st(0) = physics_step_detail::mul(this->s.fp.st(0), ext_f32(step_b));
        const std::uint64_t dbits = native_tu15_x87::double_spill(this->s.fp.st(0), this->s.fp.status);
        this->s.fp.pop();
        __m128 tmp = _mm_setzero_ps();
        std::memcpy(&tmp, &dbits, 8);
        this->store_half(0x119a6eu, this->gp[esp], tmp, 0);
        this->call_routed(route, 0x119a71u, 0x119a76u, target);
    }
    std::uint32_t sext16_eax(std::uint16_t v) {
        this->gp[eax] = sext16(v);
        return this->gp[eax];
    }
    void pop_double_arg() { this->gp[esp] = this->flags.plus(this->gp[esp], 8u, 4); }
    std::uint32_t fimul_and_ftol2(std::uint32_t gw_r, std::uint32_t target) {
        std::uint16_t status{};
        this->s.fp.st(0) = native_tu15_x87::integer_multiply(this->s.fp.st(0), std::bit_cast<std::int32_t>(gw_r), status);
        this->s.fp.status = std::uint16_t((this->s.fp.status & ~0x200u) | (status & 0x23fu));
        this->call_routed(route, 0x119a85u, 0x119a8au, target);
        return this->gp[eax];
    }
    std::pair<std::uint32_t, bool> advance_bind_loop(std::uint16_t cnt) {
        this->gp[eax] = sext16(cnt);
        this->gp[ebx] = this->flags.increment(this->gp[ebx], 4, false);
        this->flags.minus(this->gp[ebx], this->gp[eax], 4);
        return {this->gp[ebx], this->flags.sf != this->flags.of};
    }
    void finish(std::uint16_t final_cnt) {
        this->flags.minus(final_cnt, std::uint16_t(this->gp[eax] & 0xffffu), 2);
        this->gp[edi] = this->pop(0x119ab3u);
        this->gp[esi] = this->pop(0x119ab4u);
        const std::uint8_t gt = (!this->flags.zf && (this->flags.sf == this->flags.of)) ? 1u : 0u;
        this->gp[eax] = (this->gp[eax] & ~0xffu) | gt;
        this->gp[ebx] = this->pop(0x119ab8u);
        this->gp[esp] = this->gp[ebp];
        this->gp[ebp] = this->pop(0x119abbu);
        this->ret(0x119abcu, 0u);
        this->publish(0x119abcu);
    }

    void loaded(Access a, std::uint32_t, std::uint32_t value) {
        using enum Access;
        if (a == tag_instances_read) this->gp[edx] = value;
        else if (a == cloth_table_read || a == marker_name_read || a == sort_idx_ptr_reload_read)
            this->gp[eax] = value;
        else if (a == cloth_data_read || a == cloth_tag_read || a == cloth_obj_read ||
                 a == swap_idx_i_ptr_read || a == swap_i_next_reload_read || a == local_attach_ptr_reload_read)
            this->gp[ecx] = value;
        else if (a == cloth_def_read || a == sort_key_i_ptr_j_read || a == sort_key_i_ptr_cmp_read ||
                 a == sort_key_j_ptr_cmp_read || a == swap_idx_j_val_read || a == sort_cdef_reload_read)
            this->gp[edi] = value;
        else if (a == def_flags_read)
            this->gp[ecx] = (this->gp[ecx] & ~0xffu) | (value & 0xffu);
        else if (a == swap_idx_i_val_read || a == swap_inst_reload_read)
            this->gp[esi] = value;
        else if (a == sorted_marker_idx_read)
            this->gp[edx] = (this->gp[edx] & ~0xffffu) | (value & 0xffffu);
    }
    void stored(Access, std::uint32_t, std::uint32_t) {}

    void run() {
        Memory<Adapter> memory{*this};
        const auto outcome = logic::cloth_bind_attachments::run(memory, *this);
        this->reached(unsigned(outcome));
    }
};

template<class State, class Reference, class Route>
bool bridge(State &s, Reference reference, Route route) {
    return run_owner(s, 0x119880u, 0x119abcu, reference_mode(), verify_mode(), coverage(), summary(), reference,
        [&](State &v, std::uint32_t *c, Trace<State> *t) { return Adapter<State, Route>(v, c, t, route); });
}
} // namespace halo2::native_cloth_bind_attachments_detail
