#pragma once
// Boundary adapter for AI clump statistics rollup, 20A830
// (native_tu15_ai_clump_stats_rollup_systems.hpp).
// Stack arg: [esp+4] clump_handle; RET 4. Self-recursive direct call to 20A830.
// HALO2_REFERENCE_AI_CLUMP_STATS_ROLLUP=1 restores the translated body.
// HALO2_VERIFY_AI_CLUMP_STATS_ROLLUP=1 verifies native execution against it.
#include "campaign/ai/native_tu15_ai_clump_stats_rollup_systems.hpp"
#include "gameplay/native_tu15_small_queries_common.hpp"
#include "physics/runtime/native_tu15_matrix_leaves.hpp"
#include "physics/runtime/native_tu15_world_leaves.hpp"
#include "physics/runtime/physics_solver_internal.hpp"
#include <iterator>

namespace halo2::native_ai_clump_stats_rollup_detail {

using native_object_tick_detail::Trace;
using namespace native_object_tick_detail::boundary;
using native_small_queries_detail::flag;
using native_small_queries_detail::run_owner;
using native_small_queries_detail::VerifySummary;
using native_tu15_leaves::ordered_mul_ss;
using native_world_leaves_detail::ordered_add_ss;
namespace logic = halo2::native_ai_clump_stats_rollup;
namespace fp_math = halo2::physics_step_detail;
using Access = logic::Access;

inline bool reference_mode() {
    static const bool value = flag("HALO2_REFERENCE_AI_CLUMP_STATS_ROLLUP");
    return value;
}
inline bool verify_mode() {
    static const bool value = flag("HALO2_VERIFY_AI_CLUMP_STATS_ROLLUP");
    return value;
}

enum Branch : unsigned {
    no_child_clumps,
    enter_child_clumps,
    alert_greater_update,
    alert_le_keep,
    weight_positive_accum,
    weight_nonpositive_skip,
    child_continue,
    child_done,
    no_props,
    enter_props,
    prop_continue,
    prop_done,
    avg_divide,
    avg_zero,
    prev_b_invalid,
    prev_b_zero,
    prev_b_nonzero_skip,
    new_b_nonpositive_skip,
    new_b_positive_check_a,
    prev_a_invalid_use_total,
    prev_a_valid_use_prev,
    branch_count,
};

inline std::atomic<std::uint64_t> &coverage() {
    static std::atomic<std::uint64_t> value{0};
    return value;
}
inline VerifySummary &summary() {
    static VerifySummary value{"AI clump stats rollup"};
    return value;
}

inline constexpr std::uint32_t sites[]{
    0x20a833u, 0x20a838u, 0x20a841u, 0x20a853u, 0x20a85bu, 0x20a85fu,
    0x20a863u, 0x20a867u, 0x20a86bu, 0x20a86fu, 0x20a886u, 0x20a88cu,
    0x20a898u, 0x20a89cu, 0x20a8a1u, 0x20a8a8u, 0x20a8a8u, 0x20a8acu,
    0x20a8b0u, 0x20a8b6u, 0x20a8bau, 0x20a8beu, 0x20a8beu, 0x20a8c2u,
    0x20a8c9u, 0x20a8d1u, 0x20a8d6u, 0x20a8dcu, 0x20a8e2u, 0x20a8eau,
    0x20a8f0u, 0x20a8f6u, 0x20a8feu, 0x20a910u, 0x20a91eu, 0x20a923u,
    0x20a92cu, 0x20a937u, 0x20a93bu, 0x20a93bu, 0x20a93fu, 0x20a946u,
    0x20a94eu, 0x20a957u, 0x20a960u, 0x20a965u, 0x20a96bu, 0x20a96fu,
    0x20a97au, 0x20a993u, 0x20a99bu, 0x20a9acu, 0x20a9b6u, 0x20a9bcu,
    0x20a9c1u, 0x20a9c5u, 0x20a9c9u,
};
static_assert(std::size(sites) == unsigned(Access::count));

inline void set_low_byte(std::uint32_t &reg, std::uint32_t value) {
    reg = (reg & 0xffffff00u) | (value & 0xffu);
}
inline void set_low_word(std::uint32_t &reg, std::uint32_t value) {
    reg = (reg & 0xffff0000u) | (value & 0xffffu);
}
inline std::uint32_t sextend16(std::uint32_t raw) {
    return std::uint32_t(std::int32_t(std::int16_t(raw & 0xffffu)));
}
inline std::uint32_t sextend8(std::uint32_t raw) {
    return std::uint32_t(std::int32_t(std::int8_t(raw & 0xffu)));
}

template<class State, class Recurse>
struct Adapter : Port<State> {
    Recurse &recurse_child_fn;

