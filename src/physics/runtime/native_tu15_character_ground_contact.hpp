#pragma once
// Thin ABI boundary for native TU1.5 character ground-contact evaluator (1F9C80).
// EDI = input_ctx, stack args [ESP+4] = phys_state, [ESP+8] = out_ctx (RET 8).
// Direct children: 122B60 (RET 0), 1FA510 (RET 24).
// Dispatched children: 1D9EC0 (RET 0), 1FA0B0 (RET 0).
// HALO2_REFERENCE_CHARACTER_GROUND_CONTACT=1 restores the translated body.
// HALO2_VERIFY_CHARACTER_GROUND_CONTACT=1 verifies native execution against it.
#include "gameplay/native_tu15_small_queries_common.hpp"
#include "physics/runtime/native_tu15_character_ground_contact_systems.hpp"
#include "physics/runtime/native_tu15_frame_object_updates.hpp"
#include "physics/runtime/native_tu15_matrix_leaves.hpp"
#include "physics/runtime/native_tu15_world_leaves.hpp"
#include <atomic>
#include <cmath>
#include <cstdint>
#include <iterator>

namespace halo2::native_character_ground_contact_detail {

using native_object_tick_detail::Trace;
using namespace native_object_tick_detail::boundary;
using native_small_queries_detail::flag;
using native_small_queries_detail::run_owner;
using native_small_queries_detail::VerifySummary;
using native_tu15_leaves::ordered_mul_ss;
using native_world_leaves_detail::ordered_add_ss;
namespace logic = halo2::native_character_ground_contact;
namespace fp_math = halo2::physics_step_detail;
using Access = logic::Access;
using Kept = logic::Kept;

inline bool reference_mode() {
    static const bool value = flag("HALO2_REFERENCE_CHARACTER_GROUND_CONTACT");
    return value;
}
inline bool verify_mode() {
    static const bool value = flag("HALO2_VERIFY_CHARACTER_GROUND_CONTACT");
    return value;
}

enum Branch : unsigned {
    gate_bit2_set,
    gate_bit0_no_bit1,
    gate_bit34_set,
    gate_scan_enabled,
    vel_nonzero,
    vel_zero,
    no_contacts,
    contact_unwalkable_flag,
    contact_walkable,
    contact_steep,
    best_any_nz,
    skip_static_separating,
    skip_nonbiped_xy,
    skip_worse_walkable,
    skip_tiny_depth,
    accept_walkable,
    accept_dyn_first,
    accept_dyn_better,
    accept_static_better,
    commit_walkable_contact,
    fallback_1fa510_false,
    fallback_1fa510_true,
    set_out_bit1,
    store_nonwalkable_idx,
    airborne_skip_reset,
    airborne_reset_flag,
    airborne_reset_noflag,
    d9ec0_clear_bit0,
    match_ground_obj,
    branch_count,
};

inline std::atomic<std::uint64_t> &coverage() {
    static std::atomic<std::uint64_t> value{0};
    return value;
}
inline VerifySummary &summary() {
    static VerifySummary value{"Character ground contact"};
    return value;
}

inline constexpr std::uint32_t sites[]{
    0x1f9c83u, 0x1f9c8fu, 0x1f9c94u, 0x1f9c97u, 0x1f9c9eu, 0x1f9ca7u, 0x1f9cbfu, 0x1f9cc2u,
    0x1f9cc7u, 0x1f9ccau, 0x1f9ce5u, 0x1f9cf5u, 0x1f9cfau, 0x1f9cfeu, 0x1f9d06u, 0x1f9d0fu,
    0x1f9d12u, 0x1f9d17u, 0x1f9d1cu, 0x1f9d27u, 0x1f9d29u, 0x1f9d2cu, 0x1f9d2fu, 0x1f9d32u,
    0x1f9d35u, 0x1f9d3fu, 0x1f9d43u, 0x1f9d46u, 0x1f9d4au, 0x1f9d4eu, 0x1f9d53u, 0x1f9d55u,
    0x1f9d5cu, 0x1f9d60u, 0x1f9d6du, 0x1f9d72u, 0x1f9d80u, 0x1f9d8au, 0x1f9d90u, 0x1f9da0u,
    0x1f9da4u, 0x1f9da9u, 0x1f9daeu, 0x1f9db3u, 0x1f9db7u, 0x1f9dbcu, 0x1f9dc0u, 0x1f9dc5u,
    0x1f9dc8u, 0x1f9ddbu, 0x1f9de0u, 0x1f9de9u, 0x1f9deeu, 0x1f9df9u, 0x1f9e0cu, 0x1f9e12u,
    0x1f9e19u, 0x1f9e20u, 0x1f9e25u, 0x1f9e2eu, 0x1f9e35u, 0x1f9e40u, 0x1f9e4cu, 0x1f9e54u,
    0x1f9e59u, 0x1f9e62u, 0x1f9e6bu, 0x1f9e78u, 0x1f9e7du, 0x1f9e89u, 0x1f9e8du, 0x1f9e91u,
    0x1f9e95u, 0x1f9e9cu, 0x1f9f18u, 0x1f9f24u, 0x1f9f36u, 0x1f9f42u, 0x1f9f4eu, 0x1f9ea0u,
    0x1f9eb0u, 0x1f9ebeu, 0x1f9ecau, 0x1f9edau, 0x1f9edcu, 0x1f9edfu, 0x1f9ee2u, 0x1f9ee6u,
    0x1f9eecu, 0x1f9ef4u, 0x1f9effu, 0x1f9f0bu, 0x1f9f60u, 0x1f9f64u, 0x1f9f75u, 0x1f9f8bu,
    0x1f9f8fu, 0x1f9f9du, 0x1f9fabu, 0x1f9fb0u, 0x1f9fb9u, 0x1f9fbdu, 0x1f9fbdu, 0x1f9fc1u,
    0x1f9fc9u, 0x1f9fd0u, 0x1f9fd5u, 0x1f9fd5u, 0x1f9fdbu, 0x1f9ff4u, 0x1f9ffau, 0x1fa002u,
    0x1fa004u, 0x1fa007u, 0x1fa00au, 0x1fa00du, 0x1fa010u, 0x1fa017u, 0x1fa01bu, 0x1fa022u,
    0x1fa029u, 0x1fa02du, 0x1fa02du, 0x1fa03cu, 0x1fa040u, 0x1fa040u, 0x1fa044u, 0x1fa04au,
    0x1fa052u, 0x1fa056u, 0x1fa058u, 0x1fa05bu, 0x1fa05eu, 0x1fa061u, 0x1fa065u, 0x1fa068u,
    0x1fa06eu, 0x1fa076u, 0x1fa079u, 0x1fa082u, 0x1fa088u, 0x1fa08eu, 0x1fa090u, 0x1fa092u,
    0x1fa095u, 0x1fa098u, 0x1fa09bu, 0x1fa09eu,
};
static_assert(std::size(sites) == unsigned(Access::count));

inline __m128 scalar(std::uint32_t bits) { return _mm_set_ss(fp_math::f(bits)); }
inline std::uint32_t sx16(std::uint32_t v) { return std::uint32_t(std::int32_t(std::int16_t(v))); }

template<class State, class Dispatch, class Direct>
struct Adapter : Port<State> {
    Dispatch &dispatch;
    Direct &direct;

