#pragma once
// Thin ABI boundary for native TU1.5 object function input evaluator (BEC50).
// Stack args [ESP+4]=obj_handle, [ESP+8]=symbol_id, [ESP+12]=out_val*, [ESP+16]=out_active* (RET 16).
// Direct children: 15B2D0 (RET 4), BAC00 (RET 4), BE9A0 (RET 4), BEAA0 (RET 0),
// BEB00 (RET 0), BEB40 (RET 0), BEB90 (RET 0), BEBE0 (RET 0), C1F90 (RET 4), C3910 (RET 0).
// HALO2_REFERENCE_OBJECT_FUNCTION_INPUT_EVAL=1 restores the translated body.
// HALO2_VERIFY_OBJECT_FUNCTION_INPUT_EVAL=1 verifies native execution against it.
#include "gameplay/native_tu15_small_queries_common.hpp"
#include "gameplay/objects/native_tu15_object_function_input_eval_systems.hpp"
#include "physics/runtime/native_tu15_matrix_leaves.hpp"
#include "physics/runtime/native_tu15_world_leaves.hpp"
#include <atomic>
#include <cmath>
#include <cstdint>
#include <iterator>

namespace halo2::native_object_function_input_eval_detail {

using native_object_tick_detail::Trace;
using namespace native_object_tick_detail::boundary;
using native_small_queries_detail::flag;
using native_small_queries_detail::run_owner;
using native_small_queries_detail::VerifySummary;
using native_tu15_leaves::ordered_mul_ss;
using native_world_leaves_detail::ordered_add_ss;
namespace logic = halo2::native_object_function_input_eval;
namespace fp_math = halo2::physics_step_detail;
using Access = logic::Access;
using Kept = logic::Kept;

inline bool reference_mode() {
    static const bool value = flag("HALO2_REFERENCE_OBJECT_FUNCTION_INPUT_EVAL");
    return value;
}
inline bool verify_mode() {
    static const bool value = flag("HALO2_VERIFY_OBJECT_FUNCTION_INPUT_EVAL");
    return value;
}

inline long double x87_fpatan(long double y, long double x) {
    long double result;
    asm volatile("fldt %1\n\tfldt %2\n\tfpatan\n\tfstpt %0"
        : "=m"(result) : "m"(y), "m"(x) : "st");
    return result;
}

enum Branch : unsigned {
    sym_lcg_random,
    sym_const_one,
    sym_const_zero,
    sym_flag_10a_zero,
    sym_flag_10a_set,
    sym_bac00_eps_one,
    sym_bac00_atan,
    sym_region_zero_total,
    sym_region_neg_clamp,
    sym_region_hi_clamp,
    sym_region_in_range,
    sym_bebe0,
    sym_beaa0,
    sym_beb00,
    sym_beb40,
    sym_beb90,
    sym_field_ec,
    sym_field_f0,
    sym_be9a0_direct,
    sym_field_f0_sub1,
    sym_c3910,
    sym_alive_15b_zero,
    sym_alive_f0_nonzero,
    sym_alive_f0_zero,
    sym_field_f8,
    sym_field_f4,
    sym_timer_70,
    sym_timer_74,
    sym_timer_78,
    sym_timer_7c,
    sym_unknown,
    clamp_below_zero,
    clamp_above_one,
    clamp_in_range,
    exit_force,
    exit_pos,
    exit_zero,
    branch_count,
};

inline std::atomic<std::uint64_t> &coverage() {
    static std::atomic<std::uint64_t> value{0};
    return value;
}
inline VerifySummary &summary() {
    static VerifySummary value{"Object function input eval"};
    return value;
}

inline constexpr std::uint32_t sites[]{
    0xbec51u, 0xbec55u, 0xbec5bu, 0xbec6du, 0xbec71u, 0xbec7fu, 0xbec84u, 0xbecd5u,
    0xbecf4u, 0xbecf9u, 0xbed09u, 0xbed0cu, 0xbed12u, 0xbed15u, 0xbed1bu, 0xbed1fu,
    0xbed2au, 0xbed32u, 0xbed72u, 0xbed74u, 0xbed82u, 0xbed86u, 0xbed92u, 0xbed96u,
    0xbeda1u, 0xbee1eu, 0xbee41u, 0xbee5fu, 0xbee63u, 0xbee69u, 0xbee6fu, 0xbee75u,
    0xbee79u, 0xbeebfu, 0xbeeccu, 0xbeed2u, 0xbeed8u, 0xbeee9u, 0xbef04u, 0xbef19u,
    0xbef4cu, 0xbef56u, 0xbef63u, 0xbef6bu, 0xbef93u, 0xbef99u, 0xbefa0u, 0xbefa6u,
    0xbefadu, 0xbefb2u, 0xbefdcu, 0xbefe6u, 0xbefebu, 0xbeffau, 0xbf00au, 0xbf011u,
    0xbf018u, 0xbf01cu, 0xbf020u, 0xbf02cu, 0xbf035u, 0xbf037u, 0xbf03fu, 0xbf045u,
    0xbf047u,
};
static_assert(std::size(sites) == unsigned(Access::count));

inline __m128 scalar(std::uint32_t bits) { return _mm_set_ss(fp_math::f(bits)); }
inline std::uint32_t sx8(std::uint32_t v) { return std::uint32_t(std::int32_t(std::int8_t(v))); }

template<class State, class Direct, class SymbolFn>
struct Adapter : Port<State> {
    Direct &direct;
    SymbolFn &symbol_fn;

