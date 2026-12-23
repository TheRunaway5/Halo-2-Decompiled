#pragma once
// Boundary adapter for lens flare occlusion query update loop, 20750.
#include "rendering/effects/native_tu15_lens_query_update_occlusion_queries_systems.hpp"
#include "gameplay/native_tu15_small_queries_common.hpp"
#include "physics/runtime/native_tu15_matrix_leaves.hpp"
#include "physics/runtime/physics_world_runtime_internal.hpp"
#include <bit>
#include <xmmintrin.h>

namespace halo2::native_lens_query_update_occlusion_queries_detail {
using native_object_tick_detail::Trace;
using namespace native_object_tick_detail::boundary;
using native_small_queries_detail::flag;
using native_small_queries_detail::VerifySummary;
using native_small_queries_detail::run_owner;
using native_tu15_leaves::ordered_mul_ss;
namespace logic = halo2::native_lens_query_update_occlusion_queries;
using Access = logic::lens_query_update_occlusion_queries::Access;
using Outcome = logic::lens_query_update_occlusion_queries::Outcome;

inline bool reference_mode() { static const bool v = flag("HALO2_REFERENCE_LENS_QUERY_UPDATE_OCCLUSION_QUERIES"); return v; }
inline bool verify_mode() { static const bool v = flag("HALO2_VERIFY_LENS_QUERY_UPDATE_OCCLUSION_QUERIES"); return v; }
enum Branch : unsigned { disabled_or_stale_frame, empty_query_list, updated_queries, branch_count };
static_assert(unsigned(Outcome::updated_queries) + 1u == Branch::branch_count);
inline std::atomic<std::uint64_t> &coverage() { static std::atomic<std::uint64_t> v{0}; return v; }
inline VerifySummary &summary() { static VerifySummary v{"Lens query update occlusion queries"}; return v; }

inline constexpr std::uint32_t sites[]{
    0x20750u, 0x20760u, 0x2076du, 0x2077bu, 0x20784u, 0x2078bu, 0x2078fu, 0x207a5u,
    0x207afu, 0x207bcu, 0x207c7u, 0x207d0u, 0x207e0u, 0x20800u, 0x20807u, 0x2082du,
    0x2083au, 0x2085au, 0x2086au, 0x20877u, 0x2087fu, 0x2088au, 0x20892u, 0x20898u,
    0x208a1u, 0x208bcu, 0x208c0u, 0x208cfu, 0x208d7u, 0x208e5u, 0x208e9u, 0x208fau,
    0x2090du, 0x20925u, 0x2092bu, 0x20936u, 0x2093du, 0x20941u, 0x2094du, 0x20951u,
    0x20957u, 0x20964u, 0x2096eu, 0x20974u,
};
static_assert(sizeof(sites) / sizeof(sites[0]) == unsigned(Access::player_last_frame_w) + 1u);

template<class State, class Route>
struct Adapter : Port<State> {
    Route &route;
    Adapter(State &s, std::uint32_t *c, Trace<State> *t, Route &r) : Port<State>(s, c, t, {}), route(r) {}
    std::uint32_t instruction(Access a, std::uint32_t) const { return sites[unsigned(a)]; }
    std::uint32_t esp_off(std::uint32_t off) const { return this->gp[Register::esp] + off; }
    static __m128 from_bits(std::uint32_t bits) { return _mm_set_ss(std::bit_cast<float>(bits)); }
    std::uint32_t xmm0_bits() const { return std::bit_cast<std::uint32_t>(_mm_cvtss_f32(this->s.xmm[0])); }
    std::uint32_t xmm1_bits() const { return std::bit_cast<std::uint32_t>(_mm_cvtss_f32(this->s.xmm[1])); }

    void loaded(Access a, std::uint32_t, std::uint32_t v) {
        switch (a) {
        case Access::enabled_flag_r: case Access::active_flag_r: case Access::entry_vis_min_r:
            this->gp[eax] = (this->gp[eax] & ~0xffu) | (v & 0xffu); break;
        case Access::entry_total_px_r:
            this->gp[eax] = (this->gp[eax] & ~0xffffu) | (v & 0xffffu); break;
        case Access::player_index_r: case Access::query_count_init_r:
        case Access::tag_table_ptr_r: case Access::local_handle_r:
            this->gp[eax] = v; break;
        case Access::frame_counter_r: case Access::entry_hdr_r: case Access::issued_mask_r:
        case Access::entry_hdr_mode_r: case Access::query_count_loop_r: case Access::local_frame_end_r:
            this->gp[ecx] = v; break;
        case Access::tag_fade_flags_r:
            this->gp[ecx] = (this->gp[ecx] & ~0xffffu) | (v & 0xffffu); break;
        case Access::local_ring_reload_r: case Access::entry_flags_fade_r:
        case Access::entry_tag_handle_r: case Access::tag_def_ptr_r:
            this->gp[edx] = v; break;
        case Access::entry_vis_cur_r:
            this->gp[edx] = v & 0xffu; break;
        case Access::local_passed_r:
            this->gp[ebp] = v; break;
        case Access::local_player_reload_r:
            this->gp[ebx] = v; break;
        default: break;
        }
    }
    void stored(Access, std::uint32_t, std::uint32_t) {}