    Adapter(State &state, std::uint32_t *cursor, Trace<State> *trace, Dispatch &disp, Direct &dir)
        : Port<State>(state, cursor, trace, {}), dispatch(disp), direct(dir) {}

    std::uint32_t instruction(Access access, std::uint32_t) const { return sites[unsigned(access)]; }

    void loaded(Access access, std::uint32_t, std::uint32_t value) {
        auto &gp = this->gp;
        using enum Access;
        switch (access) {
        case ctx_havok_handle:
        case havok_table:
        case ctx_flags_1:
        case arg_out_ctx_1:
        case load_def_up_1:
        case def_up_1_z:
        case ctx_mode_ptr:
        case ctx_mode_flags:
        case havok_contact_count:
        case havok_contacts_ptr_1:
        case reload_best_idx_1:
        case best_n_z:
        case ctx_havok_handle_2:
        case load_vel_nonzero_arg:
        case ctx_havok_handle_3:
        case reload_best_idx_2:
        case arg_out_ctx_5:
        case arg_out_ctx_6:
        case out_best_idx_check:
        case zero_vec_2_y: gp[eax] = value; break;
        case havok_body_ptr:
        case best_n_x:
        case load_def_up_2:
        case arg_out_ctx_3:
        case ctx_flags_2:
        case load_zero_vec_ptr:
        case zero_vec_2_z: gp[ecx] = value; break;
        case havok_data:
        case out_flags_1:
        case reload_contact_count:
        case reload_contacts_ptr:
        case best_n_y:
        case reload_best_any_idx:
        case arg_out_ctx_4:
        case load_def_up_3:
        case def_up_3_z:
        case zero_vec_1_z:
        case ctx_ground_obj:
        case zero_vec_2_x: gp[edx] = value; break;
        case reload_havok_entry_1:
        case reload_havok_entry_2:
        case havok_contacts_ptr_2: gp[ebx] = value; break;
        case arg_phys_state: gp[ebp] = value; break;
        case def_up_1_x:
        case def_up_1_y:
        case arg_out_ctx_2:
        case def_up_3_x:
        case def_up_3_y:
        case zero_vec_1_x:
        case zero_vec_1_y:
        case arg_out_ctx_7: gp[esi] = value; break;
        case load_def_mat_1: gp[edx] = (gp[edx] & 0xffff0000u) | (value & 0xffffu); break;
        case load_def_mat_2: gp[ecx] = (gp[ecx] & 0xffff0000u) | (value & 0xffffu); break;
        case contact_flags_1:
        case reload_best_walkable_3: set_low_byte(gp[edx], value); break;
        case reload_biped_flag_1:
        case load_walkable_cur:
        case reload_biped_flag_2:
        case reload_best_walkable_1:
        case reload_walkable_accept:
        case reload_best_dynamic_1:
        case reload_best_walkable_2:
        case reload_best_dynamic_2: set_low_byte(gp[ebx], value); break;
        case reload_best_walkable_4: set_low_byte(gp[ecx], value); break;
        default: break;
        }
    }
    void stored(Access, std::uint32_t, std::uint32_t) {}