    Adapter(State &state, std::uint32_t *cursor, Trace<State> *trace, Recurse &recurse_in)
        : Port<State>(state, cursor, trace, {}), recurse_child_fn(recurse_in) {}

    std::uint32_t instruction(Access access, std::uint32_t) const { return sites[unsigned(access)]; }

    void loaded(Access access, std::uint32_t, std::uint32_t value) {
        auto &gp = this->gp;
        using enum Access;
        switch (access) {
        case clumps_ptr_init:
        case clumps_data_child:
        case first_prop_load:
            gp[eax] = value;
            break;
        case clumps_data_init:
        case clumps_ptr_child:
        case props_data_load:
            gp[ecx] = value;
            break;
        case handle_arg_load:
            gp[esi] = value;
            break;
        case first_child_load:
        case child_next_sibling_load:
        case props_ptr_load:
            gp[edi] = value;
            break;
        case child_flagged_load:
        case local_flag_reload:
            set_low_byte(gp[edx], value);
            break;
        case child_alert_load:
        case child_weight_add_load:
        case final_weight_load:
        case prev_count_b_load:
        case prev_count_a_load:
            set_low_word(gp[eax], value);
            break;
        case child_weight_sext_load:
        case prop_weight_sext_load:
            gp[ecx] = sextend16(value);
            break;
        case local_weighted_sum_reload:
            this->s.xmm[0] = _mm_set_ss(fp_math::f(value));
            break;
        case prop_flags2_load:
            set_low_byte(gp[ecx], value);
            break;
        case prop_weight_add_load:
            set_low_word(gp[ecx], value);
            break;
        case prop_alert_load:
            set_low_word(gp[ecx], sextend8(value));
            break;
        case prop_next_load:
            gp[eax] = sextend16(value);
            break;
        default:
            break;
        }
    }

    void stored(Access, std::uint32_t, std::uint32_t) {}

    std::uint32_t local(std::uint32_t offset) const { return this->gp[esp] + offset; }
    std::uint32_t xmm0_bits() const { return fp_math::u(_mm_cvtss_f32(this->s.xmm[0])); }
    std::uint32_t flag_byte() const { return this->gp[edx] & 0xffu; }
    std::uint32_t count_a() const { return this->gp[ebp] & 0xffffu; }
    std::uint32_t count_b() const { return this->gp[ebx] & 0xffffu; }

    void open_frame() {
        this->gp[esp] = this->flags.minus(this->gp[esp], logic::frame_size, 4);
    }

    void zero_xmm0_and_save_regs() {
        auto &gp = this->gp;
        this->s.xmm[0] = _mm_xor_ps(this->s.xmm[0], this->s.xmm[0]);
        this->push(0x20a83eu, gp[ebx]);
        this->push(0x20a83fu, gp[ebp]);
        this->push(0x20a840u, gp[esi]);
    }

    std::uint32_t compute_clump_ptr(std::uint32_t handle, std::uint32_t clumps_data) {
        auto &gp = this->gp;
        gp[esi] = this->flags.logic(handle & 0xffffu, 4);
        gp[esi] = this->flags.product(gp[esi], logic::clump_stride);
        gp[esi] = this->flags.plus(gp[esi], clumps_data, 4);
        gp[ecx] = this->flags.logic(0u, 4);
        this->push(0x20a852u, gp[edi]);
        return gp[esi];
    }

    void init_accumulators_and_compare_child(std::uint32_t child) {
        auto &gp = this->gp;
        set_low_byte(gp[edx], this->flags.logic((gp[edx] & 0xffu) ^ (gp[edx] & 0xffu), 1));
        this->flags.minus(child, logic::invalid_handle, 4);
    }

    void zero_counts() {
        auto &gp = this->gp;
        set_low_word(gp[ebp], gp[ecx] & 0xffffu);
        set_low_word(gp[ebx], gp[ecx] & 0xffffu);
    }

    bool has_child_clumps() {
        if (this->flags.zf) {
            this->reached(Branch::no_child_clumps);
            return false;
        }
        this->reached(Branch::enter_child_clumps);
        return true;
    }

