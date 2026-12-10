#pragma once
// Boundary adapter for AI prop periodic tick update, 209F40
// (native_tu15_ai_prop_tick_update_systems.hpp).
// RET 0 (tail-calls 20A0B0). Calls direct children 20A0B0, 20A160, 20A630,
// 20A780, 20A9E0 (RET 0) and 20B620 (RET 4).
// HALO2_REFERENCE_AI_PROP_TICK_UPDATE=1 restores the translated body.
// HALO2_VERIFY_AI_PROP_TICK_UPDATE=1 verifies native execution against it.
#include "campaign/ai/native_tu15_ai_prop_tick_update_systems.hpp"
#include "gameplay/native_tu15_small_queries_common.hpp"
#include "physics/runtime/native_tu15_matrix_leaves.hpp"
#include "physics/runtime/physics_solver_internal.hpp"
#include <iterator>

namespace halo2::native_ai_prop_tick_update_detail {

using native_object_tick_detail::Trace;
using namespace native_object_tick_detail::boundary;
using native_small_queries_detail::flag;
using native_small_queries_detail::run_owner;
using native_small_queries_detail::VerifySummary;
using native_tu15_leaves::ordered_mul_ss;
namespace logic = halo2::native_ai_prop_tick_update;
namespace fp_math = halo2::physics_step_detail;
using Access = logic::Access;

inline bool reference_mode() {
    static const bool value = flag("HALO2_REFERENCE_AI_PROP_TICK_UPDATE");
    return value;
}
inline bool verify_mode() {
    static const bool value = flag("HALO2_VERIFY_AI_PROP_TICK_UPDATE");
    return value;
}

enum Branch : unsigned {
    phase1_skip,
    phase1_run,
    phase2_skip,
    phase2_run,
    ai_inactive_init,
    ai_active_init,
    ai_inactive_loop,
    ai_active_loop,
    index_negative,
    index_nonnegative,
    past_limit,
    within_limit,
    bit_set,
    bit_clear_continue,
    bits_exhausted,
    found_invalid,
    found_valid,
    record_null_exit,
    record_valid,
    period3_skip,
    period3_hit,
    flags2_clear_skip,
    flags2_set_call,
    branch_count,
};

inline std::atomic<std::uint64_t> &coverage() {
    static std::atomic<std::uint64_t> value{0};
    return value;
}
inline VerifySummary &summary() {
    static VerifySummary value{"AI prop tick update"};
    return value;
}

inline constexpr std::uint32_t sites[]{
    0x209f43u, 0x209f48u, 0x209f4fu, 0x209f57u, 0x209f5bu,
    0x209f61u, 0x209f65u, 0x209f69u, 0x209f71u, 0x209f79u,
    0x209f7fu, 0x209f83u, 0x209f87u, 0x209f8fu, 0x209f97u,
    0x209f9du, 0x209fa1u, 0x209fa8u, 0x209fc2u, 0x209fd5u,
    0x209fdbu, 0x209fe2u, 0x209fedu, 0x209ff1u, 0x209ff5u,
    0x209ffbu, 0x20a00fu, 0x20a016u, 0x20a031u, 0x20a03bu,
    0x20a048u, 0x20a04bu, 0x20a053u, 0x20a069u, 0x20a077u,
    0x20a083u,
};
static_assert(std::size(sites) == unsigned(Access::count));

inline void set_low_byte(std::uint32_t &reg, std::uint32_t value) {
    reg = (reg & 0xffffff00u) | (value & 0xffu);
}
inline std::uint32_t sextend16(std::uint32_t raw) {
    return std::uint32_t(std::int32_t(std::int16_t(raw & 0xffffu)));
}

template<class State, class Direct>
struct Adapter : Port<State> {
    Direct &direct_child;

    Adapter(State &state, std::uint32_t *cursor, Trace<State> *trace, Direct &direct_in)
        : Port<State>(state, cursor, trace, {}), direct_child(direct_in) {}

    std::uint32_t instruction(Access access, std::uint32_t) const { return sites[unsigned(access)]; }