    std::uint32_t slot(std::uint32_t offset) const { return this->gp[esp] + offset; }
    std::uint32_t xmm_bits(unsigned reg) const { return fp_math::u(_mm_cvtss_f32(this->s.xmm[reg])); }
    std::uint32_t dyn_byte() const { return this->gp[edx] & 0xffu; }

    void refresh(Kept &kept) {
        auto &gp = this->gp;
        kept.havok_entry = gp[ebx];
        kept.phys_state = gp[ebp];
        kept.ctx = gp[edi];
    }

    void open_frame() { this->gp[esp] = this->flags.minus(this->gp[esp], 0x28u, 4); }
    void save_ebx() { this->push(0x1f9c86u, this->gp[ebx]); }

    std::uint32_t havok_offset_lo(std::uint32_t h) {
        auto &gp = this->gp;
        gp[eax] = this->flags.logic(h & logic::handle_mask, 4);
        return gp[ebx] = gp[eax] * 5u;
    }

    void shift_and_save_ebp(std::uint32_t off) {
        this->gp[ebx] = this->flags.shift(off, 5u, 4);
        this->push(0x1f9c9du, this->gp[ebp]);
    }

    std::uint32_t finish_havok_entry_and_save_esi(std::uint32_t hdata, std::uint32_t cflags) {
        auto &gp = this->gp;
        gp[ebx] = this->flags.plus(gp[ebx], hdata, 4);
        this->flags.logic((cflags & 0xffu) & 4u, 1);
        this->push(0x1f9ca6u, gp[esi]);
        return gp[ebx];
    }