    void enter_frame() {
        this->gp[Register::esp] = this->flags.minus(this->gp[Register::esp], 0x20u, 4);
    }
    bool is_nonzero_u8(std::uint8_t v) {
        this->flags.logic(v & v, 1);
        return !this->flags.zf;
    }
    bool is_invalid_player(std::uint32_t p) {
        this->flags.minus(p, 0xffffffffu, 4);
        return this->flags.zf;
    }
    void push_ebx_save_player(std::uint32_t p) {
        this->push(0x20781u, this->gp[ebx]);
        this->gp[ebx] = p;
    }
    bool cmp_frame_gt(std::uint32_t frame, std::uint32_t last_frame) {
        this->flags.minus(frame, last_frame, 4);
        return !this->flags.zf && (this->flags.sf == this->flags.of);
    }
    std::uint32_t compute_ring_slot_push_esi(std::uint32_t frame) {
        this->gp[eax] = frame + 1u;
        this->push(0x2079cu, this->gp[esi]);
        this->gp[edx] = static_cast<std::int32_t>(this->gp[eax]) < 0 ? 0xffffffffu : 0u;
        this->gp[esi] = 3u;
        this->s.gp[0] = this->gp[eax];
        this->s.gp[2] = this->gp[edx];
        this->s.gp[6] = this->gp[esi];
        this->s.quotient(this->gp[esi], true);
        this->gp[eax] = this->s.gp[0];
        this->gp[edx] = this->s.gp[2];
        return this->gp[edx];
    }
    bool push_edi_check_count(std::uint32_t qcount) {
        this->push(0x207aau, this->gp[edi]);
        this->gp[edi] = this->flags.logic(this->gp[edi] ^ this->gp[edi], 4);
        this->flags.logic(qcount & qcount, 4);
        return !this->flags.zf && (this->flags.sf == this->flags.of);
    }
    void push_ebp_init_cursor(std::uint32_t ring) {
        this->gp[eax] = ring;
        this->push(0x207bbu, this->gp[ebp]);
        this->gp[esi] = logic::kQueryVisCursorStartAddr;
    }
    bool matches_player(std::uint32_t hdr, std::uint32_t cur_player) {
        this->gp[ecx] = this->flags.right(hdr, 1u, 4, false);
        this->gp[ecx] = this->flags.logic(this->gp[ecx] & 3u, 4);
        this->flags.minus(cur_player, this->gp[ecx], 4);
        return this->flags.zf;
    }
    bool flag_bit1_set(std::uint8_t f) {
        this->flags.logic(f & 2u, 1);
        return !this->flags.zf;
    }
    void call_release_query(std::uint32_t idx) {
        this->gp[eax] = idx;
        this->call_routed(route, 0x20948u, 0x2094du, logic::kReleaseQueryTarget);
    }
    std::uint32_t compute_mask_index(std::uint32_t cur_ring, std::uint32_t idx) {
        this->gp[edx] = this->flags.shift(cur_ring, 4u, 4);
        this->gp[ebx] = this->flags.right(idx, 5u, 4, true);
        this->gp[ebx] = this->flags.plus(this->gp[ebx], this->gp[edx], 4);
        return this->gp[ebx];
    }
    std::uint32_t compute_mask_bit(std::uint32_t idx) {
        this->gp[ecx] = this->flags.logic(idx & 0x1fu, 4);
        this->gp[edx] = 1u;
        this->gp[edx] = this->flags.shift(this->gp[edx], static_cast<std::uint8_t>(this->gp[ecx]), 4);
        return this->gp[edx];
    }
    bool bit_is_set(std::uint32_t bit, std::uint32_t word) {
        this->flags.logic(bit & word, 4);
        return !this->flags.zf;
    }
    bool call_read_visibility_ok() {
        this->gp[ecx] = this->gp[Register::esp] + 0x14u;
        this->push(0x2081bu, this->gp[ecx]);
        this->gp[edx] = this->gp[Register::esp] + 0x2cu;
        this->call_routed(route, 0x20820u, 0x20825u, logic::kReadVisibilityResultTarget);
        this->flags.logic(this->gp[eax] & this->gp[eax], 4);
        return this->flags.zf;
    }
    bool is_total_px_positive(std::uint16_t tot_px) {
        this->flags.logic(tot_px & tot_px, 2);
        return !this->flags.cf && !this->flags.zf;
    }
    bool div_ratio_check_neg(std::uint32_t passed, std::uint16_t tot_px) {
        this->gp[edx] = tot_px;
        this->s.xmm[1] = _mm_cvtsi32_ss(this->s.xmm[1], static_cast<std::int32_t>(this->gp[edx]));
        this->s.xmm[0] = _mm_cvtsi32_ss(this->s.xmm[0], static_cast<std::int32_t>(passed));
        this->s.xmm[0] = _mm_div_ss(this->s.xmm[0], this->s.xmm[1]);
        this->s.xmm[1] = _mm_xor_ps(this->s.xmm[1], this->s.xmm[1]);
        this->flags.scalar_compare(this->s.xmm[1], this->s.xmm[0], false);
        if (!this->flags.cf && !this->flags.zf) {
            this->s.xmm[0] = this->s.xmm[1];
            return true;
        }
        return false;
    }
    void clamp_ratio_one(std::uint32_t one_b) {
        this->s.xmm[2] = from_bits(one_b);
        this->flags.scalar_compare(this->s.xmm[0], this->s.xmm[2], false);
        if (!this->flags.cf && !this->flags.zf) this->s.xmm[0] = this->s.xmm[2];
    }
    bool mul_255_is_neg(std::uint32_t s255) {
        this->s.xmm[0] = ordered_mul_ss(this->s.xmm[0], from_bits(s255));
        this->flags.scalar_compare(this->s.xmm[1], this->s.xmm[0], false);
        return !this->flags.cf && !this->flags.zf;
    }
    bool cmp_below_max255(std::uint32_t m255) {
        this->s.xmm[1] = from_bits(m255);
        this->flags.scalar_compare(this->s.xmm[0], this->s.xmm[1], false);
        return this->flags.cf || this->flags.zf;
    }
    std::uint32_t fp_push_and_ftol(std::uint32_t fvis) {
        this->s.fp.push(physics_world_runtime_detail::ext(std::bit_cast<float>(fvis)));
        this->call_routed(route, 0x2089cu, 0x208a1u, logic::kFtolTarget);
        return this->gp[eax];
    }
    bool is_direct_write_mode(std::uint32_t hdr2, std::uint32_t ivis) {
        this->gp[ecx] = this->flags.right(hdr2, 3u, 4, false);
        this->gp[ebx] = ivis;
        this->gp[ecx] = this->flags.logic(this->gp[ecx] & 7u, 4);
        this->gp[eax] = 1u;
        this->gp[eax] = this->flags.shift(this->gp[eax], static_cast<std::uint8_t>(this->gp[ecx]), 4);
        this->flags.logic((this->gp[eax] & 0xffu) & 0xfu, 1);
        if (!this->flags.zf) return false;
        this->flags.minus(this->gp[ecx], 4u, 4);
        return !this->flags.zf;
    }
    void init_fade_flags(std::uint32_t fword) {
        this->gp[edx] = this->flags.logic(fword & 0x7cu, 4);
        this->gp[eax] = (this->gp[eax] & ~0xffu) | this->flags.logic(0u, 1);
        this->gp[ecx] = (this->gp[ecx] & ~0xffu) | this->flags.logic(0u, 1);
    }
    bool fade_type_ge_60(std::uint32_t) {
        this->flags.minus(this->gp[edx] & 0xffu, 0x60u, 1);
        return !this->flags.cf;
    }
    bool is_valid_tag(std::uint32_t th) {
        this->flags.minus(th, 0xffffffffu, 4);
        return !this->flags.zf;
    }
    std::uint32_t compute_tag_off(std::uint32_t th) {
        this->gp[edx] = this->flags.logic(th & 0xffffu, 4);
        this->gp[edx] = this->flags.shift(this->gp[edx], 4u, 4);
        return this->gp[edx];
    }
    void extract_fade_bits(std::uint16_t tf) {
        std::uint8_t al = static_cast<std::uint8_t>(tf & 0xffu);
        std::uint8_t cl = al;
        al = static_cast<std::uint8_t>(this->flags.right(al, 4u, 1, false));
        cl = static_cast<std::uint8_t>(this->flags.right(cl, 5u, 1, false));
        al = static_cast<std::uint8_t>(this->flags.logic(al & 1u, 1));
        cl = static_cast<std::uint8_t>(this->flags.logic(cl & 1u, 1));
        this->gp[eax] = (this->gp[eax] & ~0xffu) | al;
        this->gp[ecx] = (this->gp[ecx] & ~0xffu) | cl;
    }
    int compare_cur_vs_target(std::uint8_t cur_vis, std::uint32_t ivis) {
        this->flags.minus(cur_vis, ivis, 4);
        if (!this->flags.cf && !this->flags.zf) return 1;
        if (this->flags.cf) return -1;
        return 0;
    }
    bool fast_fade_down() {
        const auto cl = this->gp[ecx] & 0xffu;
        this->flags.logic(cl & cl, 1);
        return !this->flags.zf;
    }
    std::uint8_t blend_down_fast(std::uint8_t cur_vis, std::uint32_t ivis) {
        this->gp[ebx] = this->flags.product(ivis, 0xfu);
        this->gp[ebx] = this->flags.plus(this->gp[ebx], cur_vis, 4);
        this->gp[ebx] = this->flags.right(this->gp[ebx], 4u, 4, false);
        return static_cast<std::uint8_t>(this->gp[ebx]);
    }
    bool fast_fade_up() {
        const auto al = this->gp[eax] & 0xffu;
        this->flags.logic(al & al, 1);
        return !this->flags.zf;
    }
    std::uint8_t blend_half(std::uint8_t cur_vis, std::uint32_t ivis) {
        this->gp[edx] = this->flags.plus(cur_vis, ivis, 4);
        this->gp[edx] = this->flags.right(this->gp[edx], 1u, 4, false);
        return static_cast<std::uint8_t>(this->gp[edx]);
    }
    std::uint8_t blend_up_slow(std::uint8_t cur_vis, std::uint32_t ivis) {
        this->gp[edx] = this->flags.product(cur_vis, 7u);
        this->gp[edx] = this->flags.plus(this->gp[edx], ivis, 4);
        this->gp[edx] = this->flags.right(this->gp[edx], 3u, 4, false);
        return static_cast<std::uint8_t>(this->gp[edx]);
    }
    bool passed_is_positive(std::uint32_t passed) {
        this->flags.logic(passed & passed, 4);
        return !this->flags.zf && (this->flags.sf == this->flags.of);
    }
    bool is_below_one_u8(std::uint8_t v) {
        this->flags.minus(v, 1u, 1);
        if (this->flags.cf) {
            this->gp[eax] = 1u;
            return true;
        }
        return false;
    }
    std::uint8_t zero_extend_al(std::uint8_t v) {
        this->gp[eax] = v;
        return v;
    }
    std::uint32_t advance_loop(std::uint32_t &idx, std::uint32_t h_cur, std::uint32_t &cursor, std::uint32_t cnt) {
        this->gp[edi] = this->flags.increment(idx, 4, false);
        idx = this->gp[edi];
        this->gp[eax] = this->flags.plus(h_cur, 3u, 4);
        this->gp[esi] = this->flags.plus(cursor, logic::kQueryEntryStride, 4);
        cursor = this->gp[esi];
        this->flags.minus(idx, cnt, 4);
        return this->gp[eax];
    }
    bool loop_continues() const { return this->flags.sf != this->flags.of; }
    void pop_edi() { this->gp[edi] = this->pop(0x20973u); }
    void pop_ebp_edi() {
        this->gp[ebp] = this->pop(0x20972u);
        this->gp[edi] = this->pop(0x20973u);
    }
    void epilog_after_store() {
        this->gp[esi] = this->pop(0x2097bu);
        this->gp[ebx] = this->pop(0x2097cu);
        this->gp[Register::esp] = this->flags.plus(this->gp[Register::esp], 0x20u, 4);
        this->ret(0x20980u, 0u);
        this->publish(0x20980u);
    }
    void epilog_stale_frame() {
        this->gp[ebx] = this->pop(0x2097cu);
        this->gp[Register::esp] = this->flags.plus(this->gp[Register::esp], 0x20u, 4);
        this->ret(0x20980u, 0u);
        this->publish(0x20980u);
    }
    void epilog_early_no_ebx() {
        this->gp[Register::esp] = this->flags.plus(this->gp[Register::esp], 0x20u, 4);
        this->ret(0x20980u, 0u);
        this->publish(0x20980u);
    }
    void run() {
        Memory<Adapter> memory{*this};
        this->reached(unsigned(logic::lens_query_update_occlusion_queries::run(memory, *this)));
    }
};

template<class State, class Reference, class Route>
bool bridge(State &s, Reference reference, Route route) {
    return run_owner(s, 0x20750u, 0x20980u, reference_mode(), verify_mode(), coverage(), summary(), reference,
        [&](State &v, std::uint32_t *c, Trace<State> *t) { return Adapter<State, Route>(v, c, t, route); });
}
} // namespace halo2::native_lens_query_update_occlusion_queries_detail