    void loaded(Access access, std::uint32_t, std::uint32_t value) {
        auto &gp = this->gp;
        using enum Access;
        switch (access) {
        case game_time_ptr:
            gp[eax] = value;
            break;
        case rate_p1_load:
        case entry_salt:
            gp[ecx] = sextend16(value);
            break;
        case rate_p2_load:
            gp[edx] = sextend16(value);
            break;
        case rate_p3_load:
            gp[eax] = sextend16(value);
            break;
        case current_tick_load:
        case uninit_index_local:
        case array_count:
        case array_max_count:
            gp[esi] = value;
            break;
        case globals_init_ptr:
        case data_ptr:
            gp[ecx] = value;
            break;
        case globals_init_active:
        case globals_loop_active:
        case entry_flags2_load:
            set_low_byte(gp[eax], value);
            break;
        case array_ptr_global:
        case uninit_array_local:
            gp[edi] = value;
            break;
        case globals_loop_ptr:
        case active_bits_ptr:
        case datum_size:
        case saved_tick_loop_load:
            gp[edx] = value;
            break;
        default:
            break;
        }
    }

    void stored(Access, std::uint32_t, std::uint32_t) {}

    std::uint32_t local(std::uint32_t offset) const { return this->gp[esp] + offset; }

    void open_frame() {
        this->gp[esp] = this->flags.minus(this->gp[esp], logic::frame_size, 4);
    }

    void push_ebx_ebp_esi() {
        auto &gp = this->gp;
        this->push(0x209f4cu, gp[ebx]);
        this->push(0x209f4du, gp[ebp]);
        this->push(0x209f4eu, gp[esi]);
    }

    std::uint32_t cvtsi_and_push_edi(std::uint32_t rate1) {
        this->s.xmm[0] = _mm_cvtsi32_ss(this->s.xmm[0], static_cast<std::int32_t>(sextend16(rate1)));
        this->push(0x209f56u, this->gp[edi]);
        return fp_math::u(_mm_cvtss_f32(this->s.xmm[0]));
    }

    void cvtsi_rate(std::uint32_t rate) {
        this->s.xmm[0] = _mm_cvtsi32_ss(this->s.xmm[0], static_cast<std::int32_t>(sextend16(rate)));
    }

    std::uint32_t mul_xmm0(std::uint32_t bits) {
        this->s.xmm[0] = ordered_mul_ss(this->s.xmm[0], _mm_set_ss(fp_math::f(bits)));
        return fp_math::u(_mm_cvtss_f32(this->s.xmm[0]));
    }

    std::uint32_t x87_round_f32(std::uint32_t bits) {
        auto &fp = this->s.fp;
        fp.push(fp_math::ext(fp_math::f(bits)));
        fp.status &= ~0x200u;
        const std::uint32_t result = physics_contact_runtime_detail::integer_spill(fp.st(0), fp.status);
        fp.pop();
        return result;
    }

    void prepare_signed_div(std::uint32_t value) {
        auto &gp = this->gp;
        gp[eax] = value;
        gp[edx] = static_cast<std::int32_t>(value) < 0 ? 0xffffffffu : 0u;
    }

    void signed_quotient(std::uint32_t pc, std::uint32_t divisor) {
        if (this->cursor) *this->cursor = pc;
        this->s.gp = this->gp;
        this->s.flags = this->flags;
        this->s.quotient(divisor, true);
        this->gp = this->s.gp;
        this->flags = this->s.flags;
    }

    bool phase1_due(std::uint32_t divisor) {
        signed_quotient(0x209fa8u, divisor);
        this->flags.logic(this->gp[edx], 4);
        if (!this->flags.zf) {
            this->reached(Branch::phase1_skip);
            return false;
        }
        this->reached(Branch::phase1_run);
        return true;
    }