    bool gate_skip_ground_scan(std::uint32_t cflags) {
        auto &gp = this->gp;
        const auto al = cflags & 0xffu;
        if (!this->flags.zf) {
            this->reached(gate_bit2_set);
            set_low_byte(gp[ecx], 1u);
            return true;
        }
        this->flags.logic(al & 1u, 1);
        if (!this->flags.zf) {
            this->flags.logic(al & 2u, 1);
            if (this->flags.zf) {
                this->reached(gate_bit0_no_bit1);
                set_low_byte(gp[ecx], 1u);
                return true;
            }
        }
        this->flags.logic(al & 0x18u, 1);
        if (!this->flags.zf) {
            this->reached(gate_bit34_set);
            set_low_byte(gp[ecx], 1u);
            return true;
        }
        this->reached(gate_scan_enabled);
        set_low_byte(gp[ecx], this->flags.logic(0u, 1));
        return false;
    }

    void push_x87(std::uint32_t bits) { this->s.fp.push(fp_math::ext(fp_math::f(bits))); }

    void compute_vel_len_x87() {
        auto &fp = this->s.fp;
        this->at(0x1f9ccdu);
        fp.push(fp.st(0));
        fp.st(0) = fp_math::mul(fp.st(0), fp.st(1));
        this->at(0x1f9cd1u);
        fp.push(fp.st(2));
        fp.st(0) = fp_math::mul(fp.st(0), fp.st(3));
        fp.st(1) = fp_math::add(fp.st(1), fp.st(0));
        fp.pop();
        this->at(0x1f9cd7u);
        fp.push(fp.st(3));
        fp.st(0) = fp_math::mul(fp.st(0), fp.st(4));
        fp.st(1) = fp_math::add(fp.st(1), fp.st(0));
        fp.pop();
        fp.st(0) = physics_solver_detail::root(fp.st(0));
        fp.st(3) = fp.st(0);
        fp.pop();
        fp.pop();
        fp.pop();
    }

    bool vel_len_is_zero(std::uint32_t zero_bits) {
        auto &fp = this->s.fp;
        fp.push(fp_math::ext(fp_math::f(zero_bits)));
        const auto value = fp.st(0);
        const auto other = fp.st(1);
        unsigned char carry, zero, parity;
        asm volatile("fldt %4\n\tfldt %3\n\tfucomip %%st(1),%%st\n\tsetb %0\n\tsete %1\n\tsetp %2\n\tfstp %%st(0)"
            : "=qm"(carry), "=qm"(zero), "=qm"(parity) : "m"(value), "m"(other) : "cc", "st");
        this->flags.cf = carry;
        this->flags.zf = zero;
        this->flags.pf = parity;
        this->flags.af = this->flags.sf = this->flags.of = false;
        fp.status &= ~0x200u;
        fp.pop();
        fp.pop();
        const auto ah = (this->flags.bits() | 2u) & 0xffu;
        this->gp[eax] = (this->gp[eax] & 0xffff00ffu) | (ah << 8u);
        this->flags.logic(ah & 0x44u, 1);
        const bool is_zero = !this->flags.pf;
        this->reached(is_zero ? vel_zero : vel_nonzero);
        return is_zero;
    }

    std::uint32_t clear_out_bit0_and_test_skip(std::uint32_t of, bool skip) {
        const auto out = this->gp[edx] = this->flags.logic(of & 0xfffffffeu, 4);
        this->test8(skip ? 1u : 0u);
        return out;
    }

