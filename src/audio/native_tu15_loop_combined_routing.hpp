#pragma once
// Boundary adapter for looping sound combined-routing mix-bin builder, 2B9450
// (native_tu15_loop_combined_routing_systems.hpp).
// ABI: ECX = secondary_params, stack (in_params, unused, mode, out_bins) (RET 16).
// Calls direct run_12db00.
// HALO2_REFERENCE_LOOP_COMBINED_ROUTING=1 restores the translated body.
// HALO2_VERIFY_LOOP_COMBINED_ROUTING=1 records the native run and replays
// the unmodified translated body against it.
#include "audio/native_tu15_loop_combined_routing_systems.hpp"
#include "gameplay/native_tu15_small_queries_common.hpp"
#include "physics/runtime/native_tu15_matrix_leaves.hpp"
#include "physics/runtime/native_tu15_world_leaves.hpp"
#include <bit>
#include <xmmintrin.h>

namespace halo2::native_loop_combined_routing_detail {
using native_object_tick_detail::Trace;
using namespace native_object_tick_detail::boundary;
using native_small_queries_detail::flag;
using native_small_queries_detail::VerifySummary;
using native_small_queries_detail::run_owner;
namespace logic = halo2::native_loop_combined_routing;
using Access = logic::loop_combined_routing::Access;
using Outcome = logic::loop_combined_routing::Outcome;

inline bool reference_mode() { static const bool v = flag("HALO2_REFERENCE_LOOP_COMBINED_ROUTING"); return v; }
inline bool verify_mode() { static const bool v = flag("HALO2_VERIFY_LOOP_COMBINED_ROUTING"); return v; }
enum Branch : unsigned {
    mode_zero_single_extra_bin,
    mode_one_dual_extra_bins,
    mode_other_base_four_bins,
    branch_count,
};
static_assert(unsigned(Outcome::mode_other_base_four_bins) == Branch::mode_other_base_four_bins);
inline std::atomic<std::uint64_t> &coverage() { static std::atomic<std::uint64_t> v{0}; return v; }
inline VerifySummary &summary() { static VerifySummary v{"Loop combined routing"}; return v; }

inline constexpr std::uint32_t sites[]{
    0x2b9453u, 0x2b9457u, 0x2b945bu, 0x2b945fu, 0x2b9461u, 0x2b9464u, 0x2b9479u, 0x2b947du,
    0x2b9480u, 0x2b9492u, 0x2b9497u, 0x2b94a2u, 0x2b94a8u, 0x2b94bcu, 0x2b94c0u, 0x2b94c8u,
    0x2b94cdu, 0x2b94e2u, 0x2b94eau, 0x2b94f0u, 0x2b9504u, 0x2b9508u, 0x2b9513u, 0x2b9516u,
    0x2b952au, 0x2b9532u, 0x2b9538u, 0x2b954cu, 0x2b9550u, 0x2b9554u, 0x2b9557u, 0x2b9574u,
    0x2b957cu, 0x2b9582u, 0x2b9596u, 0x2b959au, 0x2b959du, 0x2b95a5u, 0x2b95b7u, 0x2b95bbu,
    0x2b95c0u, 0x2b95c4u, 0x2b95cau, 0x2b95d0u, 0x2b95d7u, 0x2b95eau, 0x2b95f0u, 0x2b9604u,
    0x2b9608u, 0x2b960cu, 0x2b960fu, 0x2b9616u, 0x2b961au, 0x2b9620u, 0x2b9626u, 0x2b962du,
    0x2b9640u, 0x2b9646u, 0x2b965au, 0x2b965eu, 0x2b9663u, 0x2b966cu, 0x2b9673u, 0x2b9686u,
    0x2b968cu, 0x2b96a0u, 0x2b96a4u, 0x2b96a4u,
};
static_assert(sizeof(sites) / sizeof(sites[0]) == unsigned(Access::count_4_mode0_rmw_write) + 1u);

inline __m128 scalar(std::uint32_t bits) { return _mm_set_ss(std::bit_cast<float>(bits)); }
inline std::uint32_t bits(__m128 v) { return std::bit_cast<std::uint32_t>(_mm_cvtss_f32(v)); }
inline __m128 ordered_add_ss(__m128 a, __m128 b) { return halo2::native_world_leaves_detail::ordered_add_ss(a, b); }
inline __m128 ordered_mul_ss(__m128 a, __m128 b) { return halo2::native_tu15_leaves::ordered_mul_ss(a, b); }

template<class State, class NormChild> struct Adapter : Port<State> {
    NormChild &norm_child;
    Adapter(State &s, std::uint32_t *c, Trace<State> *t, NormChild &nc)
        : Port<State>(s, c, t, {}), norm_child(nc) {}

    std::uint32_t instruction(Access a, std::uint32_t) const { return sites[unsigned(a)]; }
    std::uint32_t esp_off(std::uint32_t off) const { return this->gp[esp] + off; }

    void push_initial() {
        this->push(0x2b9450u, this->gp[ebx]);
        this->push(0x2b9451u, this->gp[ebp]);
        this->push(0x2b9452u, this->gp[esi]);
    }

    void push_edi() { this->push(0x2b945au, this->gp[edi]); }

    bool decode_surround_flag(std::uint32_t secondary_ptr, std::uint32_t flags) {
        auto &gp = this->gp;
        gp[ebp] = secondary_ptr;
        gp[ebx] = this->flags.right(flags, 3u, 4, false);
        set_low_byte(gp[ebx], this->flags.logic((gp[ebx] & 0xffu) & 1u, 1));
        gp[ecx] = 0u;
        set_low_byte(gp[ecx], !this->flags.zf ? 1u : 0u);
        return (gp[ebx] & 0xffu) != 0u;
    }

    std::uint32_t add_gain_and_push_bin0(std::uint32_t gain_b, std::uint32_t gain_a, std::uint32_t db0) {
        this->s.xmm[0] = ordered_add_ss(scalar(gain_b), scalar(gain_a));
        this->push(0x2b9486u, db0);
        this->push(0x2b9487u, logic::max_db_bits);
        this->push(0x2b9489u, logic::min_db_bits);
        return bits(this->s.xmm[0]);
    }

    std::uint32_t compute_bin0_id() {
        auto &gp = this->gp;
        gp[ecx] = this->flags.increment(gp[ecx], 4, true);
        gp[ecx] = this->flags.logic(gp[ecx] & 6u, 4);
        return gp[ecx];
    }

    void set_cl_one() { set_low_byte(this->gp[ecx], 1u); }

    void call_normalize(std::uint32_t call_pc, std::uint32_t ret_pc) {
        this->call(call_pc, ret_pc, logic::range_normalize_target, norm_child);
    }

    std::uint32_t convert_norm_to_mb_common(std::uint32_t scale_bits) {
        auto &x = this->s.xmm;
        x[0] = scalar(scale_bits);
        x[1] = ordered_mul_ss(x[1], x[0]);
        x[1] = _mm_sub_ss(x[1], x[0]);
        return static_cast<std::uint32_t>(_mm_cvttss_si32(x[1]));
    }

    std::uint32_t convert_norm_to_mb(std::uint32_t scale_bits) {
        this->gp[eax] = convert_norm_to_mb_common(scale_bits);
        return this->gp[eax];
    }

    std::uint32_t convert_norm_to_mb_edx(std::uint32_t scale_bits) {
        this->gp[edx] = convert_norm_to_mb_common(scale_bits);
        return this->gp[edx];
    }

    std::uint32_t convert_norm_to_mb_ecx(std::uint32_t scale_bits) {
        this->gp[ecx] = convert_norm_to_mb_common(scale_bits);
        return this->gp[ecx];
    }

    std::uint32_t inc_ecx_and_neg_surround(std::uint32_t prev_cnt, bool) {
        auto &gp = this->gp;
        gp[ecx] = this->flags.increment(prev_cnt, 4, false);
        set_low_byte(gp[edx], gp[ebx] & 0xffu);
        set_low_byte(gp[edx], this->flags.minus(0u, gp[edx] & 0xffu, 1));
        return gp[ecx];
    }

    void copy_eax_from_ecx(std::uint32_t v) { this->gp[eax] = v; }

    std::uint32_t push_bin1_and_compute_id(std::uint32_t db1) {
        auto &gp = this->gp;
        this->push(0x2b94d0u, db1);
        this->push(0x2b94d1u, logic::max_db_bits);
        this->push(0x2b94d3u, logic::min_db_bits);
        gp[edx] = this->flags.borrow(gp[edx], gp[edx], 4);
        gp[edx] = this->flags.logic(gp[edx] & 0xfffffffau, 4);
        gp[edx] = this->flags.plus(gp[edx], 7u, 4);
        set_low_byte(gp[ecx], 1u);
        return gp[edx];
    }

    std::uint32_t inc_eax_and_test_surround(std::uint32_t prev_cnt, bool) {
        auto &gp = this->gp;
        gp[eax] = this->flags.increment(prev_cnt, 4, false);
        gp[edx] = this->flags.logic(gp[edx] ^ gp[edx], 4);
        this->flags.logic((gp[ebx] & 0xffu) & (gp[ebx] & 0xffu), 1);
        set_low_byte(gp[edx], this->flags.zf ? 1u : 0u);
        return gp[eax];
    }

    std::uint32_t push_bin2_and_compute_id(std::uint32_t db2) {
        auto &gp = this->gp;
        this->push(0x2b9519u, db2);
        this->push(0x2b951au, logic::max_db_bits);
        this->push(0x2b951cu, logic::min_db_bits);
        set_low_byte(gp[ecx], 1u);
        gp[edx] = 4u + gp[edx] * 4u;
        return gp[edx];
    }

    std::uint32_t inc_edx(std::uint32_t prev_cnt) {
        this->gp[edx] = this->flags.increment(prev_cnt, 4, false);
        return this->gp[edx];
    }

    std::uint32_t push_bin3_and_compute_id(std::uint32_t c3, std::uint32_t db3, bool) {
        auto &gp = this->gp;
        gp[eax] = c3;
        gp[edx] = this->flags.logic(gp[edx] ^ gp[edx], 4);
        this->flags.logic((gp[ebx] & 0xffu) & (gp[ebx] & 0xffu), 1);
        set_low_byte(gp[edx], this->flags.zf ? 1u : 0u);
        this->push(0x2b9563u, db3);
        this->push(0x2b9564u, logic::max_db_bits);
        this->push(0x2b9566u, logic::min_db_bits);
        set_low_byte(gp[ecx], 1u);
        gp[edx] = 5u + gp[edx] * 4u;
        return gp[edx];
    }

    std::uint32_t inc_edi_and_test_mode(std::uint32_t prev_cnt, std::uint32_t mode) {
        auto &gp = this->gp;
        gp[edi] = this->flags.increment(prev_cnt, 4, false);
        gp[eax] = this->flags.minus(mode, 0u, 4);
        return gp[edi];
    }

    void copy_ecx_from_edi(std::uint32_t v) { this->gp[ecx] = v; }
    bool mode_is_zero() const { return this->flags.zf; }

    bool dec_mode_is_zero() {
        this->gp[eax] = this->flags.increment(this->gp[eax], 4, true);
        return this->flags.zf;
    }

    void push_mode0_head(std::uint32_t g) {
        this->push(0x2b9670u, g);
        this->push(0x2b9671u, logic::max_db_bits);
    }

    void push_mode0_tail_and_call() {
        this->push(0x2b967au, logic::min_db_bits);
        set_low_byte(this->gp[ecx], 1u);
        this->call(0x2b9681u, 0x2b9686u, logic::range_normalize_target, norm_child);
    }

    std::uint32_t inc_value(std::uint32_t v) { return this->flags.increment(v, 4, false); }

    std::uint32_t add_ss(std::uint32_t lhs_bits, std::uint32_t rhs_bits) {
        this->s.xmm[0] = ordered_add_ss(scalar(lhs_bits), scalar(rhs_bits));
        return bits(this->s.xmm[0]);
    }

    void push_mode1_a_head(std::uint32_t v) {
        this->push(0x2b95d4u, v);
        this->push(0x2b95d5u, logic::max_db_bits);
    }

    void push_mode1_a_tail_and_call() {
        this->push(0x2b95deu, logic::min_db_bits);
        set_low_byte(this->gp[ecx], 1u);
        this->call(0x2b95e5u, 0x2b95eau, logic::range_normalize_target, norm_child);
    }

    std::uint32_t inc_ebx(std::uint32_t v) {
        this->gp[ebx] = this->flags.increment(v, 4, false);
        return this->gp[ebx];
    }

    void copy_eax_from_ebx(std::uint32_t v) { this->gp[eax] = v; }

    void push_mode1_b_and_call(std::uint32_t v) {
        this->push(0x2b9631u, v);
        this->push(0x2b9632u, logic::max_db_bits);
        this->push(0x2b9634u, logic::min_db_bits);
        set_low_byte(this->gp[ecx], 1u);
        this->call(0x2b963bu, 0x2b9640u, logic::range_normalize_target, norm_child);
    }

    std::uint32_t pop_edi_and_inc_eax(std::uint32_t prev_cnt) {
        this->gp[edi] = this->pop(0x2b9661u);
        this->gp[eax] = this->flags.increment(prev_cnt, 4, false);
        return this->gp[eax];
    }

    void finish_mode1() {
        auto &gp = this->gp;
        gp[esi] = this->pop(0x2b9666u);
        gp[ebp] = this->pop(0x2b9667u);
        gp[ebx] = this->pop(0x2b9668u);
        this->ret(0x2b9669u, logic::stack_cleanup_bytes);
        this->publish(0x2b9669u);
    }

    void finish_common() {
        auto &gp = this->gp;
        gp[edi] = this->pop(0x2b96a7u);
        gp[esi] = this->pop(0x2b96a8u);
        gp[ebp] = this->pop(0x2b96a9u);
        gp[ebx] = this->pop(0x2b96aau);
        this->ret(0x2b96abu, logic::stack_cleanup_bytes);
        this->publish(0x2b96abu);
    }

    void loaded(Access a, std::uint32_t, std::uint32_t v) {
        auto &gp = this->gp;
        using enum Access;
        switch (a) {
        case out_bins_arg_read:
            gp[esi] = v;
            break;
        case count_0_read:
        case count_2_inc_read:
            gp[edx] = v;
            break;
        case count_5_mode1_val_read:
            gp[edx] = v;
            this->s.xmm[1] = this->s.xmm[0];
            break;
        case in_params_arg_read:
        case in_bin_db_3_read:
        case count_3_inc_read:
        case mode1_gain_read:
            gp[edi] = v;
            break;
        case in_flags_read:
        case count_4_mode1_inc_read:
            gp[ebx] = v;
            break;
        case in_gain_a_read:
        case in_bin_db_0_read:
        case count_1_inc_read:
        case mode_arg_read:
        case mode1_sum_a_read:
        case mode1_sum_b_read:
        case count_5_mode1_final_read:
        case mode0_gain_read:
            gp[eax] = v;
            break;
        case count_4_mode1_val_read:
            gp[eax] = v;
            this->s.xmm[1] = this->s.xmm[0];
            break;
        case count_0_inc_read:
        case in_bin_db_1_read:
        case in_bin_db_2_read:
            gp[ecx] = v;
            break;
        case count_0_val_read:
        case count_1_val_read:
        case count_2_val_read:
        case count_3_val_read:
        case count_4_mode0_val_read:
            gp[ecx] = v;
            this->s.xmm[1] = this->s.xmm[0];
            break;
        case in_gain_b_read:
        case sec_extra_db_a_read:
        case sec_extra_db_b_read:
        case scale_0_read:
        case scale_1_read:
        case scale_2_read:
        case scale_3_read:
        case scale_4_mode1_read:
        case scale_5_mode1_read:
        case scale_4_mode0_read:
            this->s.xmm[0] = scalar(v);
            break;
        default:
            break;
        }
    }

    void stored(Access, std::uint32_t, std::uint32_t) {}

    void run() {
        Memory<Adapter> memory{*this};
        const auto outcome = logic::loop_combined_routing::run(memory, *this, this->gp[ecx]);
        this->reached(unsigned(outcome));
    }
};

template<class State, class Reference, class NormChild>
bool bridge(State &s, Reference reference, NormChild norm_child) {
    return run_owner(s, 0x2b9450u, 0x2b96abu, reference_mode(), verify_mode(), coverage(), summary(), reference,
        [&](State &v, std::uint32_t *c, Trace<State> *t) {
            return Adapter<State, NormChild>(v, c, t, norm_child);
        });
}
} // namespace halo2::native_loop_combined_routing_detail