    void recurse_child(std::uint32_t child) {
        this->push(0x20a880u, child);
        this->call(0x20a881u, 0x20a886u, 0x20a830u, recurse_child_fn);
    }

    std::uint32_t scale_child_offset(std::uint32_t child) {
        auto &gp = this->gp;
        gp[edi] = this->flags.logic(child & 0xffffu, 4);
        gp[edi] = this->flags.product(gp[edi], logic::clump_stride);
        return gp[edi];
    }

    void add_count_a(std::uint32_t delta) {
        set_low_word(this->gp[ebp], this->flags.plus(this->gp[ebp] & 0xffffu, delta & 0xffffu, 2));
    }

    void add_count_b(std::uint32_t delta) {
        set_low_word(this->gp[ebx], this->flags.plus(this->gp[ebx] & 0xffffu, delta & 0xffffu, 2));
    }

    std::uint32_t add_child_base(std::uint32_t off, std::uint32_t data) {
        this->gp[edi] = this->flags.plus(off, data, 4);
        return this->gp[edi];
    }

    std::uint32_t or_flag_byte(std::uint32_t cur, std::uint32_t add) {
        return this->flags.logic((cur & 0xffu) | (add & 0xffu), 1);
    }

    bool alert_greater(std::uint32_t cand, std::uint32_t cur) {
        this->flags.minus(cand & 0xffffu, cur & 0xffffu, 2);
        if (this->flags.zf || (this->flags.sf != this->flags.of)) {
            this->reached(Branch::alert_le_keep);
            return false;
        }
        this->reached(Branch::alert_greater_update);
        return true;
    }

    std::uint32_t add_weight16(std::uint32_t cur, std::uint32_t delta) {
        return this->flags.plus(cur & 0xffffu, delta & 0xffffu, 2);
    }

    bool weight_positive(std::uint32_t w) {
        this->flags.minus(w & 0xffffu, 0u, 2);
        if (this->flags.zf || (this->flags.sf != this->flags.of)) {
            this->reached(Branch::weight_nonpositive_skip);
            return false;
        }
        this->reached(Branch::weight_positive_accum);
        return true;
    }

    std::uint32_t sextend_weight_ecx(std::uint32_t) const { return this->gp[ecx]; }

    std::uint32_t accumulate_child_weighted(std::uint32_t w_sext, std::uint32_t avg_bits, std::uint32_t sum_bits) {
        auto &x = this->s.xmm;
        x[0] = _mm_cvtsi32_ss(x[0], static_cast<std::int32_t>(w_sext));
        x[0] = ordered_mul_ss(x[0], _mm_set_ss(fp_math::f(avg_bits)));
        x[0] = ordered_add_ss(x[0], _mm_set_ss(fp_math::f(sum_bits)));
        return fp_math::u(_mm_cvtss_f32(x[0]));
    }

    bool more_child_clumps(std::uint32_t next_child) {
        this->flags.minus(next_child, logic::invalid_handle, 4);
        if (!this->flags.zf) {
            this->reached(Branch::child_continue);
            return true;
        }
        this->reached(Branch::child_done);
        return false;
    }

    void zero_ecx() {
        this->gp[ecx] = this->flags.logic(0u, 4);
    }

    bool has_props(std::uint32_t first_prop) {
        this->flags.minus(first_prop, logic::invalid_handle, 4);
        if (this->flags.zf) {
            this->reached(Branch::no_props);
            return false;
        }
        this->reached(Branch::enter_props);
        return true;
    }

    std::uint32_t scale_prop_offset(std::uint32_t prop_handle) {
        auto &gp = this->gp;
        gp[eax] = this->flags.logic(prop_handle & 0xffffu, 4);
        gp[eax] = this->flags.product(gp[eax], logic::prop_stride);
        return gp[eax];
    }

    std::uint32_t add_prop_base_and_zero_ecx(std::uint32_t prop_off, std::uint32_t props_data) {
        auto &gp = this->gp;
        gp[eax] = this->flags.plus(prop_off, props_data, 4);
        gp[ecx] = this->flags.logic(0u, 4);
        return gp[eax];
    }

    void merge_prop_flag(std::uint32_t) {
        auto &gp = this->gp;
        gp[ecx] = this->flags.right(gp[ecx], logic::prop_flag_shift, 4, false);
        set_low_byte(gp[ecx], this->flags.logic((gp[ecx] & 0xffu) & logic::prop_flag_mask, 1));
        set_low_byte(gp[edx], this->flags.logic((gp[edx] & 0xffu) | (gp[ecx] & 0xffu), 1));
    }