    void zero_xmm0() { this->s.xmm[0] = _mm_xor_ps(this->s.xmm[0], this->s.xmm[0]); }
    void zero_xmm3() { this->s.xmm[3] = _mm_xor_ps(this->s.xmm[3], this->s.xmm[3]); }
    void set_xmm0(std::uint32_t b) { this->s.xmm[0] = scalar(b); }
    void set_xmm1(std::uint32_t b) { this->s.xmm[1] = scalar(b); }
    void set_xmm2(std::uint32_t b) { this->s.xmm[2] = scalar(b); }
    void set_xmm4(std::uint32_t b) { this->s.xmm[4] = scalar(b); }
    void set_xmm7(std::uint32_t b) { this->s.xmm[7] = scalar(b); }
    void mul_xmm0(std::uint32_t b) { this->s.xmm[0] = ordered_mul_ss(this->s.xmm[0], scalar(b)); }
    void mul_xmm1(std::uint32_t b) { this->s.xmm[1] = ordered_mul_ss(this->s.xmm[1], scalar(b)); }
    void mul_xmm2(std::uint32_t b) { this->s.xmm[2] = ordered_mul_ss(this->s.xmm[2], scalar(b)); }
    void mul_xmm7(std::uint32_t b) { this->s.xmm[7] = ordered_mul_ss(this->s.xmm[7], scalar(b)); }

    std::uint32_t set_edx_only(std::uint32_t a) { return this->gp[edx] = a; }
    std::uint32_t set_ecx_only(std::uint32_t a) { return this->gp[ecx] = a; }
    std::uint32_t set_eax_only(std::uint32_t a) { return this->gp[eax] = a; }
    std::uint32_t set_eax_none() { return this->gp[eax] = this->flags.logic(this->gp[eax] | logic::none, 4); }

    std::uint32_t extract_biped_flag(std::uint32_t mflags) {
        auto &gp = this->gp;
        gp[eax] = this->flags.right(mflags, 3u, 4, false);
        set_low_byte(gp[eax], this->flags.logic((gp[eax] & 0xffu) & 1u, 1));
        return gp[eax] & 0xffu;
    }

    std::uint32_t init_contact_loop(std::uint32_t bptr, std::uint32_t ccount) {
        auto &gp = this->gp;
        gp[ecx] = this->flags.plus(bptr, 0x0cu, 4);
        gp[esi] = this->flags.logic(0u, 4);
        this->flags.logic(ccount & ccount, 4);
        return gp[ecx];
    }

    void broadcast_neg_init() {
        auto &x = this->s.xmm;
        x[4] = x[0];
        x[5] = x[0];
        x[6] = x[0];
    }

    bool has_contacts() {
        if (this->flags.zf || (this->flags.sf != this->flags.of)) {
            this->reached(no_contacts);
            return false;
        }
        return true;
    }

    std::uint32_t init_contact_ptr(std::uint32_t carr) {
        return this->gp[eax] = this->flags.plus(carr, 0x30u, 4);
    }

    void contact_vel_dot_finish() {
        auto &x = this->s.xmm;
        x[2] = ordered_add_ss(x[2], x[1]);
        x[2] = ordered_add_ss(x[2], x[0]);
        x[1] = _mm_sub_ss(x[3], x[2]);
    }

    void contact_mot_y(std::uint32_t my) {
        auto &x = this->s.xmm;
        x[2] = ordered_mul_ss(x[2], scalar(my));
        x[7] = ordered_add_ss(x[7], x[2]);
    }

    void contact_mot_x(std::uint32_t nx, std::uint32_t cf1) {
        auto &x = this->s.xmm;
        x[2] = ordered_mul_ss(x[2], scalar(nx));
        set_low_byte(this->gp[edx], this->flags.right(cf1 & 0xffu, 1u, 1, false));
        x[7] = ordered_add_ss(x[7], x[2]);
    }

    void contact_mot_dt(std::uint32_t dt, std::uint32_t bf1) {
        auto &x = this->s.xmm;
        x[7] = ordered_mul_ss(x[7], scalar(dt));
        set_low_byte(this->gp[edx], this->flags.logic((this->gp[edx] & 0xffu) & 1u, 1));
        this->test8(bf1);
        x[2] = _mm_sub_ss(x[3], x[7]);
    }

    bool biped_flag_zero() const { return this->flags.zf; }

    bool contact_has_walkable_bit(std::uint32_t cf2) {
        this->flags.logic((cf2 & 0xffu) & 4u, 1);
        if (this->flags.zf) { this->reached(contact_unwalkable_flag); return false; }
        return true;
    }

