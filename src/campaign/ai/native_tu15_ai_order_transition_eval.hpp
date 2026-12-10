#pragma once
// Boundary adapter for AI squad order-transition evaluator, 29A9E0
// (native_tu15_ai_order_transition_eval_systems.hpp).
// Register arg: AX = squad_index; stack args: [esp+4] arg_a, [esp+8] arg_b,
// [esp+12] out_delay_ptr, [esp+16] out_zone_ptr; returns AX; RET 16.
// Direct child: 29AAA0 (RET 4).
// HALO2_REFERENCE_AI_ORDER_TRANSITION_EVAL=1 restores the translated body.
// HALO2_VERIFY_AI_ORDER_TRANSITION_EVAL=1 verifies native execution against it.
#include "campaign/ai/native_tu15_ai_order_transition_eval_systems.hpp"
#include "gameplay/native_tu15_small_queries_common.hpp"
#include "physics/runtime/native_tu15_matrix_leaves.hpp"
#include "physics/runtime/physics_solver_internal.hpp"
#include "physics/runtime/physics_world_runtime_internal.hpp"
#include <iterator>

namespace halo2::native_ai_order_transition_eval_detail {

using native_object_tick_detail::Trace;
using namespace native_object_tick_detail::boundary;
using native_small_queries_detail::flag;
using native_small_queries_detail::run_owner;
using native_small_queries_detail::VerifySummary;
using native_tu15_leaves::ordered_mul_ss;
namespace logic = halo2::native_ai_order_transition_eval;
namespace fp_math = halo2::physics_step_detail;
using Access = logic::Access;

inline bool reference_mode() {
    static const bool value = flag("HALO2_REFERENCE_AI_ORDER_TRANSITION_EVAL");
    return value;
}
inline bool verify_mode() {
    static const bool value = flag("HALO2_VERIFY_AI_ORDER_TRANSITION_EVAL");
    return value;
}

enum Branch : unsigned {
    no_transitions_exit,
    transition_not_matched,
    out_zone_null_skip,
    zone_flag_zero_invalid,
    zone_flag_nonzero_biased,
    out_delay_null_skip,
    out_delay_written,
    branch_count,
};

inline std::atomic<std::uint64_t> &coverage() {
    static std::atomic<std::uint64_t> value{0};
    return value;
}
inline VerifySummary &summary() {
    static VerifySummary value{"AI order transition eval"};
    return value;
}

inline constexpr std::uint32_t sites[]{
    0x29a9e9u, 0x29a9f1u, 0x29a9f7u, 0x29aa10u, 0x29aa16u, 0x29aa1bu, 0x29aa2bu,
    0x29aa31u, 0x29aa36u, 0x29aa49u, 0x29aa4cu, 0x29aa54u, 0x29aa5au, 0x29aa62u,
    0x29aa67u, 0x29aa6du, 0x29aa71u, 0x29aa75u, 0x29aa7au, 0x29aa7du,
};
static_assert(std::size(sites) == unsigned(Access::count));

inline std::uint32_t sextend16(std::uint32_t raw) {
    return std::uint32_t(std::int32_t(std::int16_t(raw & 0xffffu)));
}

template<class State, class EvalChild>
struct Adapter : Port<State> {
    EvalChild &eval_child;

    Adapter(State &state, std::uint32_t *cursor, Trace<State> *trace, EvalChild &eval_in)
        : Port<State>(state, cursor, trace, {}), eval_child(eval_in) {}

    std::uint32_t instruction(Access access, std::uint32_t) const { return sites[unsigned(access)]; }

    void loaded(Access access, std::uint32_t, std::uint32_t value) {
        auto &gp = this->gp;
        using enum Access;
        switch (access) {
        case scenario_ptr_load:
        case squad_trans_cnt_init_load:
        case arg_a_load:
        case arg_b_load:
        case out_delay_ptr_load:
            gp[eax] = value;
            break;
        case scenario_squads_load:
        case out_zone_ptr_load:
        case game_time_ptr_load:
        case squad_trans_cnt_loop_load:
            gp[ecx] = value;
            break;
        case squad_trans_ptr_load:
            gp[edx] = value;
            break;
        case trans_target_order_load:
            gp[ebp] = sextend16(value);
            break;
        case trans_zone_flag_load:
            gp[eax] = (gp[eax] & 0xffff0000u) | (value & 0xffffu);
            break;
        case game_time_rate_load:
            gp[edx] = sextend16(value);
            break;
        case local_delay_i16_load:
            gp[ecx] = (gp[ecx] & 0xffff0000u) | (value & 0xffffu);
            break;
        default:
            break;
        }
    }

    void stored(Access, std::uint32_t, std::uint32_t) {}

    std::uint32_t local(std::uint32_t offset) const { return this->gp[esp] + offset; }
    std::uint32_t sextend_tick_rate(std::uint32_t) const { return this->gp[edx]; }

    void open_frame_and_save_regs() {
        auto &gp = this->gp;
        gp[esp] = this->flags.minus(gp[esp], logic::frame_size, 4);
        this->push(0x29a9e3u, gp[ebx]);
        this->push(0x29a9e4u, gp[ebp]);
        this->push(0x29a9e5u, gp[esi]);
    }

    void sextend_squad_idx() {
        this->gp[esi] = sextend16(this->gp[eax]);
    }