    Adapter(State &state, std::uint32_t *cursor, Trace<State> *trace, Direct &dir, SymbolFn &sym)
        : Port<State>(state, cursor, trace, {}), direct(dir), symbol_fn(sym) {}

    std::uint32_t instruction(Access access, std::uint32_t) const { return sites[unsigned(access)]; }

    void loaded(Access access, std::uint32_t, std::uint32_t value) {
        auto &gp = this->gp;
        using enum Access;
        switch (access) {
        case arg_symbol_id:
        case tags_table:
        case model_tag_def:
        case model_region_total:
        case timers_ptr_78:
        case timers_ptr_7c: gp[eax] = value; break;
        case arg_obj_handle:
        case world_state_ptr:
        case obj_tag_handle:
        case model_tag_handle:
        case obj_field_13c:
        case timers_ptr_74:
        case arg_out_val_ptr:
        case arg_out_active_pos:
        case arg_out_active_zero: gp[ecx] = value; break;
        case objects_table:
        case objects_data:
        case world_state_1c:
        case obj_tag_def:
        case game_engine_ptr:
        case timers_ptr_70:
        case arg_out_active_force: gp[edx] = value; break;
        case obj_entry: gp[esi] = value; break;
        case obj_region_byte_b1: gp[ecx] = sx8(value); break;
        case obj_flag_10a:
        case load_found_force:
        case load_found_pos:
        case load_found_zero: set_low_byte(gp[eax], value); break;
        case obj_type_byte_aa: set_low_byte(gp[ecx], value); break;
        default: break;
        }
    }
    void stored(Access, std::uint32_t, std::uint32_t) {}

    std::uint32_t slot(std::uint32_t offset) const { return this->gp[esp] + offset; }
    std::uint32_t xmm_bits(unsigned reg) const { return fp_math::u(_mm_cvtss_f32(this->s.xmm[reg])); }

    void refresh(Kept &kept) {
        auto &gp = this->gp;
        kept.force_active_ebx = gp[ebx];
        kept.obj_ptr = gp[esi];
    }

    void call_dir(std::uint32_t pc, std::uint32_t target, Kept &kept) {
        this->call(pc, pc + 5u, target, [&](State &v) { direct(v, target); });
        refresh(kept);
    }

    void save_ecx() { this->push(0xbec50u, this->gp[ecx]); }

    std::uint32_t prepare_obj_and_save_ebx_esi(std::uint32_t obj_h) {
        auto &gp = this->gp;
        this->s.xmm[2] = _mm_xor_ps(this->s.xmm[2], this->s.xmm[2]);
        gp[eax] = this->flags.logic(obj_h & logic::handle_mask, 4);
        this->push(0xbec68u, gp[ebx]);
        gp[eax] = gp[eax] * 3u;
        this->push(0xbec6cu, gp[esi]);
        return gp[eax];
    }

    void init_and_compare_root(std::uint32_t sym_id) {
        auto &gp = this->gp;
        set_low_byte(gp[ebx], this->flags.logic(0u, 1));
        this->flags.minus(sym_id, symbol_fn(this->s.memory, 0xbec77u, 0xf0005aau), 4);
        this->s.xmm[0] = this->s.xmm[2];
    }

    bool root_greater() const { return !this->flags.zf && (this->flags.sf == this->flags.of); }
    bool root_equal() {
        if (this->flags.zf) { this->reached(sym_lcg_random); return true; }
        return false;
    }