    bool compare_walkable_thresh(std::uint32_t thr) {
        this->flags.scalar_compare(this->s.xmm[2], scalar(thr), false);
        const bool ok = !this->flags.cf;
        this->reached(ok ? contact_walkable : contact_steep);
        return ok;
    }

    bool nz_beats_any_best(std::uint32_t nz) {
        auto &x = this->s.xmm;
        x[2] = scalar(nz);
        this->flags.scalar_compare(x[2], x[6], false);
        if (!this->flags.cf && !this->flags.zf) { this->reached(best_any_nz); return true; }
        return false;
    }

    void update_best_any_nz() { this->s.xmm[6] = this->s.xmm[2]; }

    bool contact_is_static_body(std::uint32_t b) { this->flags.minus(b, logic::none, 4); return this->flags.zf; }

    bool static_separating() {
        this->flags.scalar_compare(this->s.xmm[1], this->s.xmm[3], false);
        if (this->flags.cf || this->flags.zf) { this->reached(skip_static_separating); return true; }
        return false;
    }

    bool cur_is_walkable(std::uint32_t b) { this->test8(b); return !this->flags.zf; }
    bool test_biped_2(std::uint32_t b) { this->test8(b); return this->flags.zf; }

    void xy_mul(std::uint32_t vy) {
        auto &x = this->s.xmm;
        x[2] = ordered_mul_ss(x[2], scalar(vy));
        x[2] = ordered_add_ss(x[2], x[0]);
    }

    bool xy_within_half(std::uint32_t half) {
        this->flags.scalar_compare(this->s.xmm[2], scalar(half), false);
        if (!this->flags.cf && !this->flags.zf) { this->reached(skip_nonbiped_xy); return false; }
        return true;
    }

    bool has_best_walkable(std::uint32_t b) { this->test8(b); return !this->flags.zf; }

    bool beats_best_walkable_vel() {
        this->flags.scalar_compare(this->s.xmm[1], this->s.xmm[5], false);
        if (this->flags.cf || this->flags.zf) { this->reached(skip_worse_walkable); return false; }
        return true;
    }

    void push_abs_depth(std::uint32_t bits) {
        auto &fp = this->s.fp;
        fp.push(fp_math::ext(fp_math::f(bits)));
        fp.st(0) = std::fabs(fp.st(0));
    }

    bool depth_passes_eps(std::uint32_t eps) {
        auto &fp = this->s.fp;
        fp.push(fp_math::ext(fp_math::f(eps)));
        this->s.flags = this->flags;
        this->s.compare_and_pop(fp.st(1));
        this->flags = this->s.flags;
        fp.pop();
        if (!this->flags.cf && !this->flags.zf) { this->reached(skip_tiny_depth); return false; }
        this->reached(accept_walkable);
        return true;
    }

    bool cur_is_dynamic() { this->test8(this->gp[edx]); return !this->flags.zf; }
    bool no_best_dynamic(std::uint32_t b) {
        this->test8(b);
        if (this->flags.zf) { this->reached(accept_dyn_first); return true; }
        return false;
    }
    bool no_best_walkable_for_static(std::uint32_t b) { this->test8(b); return this->flags.zf; }
    bool no_best_dynamic_for_static(std::uint32_t b) { this->test8(b); return this->flags.zf; }

    bool nz_beats_best_nz(std::uint32_t nz, bool is_dyn) {
        auto &x = this->s.xmm;
        x[0] = scalar(nz);
        this->flags.scalar_compare(x[0], x[4], false);
        if (!this->flags.cf && !this->flags.zf) {
            this->reached(is_dyn ? accept_dyn_better : accept_static_better);
            return true;
        }
        return false;
    }

    void update_best_vel() { this->s.xmm[5] = this->s.xmm[1]; }

    bool advance_contact(std::uint32_t &cidx, std::uint32_t &cptr, std::uint32_t cnt) {
        auto &gp = this->gp;
        cidx = gp[esi] = this->flags.increment(cidx, 4, false);
        cptr = gp[eax] = this->flags.plus(cptr, 0x48u, 4);
        this->flags.minus(cidx, cnt, 4);
        return this->flags.sf != this->flags.of;
    }