    void call_phase1() {
        this->call(0x209fb0u, 0x209fb5u, 0x20a0b0u, [&](State &v) { direct_child(v, 0x20a0b0u); });
        this->call(0x209fb5u, 0x209fbau, 0x20a160u, [&](State &v) { direct_child(v, 0x20a160u); });
        this->call(0x209fbau, 0x209fbfu, 0x20a630u, [&](State &v) { direct_child(v, 0x20a630u); });
    }

    bool phase2_due(std::uint32_t divisor) {
        signed_quotient(0x209fc2u, divisor);
        this->flags.minus(this->gp[edx], logic::phase2_remainder_target, 4);
        if (!this->flags.zf) {
            this->reached(Branch::phase2_skip);
            return false;
        }
        this->reached(Branch::phase2_run);
        return true;
    }

    void call_phase2() {
        this->call(0x209fcbu, 0x209fd0u, 0x20a780u, [&](State &v) { direct_child(v, 0x20a780u); });
        this->call(0x209fd0u, 0x209fd5u, 0x20a9e0u, [&](State &v) { direct_child(v, 0x20a9e0u); });
    }

    bool is_active_init(std::uint32_t active_byte) {
        this->flags.logic(active_byte & 0xffu, 1);
        if (this->flags.zf) {
            this->reached(Branch::ai_inactive_init);
            return false;
        }
        this->reached(Branch::ai_active_init);
        return true;
    }

    std::uint32_t init_index_neg_one() {
        this->gp[esi] = this->flags.logic(this->gp[esi] | 0xffffffffu, 4);
        return this->gp[esi];
    }

    bool clear_record_and_is_active_loop(std::uint32_t active_byte) {
        this->gp[ebp] = this->flags.logic(0u, 4);
        this->flags.logic(active_byte & 0xffu, 1);
        if (this->flags.zf) {
            this->reached(Branch::ai_inactive_loop);
            return false;
        }
        this->reached(Branch::ai_active_loop);
        return true;
    }

    std::uint32_t advance_index(std::uint32_t prev) {
        this->gp[eax] = prev + 1u;
        return this->gp[eax];
    }

    bool index_nonnegative(std::uint32_t idx) {
        this->flags.logic(idx, 4);
        if (this->flags.sf != this->flags.of) {
            this->reached(Branch::index_negative);
            return false;
        }
        this->reached(Branch::index_nonnegative);
        return true;
    }

    bool index_below_limit(std::uint32_t idx, std::uint32_t limit) {
        this->flags.minus(idx, limit, 4);
        if (this->flags.sf == this->flags.of) {
            this->reached(Branch::past_limit);
            return false;
        }
        this->reached(Branch::within_limit);
        return true;
    }

    std::uint32_t prepare_bit_mask(std::uint32_t idx) {
        auto &gp = this->gp;
        gp[ecx] = idx;
        gp[ecx] = this->flags.logic(gp[ecx] & 0x1fu, 4);
        gp[ebx] = 1u;
        gp[ebx] = this->flags.shift(gp[ebx], gp[ecx] & 0xffu, 4);
        return gp[ebx];
    }

    std::uint32_t prepare_word_index(std::uint32_t idx) {
        auto &gp = this->gp;
        gp[ecx] = idx;
        gp[ecx] = this->flags.right(gp[ecx], 5u, 4, true);
        return gp[ecx];
    }

    bool bit_is_set(std::uint32_t word, std::uint32_t mask) {
        this->flags.logic(word & mask, 4);
        if (!this->flags.zf) {
            this->reached(Branch::bit_set);
            return true;
        }
        return false;
    }

    std::uint32_t increment_scan_index(std::uint32_t idx) {
        this->gp[eax] = this->flags.increment(idx, 4, false);
        return this->gp[eax];
    }

    bool scan_continues(std::uint32_t idx, std::uint32_t limit) {
        this->flags.minus(idx, limit, 4);
        if (this->flags.sf != this->flags.of) {
            this->reached(Branch::bit_clear_continue);
            return true;
        }
        this->reached(Branch::bits_exhausted);
        return false;
    }