    std::uint32_t accumulate_prop_weighted(std::uint32_t w_sext, std::uint32_t val_bits) {
        auto &x = this->s.xmm;
        x[1] = _mm_cvtsi32_ss(x[1], static_cast<std::int32_t>(w_sext));
        x[1] = ordered_mul_ss(x[1], _mm_set_ss(fp_math::f(val_bits)));
        x[1] = ordered_add_ss(x[1], x[0]);
        return fp_math::u(_mm_cvtss_f32(x[1]));
    }

    void copy_xmm1_to_xmm0() {
        this->s.xmm[0] = this->s.xmm[1];
    }

    std::uint32_t sextend_alert8_cx(std::uint32_t) const { return this->gp[ecx] & 0xffffu; }
    std::uint32_t sextend_next_prop(std::uint32_t) const { return this->gp[eax]; }

    bool more_props(std::uint32_t next_prop) {
        this->flags.minus(next_prop, logic::invalid_handle, 4);
        if (!this->flags.zf) {
            this->reached(Branch::prop_continue);
            return true;
        }
        this->reached(Branch::prop_done);
        return false;
    }

    void finalize_average(std::uint32_t weight) {
        auto &gp = this->gp;
        auto &x = this->s.xmm;
        this->flags.minus(weight & 0xffffu, gp[ecx] & 0xffffu, 2);
        if (this->flags.zf || (this->flags.sf != this->flags.of)) {
            this->reached(Branch::avg_zero);
            x[0] = _mm_xor_ps(x[0], x[0]);
        } else {
            this->reached(Branch::avg_divide);
            gp[eax] = sextend16(weight);
            x[1] = _mm_cvtsi32_ss(x[1], static_cast<std::int32_t>(gp[eax]));
            x[0] = _mm_div_ss(x[0], x[1]);
        }
    }

    void compare_prev_b_invalid(std::uint32_t prev_b) {
        this->flags.minus(prev_b & 0xffffu, logic::invalid_count16, 2);
    }

    bool should_update_initial_count_a(std::uint32_t prev_b) {
        auto &gp = this->gp;
        if (this->flags.zf) {
            this->reached(Branch::prev_b_invalid);
        } else {
            this->flags.minus(prev_b & 0xffffu, gp[ecx] & 0xffffu, 2);
            if (!this->flags.zf) {
                this->reached(Branch::prev_b_nonzero_skip);
                return false;
            }
            this->reached(Branch::prev_b_zero);
        }
        this->flags.minus(gp[ebx] & 0xffffu, gp[ecx] & 0xffffu, 2);
        if (this->flags.zf || (this->flags.sf != this->flags.of)) {
            this->reached(Branch::new_b_nonpositive_skip);
            return false;
        }
        this->reached(Branch::new_b_positive_check_a);
        return true;
    }

    bool prev_a_is_invalid(std::uint32_t prev_a) {
        this->flags.minus(prev_a & 0xffffu, logic::invalid_count16, 2);
        if (this->flags.zf) {
            this->reached(Branch::prev_a_invalid_use_total);
            return true;
        }
        this->reached(Branch::prev_a_valid_use_prev);
        return false;
    }

    void pop_edi() {
        this->gp[edi] = this->pop(0x20a9c0u);
    }

    void finish() {
        auto &gp = this->gp;
        gp[esi] = this->pop(0x20a9ccu);
        gp[ebp] = this->pop(0x20a9cdu);
        gp[ebx] = this->pop(0x20a9ceu);
        gp[esp] = this->flags.plus(gp[esp], logic::frame_size, 4);
        this->ret(0x20a9d2u, 4u);
        this->publish(0x20a9d2u);
    }

    void run() {
        Memory<Adapter> memory{*this};
        logic::rollup_clump_stats(memory, *this);
    }
};

template<class State, class Reference, class Recurse>
bool bridge(State &s, Reference reference, Recurse recurse_child) {
    return run_owner(s, 0x20a830u, 0x20a9d2u, reference_mode(), verify_mode(), coverage(), summary(),
        reference, [&](State &v, std::uint32_t *cursor, Trace<State> *trace) {
            return Adapter<State, Recurse>{v, cursor, trace, recurse_child};
        });
}

} // namespace halo2::native_ai_clump_stats_rollup_detail