    bool best_idx_valid_1(std::uint32_t idx) { this->flags.minus(idx & 0xffffu, 0xffffu, 2); return !this->flags.zf; }
    bool best_walkable_nonzero(std::uint32_t b) { this->test8(b); return !this->flags.zf; }

    std::uint32_t best_contact_normal_addr(std::uint32_t carr, std::uint32_t bidx) {
        auto &gp = this->gp;
        this->reached(commit_walkable_contact);
        gp[ebx] = sx16(bidx);
        gp[ecx] = gp[ebx] * 9u;
        gp[eax] = carr + gp[ecx] * 8u;
        return gp[eax] = this->flags.plus(gp[eax], 0x28u, 4);
    }

    void set_eax_tmp_n() { this->gp[eax] = this->gp[esp] + 0x28u; }

    void call_122b60(Kept &kept) {
        this->call(0x1f9ef8u, 0x1f9efdu, 0x122b60u, [&](State &v) { direct(v, 0x122b60u); });
        this->gp[ecx] = this->gp[eax];
        refresh(kept);
    }

    void call_1fa0b0_walkable(Kept &kept) {
        auto &gp = this->gp;
        gp[edx] = gp[ebx];
        gp[esi] = gp[ebp];
        auto route = [&](State &v, std::uint32_t t, std::uint32_t site) { dispatch(v, t, site); };
        this->call_routed(route, 0x1f9f06u, 0x1f9f0bu, 0x1fa0b0u);
        refresh(kept);
    }

    void push_1fa510_head(std::uint32_t out2, std::uint32_t pstate) {
        auto &gp = this->gp;
        gp[edx] = out2 + 0x0cu;
        this->push(0x1f9f6bu, gp[edx]);
        gp[eax] = pstate + 0x70u;
        this->push(0x1f9f6fu, gp[eax]);
        gp[eax] = gp[esp] + 0x2cu;
        this->push(0x1f9f74u, gp[eax]);
    }

    bool call_1fa510(std::uint32_t vnz, Kept &kept) {
        auto &gp = this->gp;
        gp[edx] = gp[esp] + 0x34u;
        this->push(0x1f9f7du, gp[edx]);
        this->push(0x1f9f7eu, vnz);
        this->push(0x1f9f7fu, gp[edi]);
        gp[eax] = gp[ebp];
        this->call(0x1f9f82u, 0x1f9f87u, 0x1fa510u, [&](State &v) { direct(v, 0x1fa510u); });
        refresh(kept);
        this->test8(gp[eax]);
        const bool ok = !this->flags.zf;
        this->reached(ok ? fallback_1fa510_true : fallback_1fa510_false);
        return ok;
    }

    void call_1fa0b0_fallback(Kept &kept) {
        auto &gp = this->gp;
        gp[ecx] = gp[esp] + 0x28u;
        gp[esi] = gp[ebp];
        auto route = [&](State &v, std::uint32_t t, std::uint32_t site) { dispatch(v, t, site); };
        this->call_routed(route, 0x1f9f98u, 0x1f9f9du, 0x1fa0b0u);
        refresh(kept);
    }

    bool best_idx_valid_2(std::uint32_t idx) { this->flags.minus(idx & 0xffffu, 0xffffu, 2); return !this->flags.zf; }

    bool state_70_positive(std::uint32_t zero_b) {
        this->flags.scalar_compare(this->s.xmm[0], scalar(zero_b), false);
        if (!this->flags.cf && !this->flags.zf) { this->reached(set_out_bit1); return true; }
        return false;
    }

    std::uint32_t or_bit1(std::uint32_t of) { return this->flags.logic(of | 2u, 4); }
    bool best_walkable_zero_for_store(std::uint32_t b) { this->test8(b); return this->flags.zf; }

    std::uint32_t sx16_idx(std::uint32_t idx) {
        this->reached(store_nonwalkable_idx);
        return this->gp[ecx] = sx16(idx);
    }