    int cmp_sym(std::uint32_t pc, std::uint32_t orig) {
        this->flags.minus(this->gp[eax], symbol_fn(this->s.memory, pc, orig), 4);
        if (this->flags.zf) {
            if (pc == 0xbee1eu || pc == 0xbede2u) this->reached(sym_field_ec);
            else if (pc == 0xbee36u) this->reached(sym_field_f0);
            else if (pc == 0xbee84u) this->reached(sym_field_f0_sub1);
            else if (pc == 0xbeeb4u) this->reached(sym_field_f8);
            else if (pc == 0xbef33u) this->reached(sym_field_f4);
            else if (pc == 0xbef75u) this->reached(sym_timer_78);
            else if (pc == 0xbefb9u) this->reached(sym_timer_7c);
            else if (pc == 0xbecb4u || pc == 0xbeeadu) this->reached(sym_const_one);
            else if (pc == 0xbecbfu) this->reached(sym_const_zero);
            return 0;
        }
        return (this->flags.sf == this->flags.of) ? 1 : -1;
    }

    bool cmp_imm_le(std::uint32_t imm) {
        this->flags.minus(this->gp[eax], imm, 4);
        return this->flags.zf || (this->flags.sf != this->flags.of);
    }

    int mid_sub_chain() {
        auto &gp = this->gp;
        gp[eax] = this->flags.minus(gp[eax], symbol_fn(this->s.memory, 0xbedebu, 0xa0006b9u), 4);
        if (this->flags.zf) { this->reached(sym_const_one); return 0; }
        gp[eax] = this->flags.minus(gp[eax], 0x1fffffeu, 4);
        if (this->flags.zf) return 1;
        gp[eax] = this->flags.increment(gp[eax], 4, true);
        if (this->flags.zf) return 2;
        this->reached(sym_unknown);
        return 3;
    }

    int high_sub_chain() {
        auto &gp = this->gp;
        gp[edx] = gp[eax];
        gp[edx] = this->flags.minus(gp[edx], symbol_fn(this->s.memory, 0xbef80u, 0x180005fcu), 4);
        if (this->flags.zf) return 0;
        gp[edx] = this->flags.minus(gp[edx], symbol_fn(this->s.memory, 0xbef88u, 0x200011eu), 4);
        if (this->flags.zf) { this->reached(sym_timer_70); return 1; }
        gp[edx] = this->flags.increment(gp[edx], 4, true);
        if (this->flags.zf) { this->reached(sym_timer_74); return 2; }
        this->reached(sym_unknown);
        return 3;
    }

    void call_zero_xmm2(std::uint32_t pc, std::uint32_t target, Kept &kept) {
        if (target == 0xbeb00u) this->reached(sym_beb00);
        else if (target == 0xbeb40u) this->reached(sym_beb40);
        else if (target == 0xbeb90u) this->reached(sym_beb90);
        else if (target == 0xbebe0u) this->reached(sym_bebe0);
        else if (target == 0xc3910u) this->reached(sym_c3910);
        call_dir(pc, target, kept);
        this->s.xmm[2] = _mm_xor_ps(this->s.xmm[2], this->s.xmm[2]);
    }

    void call_beaa0(Kept &kept) {
        this->reached(sym_beaa0);
        call_dir(0xbed5bu, 0xbeaa0u, kept);
    }

    void call_be9a0(Kept &kept) {
        auto &gp = this->gp;
        this->reached(sym_be9a0_direct);
        gp[edx] = gp[esp] + 0x08u;
        this->push(0xbefd6u, gp[edx]);
        call_dir(0xbefd7u, 0xbe9a0u, kept);
    }

    void set_force_from_al(Kept &kept) {
        set_low_byte(this->gp[ebx], this->gp[eax] & 0xffu);
        kept.force_active_ebx = this->gp[ebx];
    }

    std::uint32_t call_bac00(Kept &kept) {
        auto &gp = this->gp;
        this->push(0xbecebu, 0u);
        gp[eax] = gp[ecx];
        call_dir(0xbecefu, 0xbac00u, kept);
        return gp[eax];
    }

    void push_x87(std::uint32_t bits) { this->s.fp.push(fp_math::ext(fp_math::f(bits))); }
    void push_abs_x87(std::uint32_t bits) {
        auto &fp = this->s.fp;
        fp.push(fp_math::ext(fp_math::f(bits)));
        fp.st(0) = std::fabs(fp.st(0));
    }

