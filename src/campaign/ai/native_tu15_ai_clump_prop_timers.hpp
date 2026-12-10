#pragma once
// Boundary adapter for AI clump and prop timer decay + root sweeps, 20A9E0
// (native_tu15_ai_clump_prop_timers_systems.hpp).
// No stack args; RET 0. Direct children: 20ACC0 (RET 8), 20AEA0 (RET 4).
// HALO2_REFERENCE_AI_CLUMP_PROP_TIMERS=1 restores the translated body.
// HALO2_VERIFY_AI_CLUMP_PROP_TIMERS=1 verifies native execution against it.
#include "campaign/ai/native_tu15_ai_clump_prop_timers_systems.hpp"
#include "gameplay/native_tu15_small_queries_common.hpp"
#include "physics/runtime/native_tu15_matrix_leaves.hpp"
#include "physics/runtime/physics_solver_internal.hpp"
#include "physics/runtime/physics_world_runtime_internal.hpp"
#include <iterator>

namespace halo2::native_ai_clump_prop_timers_detail {

using native_object_tick_detail::Trace;
using namespace native_object_tick_detail::boundary;
using native_small_queries_detail::flag;
using native_small_queries_detail::run_owner;
using native_small_queries_detail::VerifySummary;
using native_tu15_leaves::ordered_mul_ss;
namespace logic = halo2::native_ai_clump_prop_timers;
namespace fp_math = halo2::physics_step_detail;
using Access = logic::Access;

inline bool reference_mode() {
    static const bool value = flag("HALO2_REFERENCE_AI_CLUMP_PROP_TIMERS");
    return value;
}
inline bool verify_mode() {
    static const bool value = flag("HALO2_VERIFY_AI_CLUMP_PROP_TIMERS");
    return value;
}

enum Branch : unsigned {
    init_ai_enabled,
    init_ai_disabled,
    loop_ai_disabled,
    loop_ai_enabled,
    index_negative,
    index_ge_count,
    bit_clear_next,
    bit_set_found,
    found_invalid,
    entry_null_break,
    timer_nonpositive_skip,
    timer_positive_decay,
    owner_present_skip,
    owner_invalid_call_20acc0,
    clump_present_skip,
    clump_invalid_call_20aea0,
    branch_count,
};

inline std::atomic<std::uint64_t> &coverage() {
    static std::atomic<std::uint64_t> value{0};
    return value;
}
inline VerifySummary &summary() {
    static VerifySummary value{"AI clump prop timers"};
    return value;
}

inline constexpr std::uint32_t sites[]{
    // Pass 1
    0x20a9e0u, 0x20a9e5u, 0x20a9f3u, 0x20a9f9u, 0x20aa02u, 0x20aa06u,
    0x20aa0au, 0x20aa12u, 0x20aa18u, 0x20aa28u, 0x20aa2fu, 0x20aa43u,
    0x20aa4du, 0x20aa57u, 0x20aa5au, 0x20aa6au, 0x20aa71u, 0x20aa77u,
    0x20aa83u, 0x20aa89u, 0x20aa8du, 0x20aa91u, 0x20aa96u, 0x20aa96u,
    // Pass 2
    0x20aa9fu, 0x20aaa5u, 0x20aaacu, 0x20aab1u, 0x20aab5u, 0x20aac0u,
    0x20aac6u, 0x20aad3u, 0x20aadau, 0x20aadeu, 0x20aae5u, 0x20ab01u,
    0x20ab0bu, 0x20ab0fu, 0x20ab13u, 0x20ab16u, 0x20ab21u, 0x20ab25u,
    0x20ab28u, 0x20ab2eu, 0x20ab34u, 0x20ab3eu, 0x20ab49u, 0x20ab4fu,
    0x20ab5bu, 0x20ab61u, 0x20ab65u, 0x20ab69u, 0x20ab6eu, 0x20ab6eu,
    // Pass 3
    0x20ab77u, 0x20ab7du, 0x20ab84u, 0x20ab90u, 0x20ab96u, 0x20aba6u,
    0x20abadu, 0x20abc1u, 0x20abcbu, 0x20abd8u, 0x20abdbu, 0x20abe1u,
    0x20abf4u,
    // Pass 4
    0x20ac04u, 0x20ac0au, 0x20ac11u, 0x20ac16u, 0x20ac1au, 0x20ac22u,
    0x20ac28u, 0x20ac31u, 0x20ac38u, 0x20ac3cu, 0x20ac43u, 0x20ac57u,
    0x20ac61u, 0x20ac65u, 0x20ac68u, 0x20ac8fu, 0x20ac93u, 0x20ac96u,
    0x20ac9cu, 0x20aca5u, 0x20ac79u,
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
        case p1_globals_init:
        case p2_props_ptr_init:
        case p2_idx_load:
        case p2_max_count_load:
        case p4_props_ptr_init:
        case p4_idx_load:
        case p4_props_local_exh:
            gp[eax] = value;
            break;
        case p1_enabled_init:
            set_low_byte(gp[ecx], value);
            break;
        case p1_clumps_ptr_init:
        case p1_uninit_clumps_load:
        case p2_clumps_restore_exh:
        case p2_clumps_restore_found:
        case p3_clumps_ptr_init:
            gp[ebp] = value;
            break;
        case p1_uninit_idx_load:
        case p1_max_count_load:
        case p3_max_count_load:
        case p3_data_load:
        case p4_data_load:
            gp[ebx] = value;
            break;
        case p1_decay_scale_load:
            this->s.xmm[0] = _mm_set_ss(fp_math::f(value));
            break;
        case p1_globals_loop:
        case p1_stride_load:
        case p2_globals_loop:
        case p2_props_local_scan:
        case p2_stride_load:
        case p2_gametime_ptr:
        case p3_globals_init:
        case p3_stride_load:
        case p4_globals_loop:
        case p4_props_local_scan:
        case p4_max_count_load:
        case p4_props_local_found:
            gp[ecx] = value;
            break;
        case p1_enabled_loop:
        case p2_enabled_init:
        case p2_enabled_loop:
        case p3_enabled_init:
        case p3_enabled_loop:
        case p4_enabled_init:
        case p4_enabled_loop:
            set_low_byte(gp[eax], value);
            break;
        case p1_count_load:
        case p2_count_load:
        case p2_data_load:
        case p3_count_load:
        case p4_bits_ptr_load:
            gp[esi] = value;
            break;
        case p1_bits_ptr_load:
        case p1_data_load:
        case p1_gametime_ptr:
        case p2_globals_init:
        case p2_bits_ptr_load:
        case p2_props_local_exh:
        case p2_props_local_found:
        case p3_globals_loop:
        case p3_bits_ptr_load:
        case p4_globals_init:
        case p4_stride_load:
            gp[edx] = value;
            break;
        case p1_tick_rate_load:
            gp[eax] = sextend16(value);
            break;
        case p1_delta_i16_load:
            set_low_word(gp[ecx], value);
            break;
        case p2_tick_rate_load:
        case p3_salt_load:
            gp[edx] = sextend16(value);
            break;
        case p2_delta_i16_load:
            set_low_word(gp[eax], value);
            break;
        case p4_count_load:
            gp[edi] = value;
            break;
        case p4_salt_load:
            gp[ecx] = sextend16(value);
            break;
        default:
            break;
        }
    }

    void stored(Access, std::uint32_t, std::uint32_t) {}

    std::uint32_t local(std::uint32_t offset) const { return this->gp[esp] + offset; }

    void open_frame_and_save_regs(std::uint32_t enabled) {
        auto &gp = this->gp;
        gp[esp] = this->flags.minus(gp[esp], logic::frame_size, 4);
        this->flags.logic(enabled & 0xffu, 1);
        this->push(0x20a9edu, gp[ebx]);
        this->push(0x20a9eeu, gp[ebp]);
        this->push(0x20a9efu, gp[esi]);
        this->push(0x20a9f0u, gp[edi]);
    }

    bool init_enabled() {
        if (this->flags.zf) {
            this->reached(Branch::init_ai_disabled);
            return false;
        }
        this->reached(Branch::init_ai_enabled);
        return true;
    }

    bool pass_init_enabled(std::uint32_t enabled) {
        this->flags.logic(enabled & 0xffu, 1);
        return init_enabled();
    }

    void init_ebx_minus_one() {
        this->gp[ebx] = this->flags.logic(this->gp[ebx] | logic::invalid_handle, 4);
    }

    bool p1_enabled_check(std::uint32_t enabled) {
        this->gp[edi] = this->flags.logic(0u, 4);
        this->flags.logic(enabled & 0xffu, 1);
        if (this->flags.zf) {
            this->reached(Branch::loop_ai_disabled);
            return false;
        }
        this->reached(Branch::loop_ai_enabled);
        return true;
    }

    bool p2_enabled_check(std::uint32_t enabled) { return p1_enabled_check(enabled); }
    bool p3_enabled_check(std::uint32_t enabled) { return p1_enabled_check(enabled); }

    bool p4_enabled_check(std::uint32_t enabled) {
        this->gp[edx] = this->flags.logic(0u, 4);
        this->flags.logic(enabled & 0xffu, 1);
        if (this->flags.zf) {
            this->reached(Branch::loop_ai_disabled);
            return false;
        }
        this->reached(Branch::loop_ai_enabled);
        return true;
    }

    std::uint32_t p1_next_index() {
        this->gp[eax] = this->gp[ebx] + 1u;
        return this->gp[eax];
    }

    std::uint32_t p3_next_index() { return p1_next_index(); }

    std::uint32_t inc_index(std::uint32_t idx) {
        this->gp[eax] = this->flags.increment(idx, 4, false);
        return this->gp[eax];
    }

    bool index_is_negative(std::uint32_t idx) {
        this->flags.logic(idx, 4);
        if (this->flags.sf != this->flags.of) {
            this->reached(Branch::index_negative);
            return true;
        }
        return false;
    }

    bool index_is_negative_sf(std::uint32_t) {
        if (this->flags.sf) {
            this->reached(Branch::index_negative);
            return true;
        }
        return false;
    }

    bool index_lt_count(std::uint32_t idx, std::uint32_t cnt) {
        this->flags.minus(idx, cnt, 4);
        if (this->flags.sf == this->flags.of) {
            this->reached(Branch::index_ge_count);
            return false;
        }
        return true;
    }

    bool index_lt_count_edi(std::uint32_t idx, std::uint32_t cnt) { return index_lt_count(idx, cnt); }

    std::uint32_t p1_bit_word_addr(std::uint32_t bits, std::uint32_t idx) {
        auto &gp = this->gp;
        gp[ecx] = idx;
        gp[ecx] = this->flags.logic(gp[ecx] & 0x1fu, 4);
        gp[ebx] = 1u;
        gp[ebx] = this->flags.shift(gp[ebx], gp[ecx] & 0xffu, 4);
        gp[ecx] = idx;
        gp[ecx] = this->flags.right(gp[ecx], 5u, 4, true);
        return bits + gp[ecx] * 4u;
    }

    std::uint32_t p2_bit_word_addr(std::uint32_t bits, std::uint32_t idx) {
        auto &gp = this->gp;
        gp[ecx] = idx;
        gp[ecx] = this->flags.logic(gp[ecx] & 0x1fu, 4);
        gp[ebp] = 1u;
        gp[ebp] = this->flags.shift(gp[ebp], gp[ecx] & 0xffu, 4);
        gp[ecx] = idx;
        gp[ecx] = this->flags.right(gp[ecx], 5u, 4, true);
        return bits + gp[ecx] * 4u;
    }

    std::uint32_t p3_bit_word_addr(std::uint32_t bits, std::uint32_t idx) { return p1_bit_word_addr(bits, idx); }
    std::uint32_t p4_bit_word_addr(std::uint32_t bits, std::uint32_t idx) { return p1_bit_word_addr(bits, idx); }

    bool bit_set_ebx(std::uint32_t word) {
        this->flags.logic(word & this->gp[ebx], 4);
        if (!this->flags.zf) {
            this->reached(Branch::bit_set_found);
            return true;
        }
        this->reached(Branch::bit_clear_next);
        return false;
    }

    bool bit_set_ebp(std::uint32_t word) {
        this->flags.logic(word & this->gp[ebp], 4);
        if (!this->flags.zf) {
            this->reached(Branch::bit_set_found);
            return true;
        }
        this->reached(Branch::bit_clear_next);
        return false;
    }

    std::uint32_t inc_and_cmp_count(std::uint32_t idx, std::uint32_t cnt) {
        auto &gp = this->gp;
        gp[eax] = this->flags.increment(idx, 4, false);
        this->flags.minus(gp[eax], cnt, 4);
        return gp[eax];
    }

    std::uint32_t inc_and_cmp_count_edi(std::uint32_t idx, std::uint32_t cnt) { return inc_and_cmp_count(idx, cnt); }

    bool scan_continues() const { return this->flags.sf != this->flags.of; }

    bool found_is_invalid(std::uint32_t idx) {
        this->flags.minus(idx, logic::invalid_handle, 4);
        if (this->flags.zf) {
            this->reached(Branch::found_invalid);
            return true;
        }
        return false;
    }

    std::uint32_t mul_stride_ecx(std::uint32_t stride, std::uint32_t idx) {
        this->gp[ecx] = this->flags.product(stride, idx);
        return this->gp[ecx];
    }

    std::uint32_t mul_stride_edx(std::uint32_t stride, std::uint32_t idx) {
        this->gp[edx] = this->flags.product(stride, idx);
        return this->gp[edx];
    }

    std::uint32_t p1_entry_ptr(std::uint32_t stride, std::uint32_t data, std::uint32_t idx) {
        auto &gp = this->gp;
        gp[ecx] = this->flags.product(stride, idx);
        gp[ecx] = this->flags.plus(gp[ecx], data, 4);
        gp[ebx] = idx;
        gp[edi] = gp[ecx];
        return gp[edi];
    }

    std::uint32_t p2_add_data_and_set_edi(std::uint32_t scaled, std::uint32_t data) {
        auto &gp = this->gp;
        gp[ecx] = this->flags.plus(scaled, data, 4);
        gp[edi] = gp[ecx];
        return gp[edi];
    }

    bool p1_has_entry(std::uint32_t entry) {
        this->flags.logic(entry, 4);
        if (this->flags.zf) {
            this->reached(Branch::entry_null_break);
            return false;
        }
        return true;
    }

    bool p2_has_entry(std::uint32_t entry) { return p1_has_entry(entry); }
    bool p3_has_entry(std::uint32_t entry) { return p1_has_entry(entry); }

    bool timer_positive(std::uint32_t timer) {
        this->flags.minus(timer & 0xffffu, 0u, 2);
        if (this->flags.zf || (this->flags.sf != this->flags.of)) {
            this->reached(Branch::timer_nonpositive_skip);
            return false;
        }
        this->reached(Branch::timer_positive_decay);
        return true;
    }

    std::uint32_t sextend_rate_eax(std::uint32_t) const { return this->gp[eax]; }
    std::uint32_t sextend_rate_edx(std::uint32_t) const { return this->gp[edx]; }

    std::uint32_t scale_rate_xmm1(std::uint32_t rate) {
        auto &x = this->s.xmm;
        x[1] = _mm_cvtsi32_ss(x[1], static_cast<std::int32_t>(rate));
        x[1] = ordered_mul_ss(x[1], x[0]);
        return fp_math::u(_mm_cvtss_f32(x[1]));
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

    std::uint32_t sub_u16(std::uint32_t cur, std::uint32_t delta) {
        return this->flags.minus(cur & 0xffffu, delta & 0xffffu, 2);
    }

    std::uint32_t p3_build_handle_and_ptr(std::uint32_t off, std::uint32_t data, std::uint32_t,
                                          std::uint32_t idx, std::uint32_t &handle_out) {
        auto &gp = this->gp;
        gp[ecx] = this->flags.plus(off, data, 4);
        gp[edx] = this->flags.shift(gp[edx], 0x10u, 4);
        gp[ebx] = idx;
        gp[edx] = this->flags.logic(gp[edx] | idx, 4);
        gp[edi] = gp[ecx];
        handle_out = gp[edx];
        return gp[edi];
    }

    void p3_exhausted_handle() {
        this->gp[edx] = this->flags.logic(this->gp[edx] | logic::invalid_handle, 4);
    }

    bool owner_is_invalid(std::uint32_t owner) {
        this->flags.minus(owner, logic::invalid_handle, 4);
        if (!this->flags.zf) {
            this->reached(Branch::owner_present_skip);
            return false;
        }
        this->reached(Branch::owner_invalid_call_20acc0);
        return true;
    }

    void call_20acc0(std::uint32_t handle) {
        this->push(0x20abfau, logic::invalid_handle);
        this->push(0x20abfcu, handle);
        this->call(0x20abfdu, 0x20ac02u, 0x20acc0u, [&](State &v) { direct_child(v, 0x20acc0u); });
    }

    std::uint32_t p4_add_data_and_shift_salt(std::uint32_t off, std::uint32_t data, std::uint32_t) {
        auto &gp = this->gp;
        gp[edx] = this->flags.plus(off, data, 4);
        gp[ecx] = this->flags.shift(gp[ecx], 0x10u, 4);
        return gp[edx];
    }

    void p4_or_idx_into_handle(std::uint32_t idx) {
        this->gp[ecx] = this->flags.logic(this->gp[ecx] | idx, 4);
    }

    void p4_exhausted_handle() {
        this->gp[ecx] = this->flags.logic(this->gp[ecx] | logic::invalid_handle, 4);
    }

    std::uint32_t p4_mask_slot_and_check_entry(std::uint32_t entry) {
        auto &gp = this->gp;
        gp[ecx] = this->flags.logic(gp[ecx] & 0xffffu, 4);
        this->flags.logic(entry, 4);
        return gp[ecx];
    }

    bool p4_has_entry() {
        if (this->flags.zf) {
            this->reached(Branch::entry_null_break);
            return false;
        }
        return true;
    }

    bool clump_handle_is_invalid(std::uint32_t clump_h) {
        this->flags.minus(clump_h, logic::invalid_handle, 4);
        if (!this->flags.zf) {
            this->reached(Branch::clump_present_skip);
            return false;
        }
        this->reached(Branch::clump_invalid_call_20aea0);
        return true;
    }

    void call_20aea0(std::uint32_t slot_arg) {
        auto &gp = this->gp;
        this->push(0x20ac7fu, slot_arg);
        gp[eax] = this->flags.logic(gp[eax] | logic::invalid_handle, 4);
        this->call(0x20ac83u, 0x20ac88u, 0x20aea0u, [&](State &v) { direct_child(v, 0x20aea0u); });
    }

    void finish() {
        auto &gp = this->gp;
        gp[edi] = this->pop(0x20acadu);
        gp[esi] = this->pop(0x20acaeu);
        gp[ebp] = this->pop(0x20acafu);
        gp[ebx] = this->pop(0x20acb0u);
        gp[esp] = this->flags.plus(gp[esp], logic::frame_size, 4);
        this->ret(0x20acb4u, 0u);
        this->publish(0x20acb4u);
    }

    void run() {
        Memory<Adapter> memory{*this};
        logic::update_clump_and_prop_timers(memory, *this);
    }
};

template<class State, class Reference, class Direct>
bool bridge(State &s, Reference reference, Direct direct_child) {
    return run_owner(s, 0x20a9e0u, 0x20acb4u, reference_mode(), verify_mode(), coverage(), summary(),
        reference, [&](State &v, std::uint32_t *cursor, Trace<State> *trace) {
            return Adapter<State, Direct>{v, cursor, trace, direct_child};
        });
}

} // namespace halo2::native_ai_clump_prop_timers_detail