    std::uint32_t or_bit0_fb(std::uint32_t of) { return this->flags.logic(of | 1u, 4); }

    bool airborne_needs_reset(std::uint32_t cf) {
        auto &gp = this->gp;
        const auto cl = cf & 0xffu;
        this->flags.logic(cl & 0x18u, 1);
        if (!this->flags.zf) set_low_byte(gp[eax], 1u);
        else set_low_byte(gp[eax], this->flags.logic(0u, 1));
        this->flags.logic(cl & 2u, 1);
        if (this->flags.zf) {
            this->test8(gp[eax]);
            if (this->flags.zf) { this->reached(airborne_skip_reset); return false; }
        }
        this->test8(gp[eax]);
        return true;
    }

    bool airborne_sets_bit0() {
        const bool set_b = !this->flags.zf;
        this->reached(set_b ? airborne_reset_flag : airborne_reset_noflag);
        return set_b;
    }

    std::uint32_t or_bit0_air(std::uint32_t of) { return this->flags.logic(of | 1u, 4); }

    bool call_1d9ec0(Kept &kept) {
        this->gp[esi] = kept.havok_entry;
        if (!native_frame_object_updates::transfer(*this, native_frame_object_updates::Island{0x1fa033u, this->gp[esi]})) {
            auto route = [&](State &v, std::uint32_t t, std::uint32_t site) { dispatch(v, t, site); };
            this->call_routed(route, 0x1fa033u, 0x1fa038u, 0x1d9ec0u);
        }
        refresh(kept);
        this->test8(this->gp[eax]);
        if (this->flags.zf) { this->reached(d9ec0_clear_bit0); return false; }
        return true;
    }

    std::uint32_t clear_bit0_d9(std::uint32_t of) { return this->flags.logic(of & 0xfffffffeu, 4); }

    bool surface_is_none_1(std::uint32_t s) { this->flags.minus(s, logic::none, 4); return this->flags.zf; }
    std::uint32_t copy_ecx_to_edx(std::uint32_t v) { return this->gp[edx] = v; }
    bool out_bit0_clear(std::uint32_t b) { this->flags.logic((b & 0xffu) & 1u, 1); return this->flags.zf; }
    bool out_best_idx_valid(std::uint32_t idx) { this->flags.minus(idx, logic::none, 4); return !this->flags.zf; }

    std::uint32_t scale_contact_idx(std::uint32_t idx) {
        this->gp[eax] = idx * 9u;
        return this->gp[eax] * 8u;
    }

    bool ground_obj_matches(std::uint32_t cobj, std::uint32_t gobj) {
        this->flags.minus(cobj, gobj, 4);
        return this->flags.zf;
    }

    bool surface_is_none_2(std::uint32_t s) {
        this->flags.minus(s, logic::none, 4);
        if (this->flags.zf) { this->reached(match_ground_obj); return true; }
        return false;
    }

    void finish() {
        auto &gp = this->gp;
        gp[esi] = this->pop(0x1fa0a1u);
        gp[ebp] = this->pop(0x1fa0a2u);
        gp[ebx] = this->pop(0x1fa0a3u);
        gp[esp] = this->flags.plus(gp[esp], 0x28u, 4);
        this->ret(0x1fa0a7u, 8u);
        this->publish(0x1fa0a7u);
    }

    void run() {
        Memory<Adapter> memory{*this};
        logic::evaluate_ground_contact(memory, *this, this->gp[edi]);
    }
};

template<class State, class Reference, class Dispatch, class Direct>
bool bridge(State &state, Reference reference, Dispatch dispatch, Direct direct) {
    return run_owner(state, 0x1f9c80u, 0x1fa0a7u, reference_mode(), verify_mode(), coverage(), summary(), reference,
        [&](State &v, std::uint32_t *cursor, Trace<State> *trace) {
            return Adapter<State, Dispatch, Direct>{v, cursor, trace, dispatch, direct};
        });
}

} // namespace halo2::native_character_ground_contact_detail