    bool vel_within_eps(std::uint32_t eps) {
        auto &fp = this->s.fp;
        fp.push(fp_math::ext(fp_math::f(eps)));
        this->s.flags = this->flags;
        this->s.compare_and_pop(fp.st(1));
        this->flags = this->s.flags;
        fp.pop();
        if (this->flags.cf || this->flags.zf) { this->reached(sym_bac00_eps_one); return true; }
        this->reached(sym_bac00_atan);
        return false;
    }

    void fpatan_and_push_edx(std::uint32_t ws1c) {
        auto &fp = this->s.fp;
        fp.st(1) = x87_fpatan(fp.st(1), fp.st(0));
        fp.pop();
        this->push(0xbed1au, ws1c);
    }

    std::uint32_t spill_pop_x87() {
        const auto bits = fp_math::u(fp_math::spill(this->s.fp.st(0)));
        this->s.fp.pop();
        return bits;
    }

    void call_c1f90(Kept &kept) { call_dir(0xbed25u, 0xc1f90u, kept); }

    void set_xmm0(std::uint32_t b) { this->s.xmm[0] = scalar(b); }
    void sub_xmm0(std::uint32_t b) { this->s.xmm[0] = _mm_sub_ss(this->s.xmm[0], scalar(b)); }
    void mul_xmm0(std::uint32_t b) { this->s.xmm[0] = ordered_mul_ss(this->s.xmm[0], scalar(b)); }
    void add_xmm0_and_zero_xmm2(std::uint32_t b) {
        this->s.xmm[0] = ordered_add_ss(this->s.xmm[0], scalar(b));
        this->s.xmm[2] = _mm_xor_ps(this->s.xmm[2], this->s.xmm[2]);
    }

    std::uint32_t tag_off_ecx(std::uint32_t h) {
        auto &gp = this->gp;
        gp[ecx] = this->flags.logic(h & logic::handle_mask, 4);
        return gp[ecx] = this->flags.shift(gp[ecx], 4u, 4);
    }

    bool region_total_positive(std::uint32_t total) {
        this->flags.logic(total & total, 4);
        if (this->flags.zf || (this->flags.sf != this->flags.of)) {
            this->reached(sym_region_zero_total);
            return false;
        }
        return true;
    }

    void compute_region_ratio(std::uint32_t, std::uint32_t total) {
        auto &gp = this->gp;
        auto &x = this->s.xmm;
        gp[ecx] = this->flags.increment(gp[ecx], 4, false);
        if (this->flags.sf) {
            this->reached(sym_region_neg_clamp);
            gp[ecx] = this->flags.logic(0u, 4);
        } else {
            this->flags.minus(gp[ecx], total, 4);
            if (!this->flags.zf && (this->flags.sf == this->flags.of)) {
                this->reached(sym_region_hi_clamp);
                gp[ecx] = total;
            } else {
                this->reached(sym_region_in_range);
            }
        }
        x[0] = _mm_cvtsi32_ss(x[0], std::int32_t(gp[ecx]));
        x[1] = _mm_cvtsi32_ss(x[1], std::int32_t(total));
        x[0] = _mm_div_ss(x[0], x[1]);
    }

    std::uint32_t compute_lcg_u16() {
        auto &gp = this->gp;
        gp[ecx] = this->flags.product(gp[ecx], 0x19660du);
        gp[ecx] = this->flags.plus(gp[ecx], 0x3c6ef35fu, 4);
        gp[ecx] = this->flags.right(gp[ecx], 0x10u, 4, false);
        this->flags.logic(gp[ecx] & gp[ecx], 4);
        return gp[ecx];
    }

    bool push_lcg_needs_fixup(std::uint32_t val) {
        this->s.fp.push(static_cast<long double>(std::int32_t(val)));
        return this->flags.sf != this->flags.of;
    }

    void add_x87(std::uint32_t bits) {
        auto &top = this->s.fp.st(0);
        top = fp_math::add(top, fp_math::ext(fp_math::f(bits)));
    }
    void mul_x87(std::uint32_t bits) {
        auto &top = this->s.fp.st(0);
        top = fp_math::mul(top, fp_math::ext(fp_math::f(bits)));
    }

    bool game_mode_is_2(std::uint32_t m) { this->flags.minus(m, 2u, 4); return this->flags.zf; }