    std::uint32_t scale_squad() {
        this->gp[esi] = this->flags.product(this->gp[esi], logic::squad_stride);
        return this->gp[esi];
    }

    std::uint32_t add_squad_base_and_init_loop(std::uint32_t sq_off, std::uint32_t squads) {
        auto &gp = this->gp;
        gp[esi] = this->flags.plus(sq_off, squads, 4);
        gp[ebp] = this->flags.logic(gp[ebp] | logic::invalid_handle, 4);
        gp[ebx] = this->flags.logic(0u, 4);
        return gp[esi];
    }

    bool has_transitions(std::uint32_t cnt) {
        this->flags.logic(cnt, 4);
        if (this->flags.zf || (this->flags.sf != this->flags.of)) {
            this->reached(Branch::no_transitions_exit);
            return false;
        }
        return true;
    }

    std::uint32_t zero_eax_and_save_edi() {
        this->gp[eax] = this->flags.logic(0u, 4);
        this->push(0x29aa0cu, this->gp[edi]);
        return 0u;
    }

    std::uint32_t scale_transition_idx(std::uint32_t idx) {
        this->gp[ecx] = idx + idx * 4u;
        return this->gp[ecx] * 4u;
    }

    void push_arg_a(std::uint32_t arg_a) {
        this->push(0x29aa1au, arg_a);
    }

    std::uint32_t set_trans_ptr_edi(std::uint32_t arr, std::uint32_t off) {
        this->gp[edi] = arr + off;
        return this->gp[edi];
    }

    bool call_eval_transition() {
        this->call(0x29aa22u, 0x29aa27u, 0x29aaa0u, eval_child);
        this->flags.logic(this->gp[eax] & 0xffu, 1);
        if (this->flags.zf) {
            this->reached(Branch::transition_not_matched);
            return false;
        }
        return true;
    }

    void test_out_ptr(std::uint32_t ptr) {
        this->flags.logic(ptr, 4);
    }

    bool out_zone_nonnull() {
        if (this->flags.zf) {
            this->reached(Branch::out_zone_null_skip);
            return false;
        }
        return true;
    }

    std::uint32_t compute_zone_output(std::uint32_t zf) {
        auto &gp = this->gp;
        this->flags.logic(zf & 0xffffu, 2);
        if (this->flags.zf) {
            this->reached(Branch::zone_flag_zero_invalid);
            gp[eax] = logic::invalid_handle;
        } else {
            this->reached(Branch::zone_flag_nonzero_biased);
            gp[eax] = this->flags.plus(gp[eax], logic::zone_bias, 4);
        }
        return gp[eax] & 0xffffu;
    }

    bool out_delay_nonnull(std::uint32_t ptr) {
        this->flags.logic(ptr, 4);
        if (this->flags.zf) {
            this->reached(Branch::out_delay_null_skip);
            return false;
        }
        this->reached(Branch::out_delay_written);
        return true;
    }

    std::uint32_t scale_delay_ticks(std::uint32_t tr, std::uint32_t delay_bits) {
        auto &x = this->s.xmm;
        x[0] = _mm_cvtsi32_ss(x[0], static_cast<std::int32_t>(tr));
        x[0] = ordered_mul_ss(x[0], _mm_set_ss(fp_math::f(delay_bits)));
        return fp_math::u(_mm_cvtss_f32(x[0]));
    }

    void x87_push_f32(std::uint32_t bits) {
        this->s.fp.push(fp_math::ext(fp_math::f(bits)));
        this->s.fp.status &= ~0x200u;
    }

    std::uint32_t x87_spill_i32_pop() {
        auto &fp = this->s.fp;
        const std::uint32_t bits = physics_contact_runtime_detail::integer_spill(fp.st(0), fp.status);
        fp.pop();
        return bits;
    }

    std::uint32_t step_loop_idx(std::uint32_t cnt) {
        auto &gp = this->gp;
        gp[ebx] = this->flags.increment(gp[ebx], 4, false);
        gp[eax] = sextend16(gp[ebx]);
        this->flags.minus(gp[eax], cnt, 4);
        return gp[eax];
    }

    bool loop_continue() const { return this->flags.sf != this->flags.of; }

    void restore_edi() {
        this->gp[edi] = this->pop(0x29aa88u);
    }

    void finish() {
        auto &gp = this->gp;
        gp[esi] = this->pop(0x29aa89u);
        gp[eax] = (gp[eax] & 0xffff0000u) | (gp[ebp] & 0xffffu);
        gp[ebp] = this->pop(0x29aa8du);
        gp[ebx] = this->pop(0x29aa8eu);
        gp[esp] = this->flags.plus(gp[esp], logic::frame_size, 4);
        this->ret(0x29aa92u, 16u);
        this->publish(0x29aa92u);
    }

    void run() {
        Memory<Adapter> memory{*this};
        logic::eval_order_transitions(memory, *this);
    }
};

template<class State, class Reference, class EvalChild>
bool bridge(State &s, Reference reference, EvalChild eval_child) {
    return run_owner(s, 0x29a9e0u, 0x29aa92u, reference_mode(), verify_mode(), coverage(), summary(),
        reference, [&](State &v, std::uint32_t *cursor, Trace<State> *trace) {
            return Adapter<State, EvalChild>{v, cursor, trace, eval_child};
        });
}

} // namespace halo2::native_ai_order_transition_eval_detail