    bool found_index_is_invalid(std::uint32_t idx) {
        this->flags.minus(idx, logic::invalid_index, 4);
        if (this->flags.zf) {
            this->reached(Branch::found_invalid);
            return true;
        }
        this->reached(Branch::found_valid);
        return false;
    }

    std::uint32_t compute_entry_ptr(std::uint32_t stride, std::uint32_t idx, std::uint32_t data) {
        auto &gp = this->gp;
        gp[edx] = this->flags.product(stride, idx);
        gp[edx] = this->flags.plus(gp[edx], data, 4);
        return gp[edx];
    }

    std::uint32_t compose_handle(std::uint32_t, std::uint32_t idx, std::uint32_t record) {
        auto &gp = this->gp;
        gp[ecx] = this->flags.shift(gp[ecx], 0x10u, 4);
        gp[esi] = idx;
        gp[ecx] = this->flags.logic(gp[ecx] | idx, 4);
        gp[ebp] = record;
        return gp[ecx];
    }

    std::uint32_t mark_exhausted_handle() {
        this->gp[ecx] = this->flags.logic(this->gp[ecx] | 0xffffffffu, 4);
        return this->gp[ecx];
    }

    std::uint32_t mask_handle_low16(std::uint32_t handle) {
        this->gp[ecx] = this->flags.logic(handle & 0xffffu, 4);
        return this->gp[ecx];
    }

    bool record_is_nonnull(std::uint32_t record) {
        this->flags.logic(record, 4);
        if (this->flags.zf) {
            this->reached(Branch::record_null_exit);
            return false;
        }
        this->reached(Branch::record_valid);
        return true;
    }

    void prepare_slot_div(std::uint32_t handle, std::uint32_t tick) {
        auto &gp = this->gp;
        gp[eax] = handle;
        gp[eax] = this->flags.logic(gp[eax] & 0xffffu, 4);
        gp[eax] = this->flags.plus(gp[eax], tick, 4);
        gp[edx] = static_cast<std::int32_t>(gp[eax]) < 0 ? 0xffffffffu : 0u;
    }

    bool slot_period3_due(std::uint32_t divisor) {
        signed_quotient(0x20a077u, divisor);
        this->flags.logic(this->gp[edx], 4);
        if (!this->flags.zf) {
            this->reached(Branch::period3_skip);
            return false;
        }
        this->reached(Branch::period3_hit);
        return true;
    }

    bool flags2_sign_set(std::uint32_t flags2) {
        this->flags.logic(flags2 & 0xffu, 1);
        if (!this->flags.sf) {
            this->reached(Branch::flags2_clear_skip);
            return false;
        }
        this->reached(Branch::flags2_set_call);
        return true;
    }

    void call_prop_update(std::uint32_t handle) {
        this->push(0x20a08eu, handle);
        this->call(0x20a08fu, 0x20a094u, 0x20b620u, [&](State &v) { direct_child(v, 0x20b620u); });
    }

    void finish_tail() {
        auto &gp = this->gp;
        gp[edi] = this->pop(0x20a099u);
        gp[esi] = this->pop(0x20a09au);
        gp[ebp] = this->pop(0x20a09bu);
        gp[ebx] = this->pop(0x20a09cu);
        gp[esp] = this->flags.plus(gp[esp], logic::frame_size, 4);
        if (this->cursor) *this->cursor = 0x20a0a0u;
        this->enter(0x20a0b0u, [&](State &v) { direct_child(v, 0x20a0b0u); });
    }

    void run() {
        Memory<Adapter> memory{*this};
        logic::tick_ai_props(memory, *this);
    }
};

template<class State, class Reference, class Direct>
bool bridge(State &s, Reference reference, Direct direct_child) {
    return run_owner(s, 0x209f40u, 0x20a0a0u, reference_mode(), verify_mode(), coverage(), summary(),
        reference, [&](State &v, std::uint32_t *cursor, Trace<State> *trace) {
            return Adapter<State, Direct>{v, cursor, trace, direct_child};
        });
}

} // namespace halo2::native_ai_prop_tick_update_detail