    bool type_bit_in_01(std::uint32_t otype) {
        auto &gp = this->gp;
        gp[eax] = 1u;
        gp[eax] = this->flags.shift(gp[eax], otype & 0xffu, 4);
        this->flags.logic((gp[eax] & 0xffu) & 3u, 1);
        return !this->flags.zf;
    }

    bool field_13c_valid(std::uint32_t v) { this->flags.minus(v, logic::none, 4); return !this->flags.zf; }

    bool call_15b2d0_nonpos(Kept &kept) {
        this->push(0xbeef4u, 2u);
        call_dir(0xbeef6u, 0x15b2d0u, kept);
        this->flags.scalar_compare(this->s.xmm[0], this->s.xmm[2], false);
        if (this->flags.cf || this->flags.zf) { this->reached(sym_alive_15b_zero); return true; }
        return false;
    }

    bool alive_val_is_nonzero(std::uint32_t bits) {
        this->s.xmm[0] = scalar(bits);
        this->flags.scalar_compare(this->s.xmm[0], this->s.xmm[2], true);
        const auto ah = (this->flags.bits() | 2u) & 0xffu;
        this->gp[eax] = (this->gp[eax] & 0xffff00ffu) | (ah << 8u);
        this->flags.logic(ah & 0x44u, 1);
        const bool nz = this->flags.pf;
        this->reached(nz ? sym_alive_f0_nonzero : sym_alive_f0_zero);
        return nz;
    }

    bool flag_10a_bit2_zero(std::uint32_t b) {
        auto &gp = this->gp;
        set_low_byte(gp[eax], this->flags.right(b & 0xffu, 2u, 1, false));
        this->flags.logic((gp[eax] & 0xffu) & 1u, 1);
        const bool z = this->flags.zf;
        this->reached(z ? sym_flag_10a_zero : sym_flag_10a_set);
        return z;
    }

    bool val_below_zero() {
        this->flags.scalar_compare(this->s.xmm[2], this->s.xmm[0], false);
        if (!this->flags.cf && !this->flags.zf) { this->reached(clamp_below_zero); return true; }
        return false;
    }

    void set_xmm0_from_xmm2() { this->s.xmm[0] = this->s.xmm[2]; }

    void clamp_above_one(std::uint32_t one) {
        auto &x = this->s.xmm;
        x[1] = scalar(one);
        this->flags.scalar_compare(x[0], x[1], false);
        if (!this->flags.cf && !this->flags.zf) {
            this->reached(Branch::clamp_above_one);
            x[0] = x[1];
        } else {
            this->reached(Branch::clamp_in_range);
        }
    }

    void pop_esi_and_test_force(Kept &kept) {
        this->gp[esi] = this->pop(0xbf00eu);
        this->test8(kept.force_active_ebx);
    }

    bool pop_ebx_and_is_force() {
        this->gp[ebx] = this->pop(0xbf015u);
        return !this->flags.zf;
    }

    bool val_above_zero_exit() {
        this->flags.scalar_compare(this->s.xmm[0], this->s.xmm[2], false);
        return !this->flags.cf && !this->flags.zf;
    }

    std::uint32_t set_eax_1() { return this->gp[eax] = 1u; }
    std::uint32_t clear_eax() { return this->gp[eax] = this->flags.logic(0u, 4); }

    void finish_force() {
        this->reached(exit_force);
        this->gp[ecx] = this->pop(0xbf023u);
        this->ret(0xbf024u, 16u);
        this->publish(0xbf024u);
    }

    void finish_pos() {
        this->reached(exit_pos);
        this->gp[ecx] = this->pop(0xbf03bu);
        this->ret(0xbf03cu, 16u);
        this->publish(0xbf03cu);
    }

    void finish_zero() {
        this->reached(exit_zero);
        this->gp[ecx] = this->pop(0xbf04bu);
        this->ret(0xbf04cu, 16u);
        this->publish(0xbf04cu);
    }

    void run() {
        Memory<Adapter> memory{*this};
        logic::eval_object_function_input(memory, *this);
    }
};

template<class State, class Reference, class Direct, class SymbolFn>
bool bridge(State &state, Reference reference, Direct direct, SymbolFn symbol_fn) {
    return run_owner(state, 0xbec50u, 0xbf04cu, reference_mode(), verify_mode(), coverage(), summary(), reference,
        [&](State &v, std::uint32_t *cursor, Trace<State> *trace) {
            return Adapter<State, Direct, SymbolFn>{v, cursor, trace, direct, symbol_fn};
        });
}

} // namespace halo2::native_object_function_input_eval_detail
