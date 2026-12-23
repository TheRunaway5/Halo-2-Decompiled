#pragma once
// Thin ABI boundary for native TU1.5 effect attachment submission (17C710).
// Stack args [ESP+4] = effect_datum, [ESP+8] = effect_index (RET 8).
// Direct children: 3E9B0 (RET 0), 2DB80 (RET 36).
// Dispatched children: 158290 (RET 0), 17DCE0 (RET 12), 17DD50 (RET 0),
//                      17F8A0 (RET 0), 42840 (RET 16), C6120 (RET 8).
// HALO2_REFERENCE_EFFECT_ATTACHMENT_SUBMIT=1 restores the translated body.
// HALO2_VERIFY_EFFECT_ATTACHMENT_SUBMIT=1 verifies native execution against it.
#include "gameplay/native_tu15_small_queries_common.hpp"
#include "physics/runtime/native_tu15_frame_marked_submission.hpp"
#include "physics/runtime/native_tu15_matrix_leaves.hpp"
#include "physics/runtime/native_tu15_world_leaves.hpp"
#include "rendering/effects/native_tu15_effect_attachment_submit_systems.hpp"
#include <atomic>
#include <cstdint>
#include <iterator>

namespace halo2::native_effect_attachment_submit_detail {

using native_object_tick_detail::Trace;
using namespace native_object_tick_detail::boundary;
using native_small_queries_detail::flag;
using native_small_queries_detail::run_owner;
using native_small_queries_detail::VerifySummary;
using native_tu15_leaves::ordered_mul_ss;
using native_world_leaves_detail::ordered_add_ss;
namespace logic = halo2::native_effect_attachment_submit;
namespace fp_math = halo2::physics_step_detail;
using Access = logic::Access;
using Kept = logic::Kept;

inline bool reference_mode() {
    static const bool value = flag("HALO2_REFERENCE_EFFECT_ATTACHMENT_SUBMIT");
    return value;
}
inline bool verify_mode() {
    static const bool value = flag("HALO2_VERIFY_EFFECT_ATTACHMENT_SUBMIT");
    return value;
}

enum Branch : unsigned {
    no_parts,
    part_tag_lens,
    part_tag_mgs2,
    part_tag_tdtl,
    part_tag_other,
    part_datum_none,
    loc_idx_neg,
    loc_idx_oob,
    owner_obj_none,
    owner_obj_mismatch,
    mode_158290_zero,
    mode_158290_nonzero,
    loc_first_null,
    scale_flag_set,
    scale_flag_clear,
    mul_flag_set,
    mul_flag_clear,
    node_none,
    node_scale_one,
    node_scale_other,
    lens_cap_reached,
    lens_dur_zero,
    lens_clamp_lo,
    lens_clamp_hi,
    lens_clamp_mid,
    mgs2_dur_zero,
    mgs2_blocks_empty,
    mgs2_block_flag10,
    mgs2_clamp_lo,
    mgs2_clamp_hi,
    mgs2_clamp_mid,
    tdtl_dur_nonpos,
    tdtl_clamp_lo,
    tdtl_clamp_hi,
    tdtl_clamp_mid,
    loc_next_present,
    loc_next_done,
    branch_count,
};

inline std::atomic<std::uint64_t> &coverage() {
    static std::atomic<std::uint64_t> value{0};
    return value;
}
inline VerifySummary &summary() {
    static VerifySummary value{"Effect attachment submit"};
    return value;
}

inline constexpr std::uint32_t sites[]{
    0x17c716u, 0x17c71du, 0x17c724u, 0x17c729u, 0x17c738u, 0x17c73cu, 0x17c73fu, 0x17c749u,
    0x17c74du, 0x17c751u, 0x17c755u, 0x17c760u, 0x17c766u, 0x17c770u, 0x17c774u, 0x17c779u,
    0x17c795u, 0x17c79fu, 0x17c7acu, 0x17c7bau, 0x17c7beu, 0x17c7c4u, 0x17c7cau, 0x17c7d9u,
    0x17c7e3u, 0x17c7ebu, 0x17c806u, 0x17c808u, 0x17c80cu, 0x17c80fu, 0x17c812u, 0x17c816u,
    0x17c81au, 0x17c825u, 0x17c827u, 0x17c82bu, 0x17c82eu, 0x17c831u, 0x17c835u, 0x17c83cu,
    0x17c83eu, 0x17c842u, 0x17c845u, 0x17c848u, 0x17c84cu, 0x17c855u, 0x17c859u, 0x17c85bu,
    0x17c85fu, 0x17c862u, 0x17c865u, 0x17c869u, 0x17c86du, 0x17c873u, 0x17c879u, 0x17c87eu,
    0x17c884u, 0x17c88au, 0x17c88fu, 0x17c895u, 0x17c89bu, 0x17c8b4u, 0x17c8bau, 0x17c8c1u,
    0x17c8c7u, 0x17c8cdu, 0x17c8f1u, 0x17c8fau, 0x17c912u, 0x17c923u, 0x17c92cu, 0x17c939u,
    0x17c93fu, 0x17c950u, 0x17c961u, 0x17c96au, 0x17c970u, 0x17c97du, 0x17c98du, 0x17c99eu,
    0x17c9a8u, 0x17c9b1u, 0x17c9b7u, 0x17c9bdu, 0x17c9c3u, 0x17c9ccu, 0x17c9d2u, 0x17c9e6u,
    0x17c9ecu, 0x17c9f6u, 0x17c9fcu, 0x17ca08u, 0x17ca11u, 0x17ca1eu, 0x17ca24u, 0x17ca35u,
    0x17ca3eu, 0x17ca4fu, 0x17ca59u, 0x17ca5fu, 0x17ca65u, 0x17ca6bu, 0x17ca71u, 0x17ca77u,
    0x17ca83u, 0x17ca94u, 0x17ca9du, 0x17caa6u, 0x17caacu, 0x17cab5u, 0x17cabeu, 0x17cac8u,
    0x17cae2u, 0x17cae8u, 0x17caf0u, 0x17caf6u, 0x17cb0du, 0x17cb1eu, 0x17cb21u, 0x17cb26u,
    0x17cb38u, 0x17cb55u, 0x17cb62u, 0x17cb6eu, 0x17cb74u, 0x17cb7au, 0x17cb84u, 0x17cb9au,
    0x17cbabu, 0x17cbb8u, 0x17cbbcu, 0x17cbc1u, 0x17cbd7u, 0x17cbe8u, 0x17cbebu, 0x17cbf9u,
    0x17cbfdu, 0x17cc04u, 0x17cc07u, 0x17cc0cu, 0x17cc31u, 0x17cc37u, 0x17cc40u, 0x17cc46u,
    0x17cc4cu, 0x17cc52u, 0x17cc58u, 0x17cc5cu, 0x17cc60u, 0x17cc84u, 0x17cc94u, 0x17cc99u,
    0x17ccb4u, 0x17ccb7u, 0x17ccc1u, 0x17ccd9u, 0x17ccddu, 0x17cce1u, 0x17cceau, 0x17cceeu,
};
static_assert(std::size(sites) == unsigned(Access::count));

inline __m128 scalar(std::uint32_t bits) { return _mm_set_ss(fp_math::f(bits)); }
inline __m128 ordered_sub_ss(__m128 a, __m128 b) { return _mm_sub_ss(a, b); }
inline __m128 ordered_div_ss(__m128 a, __m128 b) { return _mm_div_ss(a, b); }
inline std::uint32_t sx16(std::uint32_t v) { return std::uint32_t(std::int32_t(std::int16_t(v))); }
inline void set_high_byte(std::uint32_t &reg, std::uint32_t v) { reg = (reg & 0xffff00ffu) | ((v & 0xffu) << 8u); }

template<class State, class Dispatch, class Direct>
struct Adapter : Port<State> {
    Dispatch &dispatch;
    Direct &direct;
    const native_frame_marked_submission::Inputs *input;
    bool in_child{};

    Adapter(State &state, std::uint32_t *cursor, Trace<State> *trace, Dispatch &disp, Direct &dir,
            const native_frame_marked_submission::Inputs *args = nullptr)
        : Port<State>(state, cursor, trace, {}), dispatch(disp), direct(dir), input(args) {}

    std::uint32_t instruction(Access access, std::uint32_t) const { return sites[unsigned(access)]; }

    // An exception in a PUSH (including the return address) still belongs
    // to this frame. After entry the child owns the live exception state.
    template<class Call>
    void child(std::uint32_t pc, std::uint32_t next, std::uint32_t target, Call call) {
        this->call(pc, next, target, [&](State &v) {
            in_child = true;
            call(v);
            in_child = false;
        });
    }
    void routed(std::uint32_t pc, std::uint32_t next, std::uint32_t target) {
        child(pc, next, target, [&](State &v) { dispatch(v, target, pc); });
    }

    void loaded(Access access, std::uint32_t, std::uint32_t value) {
        auto &gp = this->gp;
        auto &xmm = this->s.xmm;
        using enum Access;
        switch (access) {
        case effect_tag_datum:
        case event_part_count:
        case load_part_off_1:
        case part_tag_group_1:
        case effect_owner_obj:
        case load_loc_mode_1:
        case part_tag_group_2:
        case tags_base_lens:
        case lens_tag_ptr:
        case load_lens_count_inc:
        case tags_base_mgs2:
        case mgs2_tag_ptr:
        case effect_48_tdtl:
        case load_part_idx_step: gp[eax] = value; break;
        case tags_base_1:
        case effect_def_ptr:
        case reload_effect_def:
        case loc_pos_x:
        case loc_pos_y:
        case loc_fwd_z:
        case loc_up_x:
        case loc_up_y:
        case load_def_color_ptr:
        case def_color_b:
        case load_scale_submit_lens:
        case arg_effect_idx:
        case part_tag_datum_lens:
        case mgs2_block_count:
        case mgs2_block_ptr:
        case part_tag_datum_mgs2:
        case part_tag_datum_tdtl:
        case event_part_count_step: gp[ecx] = value; break;
        case events_data_ptr:
        case effect_loc_count:
        case effect_loc_handle:
        case loc_pos_z:
        case loc_fwd_x:
        case loc_fwd_y:
        case loc_up_z:
        case def_color_r:
        case def_color_g:
        case lens_tag_datum:
        case mgs2_tag_datum:
        case load_scale_mgs2:
        case effect_48_mgs2:
        case load_loc_mode_next:
        case load_part_off_step: gp[edx] = value; break;
        case event_parts_data: gp[ebx] = value; break;
        case arg_effect_datum: gp[ebp] = value; break;
        case effect_48_lens: gp[esi] = value; break;
        case reload_event_ptr: gp[edi] = value; break;
        case effect_event_idx: gp[edi] = sx16(value); break;
        case loc_node_idx: gp[eax] = sx16(value); break;
        case part_loc_idx:
        case lens_func_id: gp[eax] = (gp[eax] & 0xffff0000u) | (value & 0xffffu); break;
        case load_one_1:
        case load_one_3: xmm[0] = scalar(value); break;
        case effect_scale_6c:
        case effect_scale_70:
        case mat_scale:
        case lens_duration:
        case mgs2_duration: xmm[1] = scalar(value); break;
        case load_scale_mul: xmm[1] = ordered_mul_ss(xmm[1], scalar(value)); break;
        case load_pos_x_mat: xmm[2] = scalar(value); break;
        case load_pos_y_mat: xmm[5] = scalar(value); break;
        case load_pos_z_mat: xmm[3] = scalar(value); break;
        case mat_m20: xmm[5] = scalar(value); break;
        case mat_m10:
            xmm[1] = scalar(value);
            xmm[2] = ordered_mul_ss(xmm[5], xmm[3]);
            xmm[1] = ordered_mul_ss(xmm[1], xmm[4]);
            xmm[2] = ordered_add_ss(xmm[2], xmm[1]);
            break;
        case mat_m00:
            xmm[1] = scalar(value);
            xmm[6] = ordered_mul_ss(xmm[1], xmm[0]);
            xmm[2] = ordered_add_ss(xmm[2], xmm[6]);
            break;
        case mat_tx: xmm[2] = ordered_add_ss(xmm[2], scalar(value)); break;
        case mat_m21: xmm[6] = ordered_mul_ss(scalar(value), xmm[3]); break;
        case mat_m11:
            xmm[2] = ordered_mul_ss(scalar(value), xmm[4]);
            xmm[6] = ordered_add_ss(xmm[6], xmm[2]);
            break;
        case mat_m01:
            xmm[2] = scalar(value);
            xmm[7] = ordered_mul_ss(xmm[2], xmm[0]);
            xmm[6] = ordered_add_ss(xmm[6], xmm[7]);
            break;
        case mat_ty: xmm[6] = ordered_add_ss(xmm[6], scalar(value)); break;
        case mat_m22: xmm[6] = ordered_mul_ss(scalar(value), xmm[3]); break;
        case mat_m12:
            xmm[3] = scalar(value);
            xmm[7] = ordered_mul_ss(xmm[3], xmm[4]);
            break;
        case mat_m02:
            xmm[4] = scalar(value);
            xmm[6] = ordered_add_ss(xmm[6], xmm[7]);
            xmm[7] = ordered_mul_ss(xmm[4], xmm[0]);
            break;
        case load_fwd_x_pre:
            xmm[0] = scalar(value);
            xmm[6] = ordered_add_ss(xmm[6], xmm[7]);
            break;
        case mat_tz: xmm[6] = ordered_add_ss(xmm[6], scalar(value)); break;
        case load_fwd_y_1: xmm[6] = scalar(value); break;
        case mat_m10_fwd: xmm[6] = ordered_mul_ss(xmm[6], scalar(value)); break;
        case load_fwd_z_1:
            xmm[0] = scalar(value);
            xmm[7] = ordered_mul_ss(xmm[0], xmm[5]);
            xmm[7] = ordered_add_ss(xmm[7], xmm[6]);
            // Register copies retire before the following MULSS operand
            // is fetched, including when that memory access faults.
            xmm[5] = xmm[1]; // 17C9E3
            break;
        case load_fwd_x_mul: xmm[5] = ordered_mul_ss(xmm[5], scalar(value)); break;
        case load_up_x_pre:
            xmm[1] = ordered_mul_ss(xmm[1], scalar(value));
            xmm[7] = ordered_add_ss(xmm[7], xmm[5]);
            break;
        case load_fwd_y_2: xmm[5] = scalar(value); break;
        case mat_m11_fwd:
            xmm[5] = ordered_mul_ss(xmm[5], scalar(value));
            xmm[6] = xmm[0]; // 17CA05
            break;
        case mat_m21_fwd: xmm[6] = ordered_mul_ss(xmm[6], scalar(value)); break;
        case mat_m22_fwd:
            xmm[0] = ordered_mul_ss(xmm[0], scalar(value));
            xmm[6] = ordered_add_ss(xmm[6], xmm[5]);
            break;
        case load_tmp_fwd_x: xmm[5] = scalar(value); break;
        case load_tmp_fwd_y:
            xmm[6] = ordered_mul_ss(xmm[6], scalar(value));
            xmm[0] = ordered_add_ss(xmm[0], xmm[6]);
            xmm[6] = ordered_mul_ss(xmm[4], xmm[5]);
            break;
        case load_up_y_pre: xmm[5] = scalar(value); break;
        case load_up_x_1:
        case load_up_z_1: xmm[0] = scalar(value); break;
        case mat_m10_up:
            xmm[5] = ordered_mul_ss(xmm[5], scalar(value));
            xmm[6] = xmm[0]; // 17CA80
            break;
        case mat_m20_up:
            xmm[6] = ordered_mul_ss(xmm[6], scalar(value));
            xmm[6] = ordered_add_ss(xmm[6], xmm[5]);
            xmm[6] = ordered_add_ss(xmm[6], xmm[1]);
            break;
        case load_up_y_2:
            xmm[1] = scalar(value);
            xmm[5] = xmm[0]; // 17CA9A
            break;
        case mat_m21_up: xmm[5] = ordered_mul_ss(xmm[5], scalar(value)); break;
        case mat_m11_up: xmm[1] = ordered_mul_ss(xmm[1], scalar(value)); break;
        case mat_m22_up: xmm[0] = ordered_mul_ss(xmm[0], scalar(value)); break;
        case load_tmp_up_y:
            xmm[3] = ordered_mul_ss(xmm[3], scalar(value));
            xmm[5] = ordered_add_ss(xmm[5], xmm[1]);
            break;
        case load_tmp_up_x:
            xmm[1] = scalar(value);
            xmm[0] = ordered_add_ss(xmm[0], xmm[3]);
            xmm[4] = ordered_mul_ss(xmm[4], xmm[1]);
            xmm[0] = ordered_add_ss(xmm[0], xmm[4]);
            xmm[2] = ordered_mul_ss(xmm[2], xmm[1]);
            xmm[5] = ordered_add_ss(xmm[5], xmm[2]);
            break;
        case lens_age:
        case mgs2_age:
        case tdtl_duration:
        case tdtl_age: xmm[3] = scalar(value); break;
        case tdtl_duration_2: xmm[3] = ordered_div_ss(xmm[3], scalar(value)); break;
        case load_one_lens: xmm[1] = ordered_sub_ss(scalar(value), xmm[0]); break;
        case load_scale_lens: xmm[1] = ordered_mul_ss(xmm[1], scalar(value)); break;
        case load_color_r_mgs2:
        case load_color_g_mgs2: xmm[2] = ordered_mul_ss(xmm[1], scalar(value)); break;
        case load_color_b_mgs2: xmm[1] = ordered_mul_ss(xmm[1], scalar(value)); break;
        default: break;
        }
    }
    void stored(Access access, std::uint32_t, std::uint32_t) {
        auto &xmm = this->s.xmm;
        if (access == Access::store_fwd_y_mat) xmm[6] = xmm[3]; // 17CA3B
        if (access == Access::store_color_r_mgs2) xmm[2] = xmm[1]; // 17CC3D
    }

    std::uint32_t read4(Access access, std::uint32_t addr) { return Memory<Adapter>{*this}.load32(access, addr); }
    std::uint32_t read2(Access access, std::uint32_t addr) { return Memory<Adapter>{*this}.load16(access, addr); }
    std::uint32_t read1(Access access, std::uint32_t addr) { return Memory<Adapter>{*this}.load8(access, addr); }
    void write4(Access access, std::uint32_t addr, std::uint32_t val) { Memory<Adapter>{*this}.store32(access, addr, val); }

    std::uint32_t slot(std::uint32_t offset) const { return this->gp[esp] + offset; }
    std::uint32_t xmm_bits(unsigned reg) const { return fp_math::u(_mm_cvtss_f32(this->s.xmm[reg])); }
    std::uint32_t gp_edx() const { return this->gp[edx]; }

    void refresh(Kept &kept) {
        auto &gp = this->gp;
        kept.effect = gp[ebp];
        kept.event_ptr = gp[edi];
        kept.part_ptr = gp[ebx];
        kept.lens_count = gp[esi];
    }

    void prologue(Kept &) { this->gp[esp] = this->flags.minus(this->gp[esp], 0x94u, 4); }
    void save_ebp() { this->push(0x17c71cu, this->gp[ebp]); }
    std::uint32_t effect_datum() {
        const auto address = slot(0x9cu);
        if (!input) return read4(Access::arg_effect_datum, address);
        // Only SUB ESP, the tag table base read and PUSH EBP separate the
        // CALL from this MOV. No child has run or rebound the argument.
        // The exclusion ends here, even if a later effect read faults.
        this->at(instruction(Access::arg_effect_datum, address));
        loaded(Access::arg_effect_datum, address, input->effect);
        input->finish();
        return input->effect;
    }
    void save_esi_edi() {
        this->push(0x17c727u, this->gp[esi]);
        this->push(0x17c728u, this->gp[edi]);
    }
    void save_ebx() { this->push(0x17c75fu, this->gp[ebx]); }
    void lea_ebx_nop() {}

    std::uint32_t event_offset(std::uint32_t) {
        return this->gp[edi] = this->flags.product(this->gp[edi], logic::event_stride);
    }
    std::uint32_t tag_entry_offset(std::uint32_t datum) {
        auto &gp = this->gp;
        gp[eax] = this->flags.logic(datum & logic::handle_mask, 4);
        gp[eax] = this->flags.shift(gp[eax], 4u, 4);
        return gp[eax];
    }
    std::uint32_t add_edi_edx(std::uint32_t a, std::uint32_t b) {
        return this->gp[edi] = this->flags.plus(a, b, 4);
    }
    bool zero_esi_and_check_parts(std::uint32_t pcnt, Kept &kept) {
        auto &gp = this->gp;
        gp[esi] = this->flags.logic(gp[esi] ^ gp[esi], 4);
        kept.lens_count = gp[esi];
        this->flags.minus(pcnt, gp[esi], 4);
        return !(this->flags.zf || (this->flags.sf != this->flags.of));
    }

    std::uint32_t add_ebx_eax(std::uint32_t a, std::uint32_t b) {
        return this->gp[ebx] = this->flags.plus(a, b, 4);
    }
    bool cmp_equal(std::uint32_t a, std::uint32_t b) {
        this->flags.minus(a, b, 4);
        return this->flags.zf;
    }
    bool is_none(std::uint32_t v) {
        this->flags.minus(v, logic::none, 4);
        return this->flags.zf;
    }
    bool test_i16_neg(std::uint32_t v) {
        this->flags.logic((v & 0xffffu) & (v & 0xffffu), 2);
        return this->flags.sf != this->flags.of;
    }
    std::uint32_t sx16_eax(std::uint32_t v) { return this->gp[eax] = sx16(v); }
    bool cmp_signed_lt(std::uint32_t a, std::uint32_t b) {
        this->flags.minus(a, b, 4);
        return this->flags.sf != this->flags.of;
    }
    bool test_dword_nz(std::uint32_t v) {
        this->flags.logic(v & v, 4);
        return !this->flags.zf;
    }
    bool test_signed_gt_zero(std::uint32_t v) {
        this->flags.logic(v & v, 4);
        return !(this->flags.zf || (this->flags.sf != this->flags.of));
    }
    bool test_bit5_byte(std::uint32_t b) {
        this->flags.logic(b & 0x20u, 1);
        return !this->flags.zf;
    }
    bool test_bit4_byte(std::uint32_t b) {
        this->flags.logic(b & 0x10u, 1);
        return !this->flags.zf;
    }
    bool signed_lt_flag() const { return this->flags.sf != this->flags.of; }

    bool call_158290(Kept &kept) {
        routed(0x17c7d2u, 0x17c7d7u, 0x158290u);
        refresh(kept);
        this->flags.logic(this->gp[eax] & this->gp[eax], 4);
        return this->flags.zf;
    }
    std::uint32_t call_17dce0_first(std::uint32_t mode, Kept &kept) {
        auto &gp = this->gp;
        this->push(0x17c7efu, mode);
        gp[ecx] = this->slot(0x54u);
        this->push(0x17c7f4u, gp[ecx]);
        this->push(0x17c7f5u, kept.effect);
        routed(0x17c7f6u, 0x17c7fbu, 0x17dce0u);
        refresh(kept);
        return gp[eax];
    }
    std::uint32_t call_17dce0_next(std::uint32_t mode, Kept &kept) {
        auto &gp = this->gp;
        this->push(0x17ccc5u, mode);
        gp[eax] = this->slot(0x54u);
        this->push(0x17cccau, gp[eax]);
        this->push(0x17cccbu, kept.effect);
        routed(0x17ccccu, 0x17ccd1u, 0x17dce0u);
        refresh(kept);
        return gp[eax];
    }

    std::uint32_t lea_edx_pos(std::uint32_t loc) { return this->gp[edx] = loc + 0x30u; }
    std::uint32_t lea_ecx_fwd(std::uint32_t loc) { return this->gp[ecx] = loc + 0x0cu; }
    std::uint32_t lea_edx_up(std::uint32_t loc) { return this->gp[edx] = loc + 0x24u; }
    std::uint32_t add_ecx_4(std::uint32_t ptr) { return this->gp[ecx] = this->flags.plus(ptr, 4u, 4); }
    std::uint32_t mul_xmm1_f32(std::uint32_t, std::uint32_t) const { return xmm_bits(1); }

    bool node_is_none(std::uint32_t) {
        this->flags.minus(this->gp[eax] & 0xffffu, 0xffffu, 2);
        return this->flags.zf;
    }
    void call_17dd50(Kept &kept) {
        auto &gp = this->gp;
        gp[ecx] = this->slot(0x70u);
        gp[edx] = kept.effect;
        routed(0x17c8afu, 0x17c8b4u, 0x17dd50u);
        refresh(kept);
    }

    bool ucomiss_scale_ne_one(std::uint32_t, std::uint32_t one2) {
        this->flags.scalar_compare(this->s.xmm[1], scalar(one2), true);
        return true;
    }
    void scale_pos_if_needed(bool) {
        auto &gp = this->gp;
        auto &xmm = this->s.xmm;
        set_high_byte(gp[eax], this->flags.bits() | 2u);
        this->flags.logic(((gp[eax] >> 8u) & 0xffu) & 0x44u, 1);
        xmm[0] = xmm[2];
        xmm[4] = xmm[5];
        if (this->flags.pf) {
            this->reached(node_scale_other);
            xmm[0] = ordered_mul_ss(xmm[1], xmm[2]);
            xmm[4] = ordered_mul_ss(xmm[1], xmm[5]);
            xmm[3] = ordered_mul_ss(xmm[3], xmm[1]);
        } else {
            this->reached(node_scale_one);
        }
    }

    void fwd_finish_y() {
        auto &xmm = this->s.xmm;
        xmm[7] = ordered_mul_ss(xmm[2], xmm[5]);
        xmm[6] = ordered_add_ss(xmm[6], xmm[7]);
    }
    void fwd_finish_z() {
        auto &xmm = this->s.xmm;
        xmm[0] = ordered_add_ss(xmm[0], xmm[6]);
    }

    bool ucomiss_nonzero(std::uint32_t) {
        auto &xmm = this->s.xmm;
        xmm[2] = _mm_xor_ps(xmm[2], xmm[2]);
        this->flags.scalar_compare(xmm[1], xmm[2], true);
        set_high_byte(this->gp[eax], this->flags.bits() | 2u);
        this->flags.logic(((this->gp[eax] >> 8u) & 0xffu) & 0x44u, 1);
        return this->flags.pf;
    }

    std::uint32_t tag_entry_offset_edx_and_div(std::uint32_t td, std::uint32_t) {
        auto &gp = this->gp;
        auto &xmm = this->s.xmm;
        gp[edx] = this->flags.logic(td & logic::handle_mask, 4);
        xmm[3] = ordered_div_ss(xmm[3], xmm[1]);
        gp[edx] = this->flags.shift(gp[edx], 4u, 4);
        return gp[edx];
    }
    std::uint32_t tag_entry_offset_edx(std::uint32_t td) {
        auto &gp = this->gp;
        gp[edx] = this->flags.logic(td & logic::handle_mask, 4);
        gp[edx] = this->flags.shift(gp[edx], 4u, 4);
        return gp[edx];
    }

    void clamp_one_minus_t(Branch b_lo, Branch b_hi, Branch b_mid) {
        auto &xmm = this->s.xmm;
        xmm[1] = ordered_sub_ss(xmm[0], xmm[3]);
        this->flags.scalar_compare(xmm[2], xmm[1], false);
        if (!(this->flags.cf || this->flags.zf)) {
            this->reached(b_lo);
            xmm[1] = xmm[2];
        } else {
            this->flags.scalar_compare(xmm[1], xmm[0], false);
            if (!(this->flags.cf || this->flags.zf)) {
                this->reached(b_hi);
                xmm[1] = xmm[0];
            } else {
                this->reached(b_mid);
            }
        }
    }
    void clamp_one_minus_t_lens() { clamp_one_minus_t(lens_clamp_lo, lens_clamp_hi, lens_clamp_mid); }
    void clamp_one_minus_t_mgs2(std::uint32_t) {
        this->s.xmm[3] = ordered_div_ss(this->s.xmm[3], this->s.xmm[1]);
        clamp_one_minus_t(mgs2_clamp_lo, mgs2_clamp_hi, mgs2_clamp_mid);
        this->s.xmm[2] = this->s.xmm[1]; // 17CC2E
    }

    void call_17f8a0(Kept &kept) {
        this->s.xmm[0] = ordered_sub_ss(this->s.xmm[0], this->s.xmm[1]);
        routed(0x17cb5du, 0x17cb62u, 0x17f8a0u);
        refresh(kept);
    }
    std::uint32_t finish_lens_scale(std::uint32_t, std::uint32_t) const { return xmm_bits(1); }

    void submit_lens_3e9b0_2db80(std::uint32_t sc_sub, Kept &kept) {
        auto &gp = this->gp;
        this->push(0x17cb7eu, 0x3f800000u);
        this->push(0x17cb83u, sc_sub);
        const auto address = this->slot(0xb4u);
        const auto current = this->read4(Access::arg_effect_idx, address);
        const auto eff_idx = input ? input->current_handle(address, current) : current;
        this->push(0x17cb8bu, 0x3f800000u);
        gp[edx] = kept.effect + 0x24u;
        this->push(0x17cb93u, gp[edx]);
        gp[eax] = this->slot(0x48u);
        this->push(0x17cb98u, gp[eax]);
        this->push(0x17cb99u, kept.lens_count);
        (void)this->read4(Access::effect_48_lens, kept.effect + 0x48u);
        gp[ecx] = this->flags.logic(eff_idx & logic::handle_mask, 4);
        this->push(0x17cba3u, gp[ecx]);
        this->push(0x17cba4u, 1u);
        child(0x17cba6u, 0x17cbabu, 0x3e9b0u, [&](State &v) { direct(v, 0x3e9b0u); });
        refresh(kept);
        (void)this->read4(Access::part_tag_datum_lens, kept.part_ptr + 0x10u);
        gp[edi] = this->slot(0x34u);
        this->push(0x17cbb2u, gp[eax]);
        child(0x17cbb3u, 0x17cbb8u, 0x2db80u, [&](State &v) { direct(v, 0x2db80u); });
        refresh(kept);
    }
    std::uint32_t inc_eax(std::uint32_t v) { return this->gp[eax] = this->flags.increment(v, 4, false); }
    std::uint32_t set_esi(std::uint32_t v) { return this->gp[esi] = v; }

    std::uint32_t mul_xmm2_xmm1(std::uint32_t) const { return xmm_bits(2); }
    void scale_color_gb_mgs2(std::uint32_t, std::uint32_t) {}

    void submit_mgs2_42840(std::uint32_t sc_m, std::uint32_t td_m, Kept &kept) {
        auto &gp = this->gp;
        this->push(0x17cc5fu, sc_m);
        const std::uint32_t e48 = this->read4(Access::effect_48_mgs2, kept.effect + 0x48u);
        gp[eax] = this->slot(0x18u);
        this->push(0x17cc67u, gp[eax]);
        this->push(0x17cc68u, td_m);
        this->push(0x17cc69u, e48);
        gp[edx] = this->slot(0x54u);
        gp[eax] = this->slot(0x38u);
        gp[ecx] = this->slot(0x48u);
        routed(0x17cc76u, 0x17cc7bu, 0x42840u);
        refresh(kept);
    }

    bool tdtl_dur_gt_zero(std::uint32_t) {
        auto &xmm = this->s.xmm;
        xmm[2] = _mm_xor_ps(xmm[2], xmm[2]);
        this->flags.scalar_compare(xmm[3], xmm[2], false);
        xmm[1] = xmm[0];
        return !(this->flags.cf || this->flags.zf);
    }
    void clamp_one_minus_t_tdtl(std::uint32_t, std::uint32_t) {
        clamp_one_minus_t(tdtl_clamp_lo, tdtl_clamp_hi, tdtl_clamp_mid);
    }
    void submit_tdtl_c6120(std::uint32_t e48, std::uint32_t td_t, Kept &kept) {
        this->push(0x17ccbau, e48);
        this->push(0x17ccbbu, td_t);
        routed(0x17ccbcu, 0x17ccc1u, 0xc6120u);
        refresh(kept);
    }

    std::uint32_t advance_part_loop(std::uint32_t pidx, std::uint32_t poff, std::uint32_t pcnt) {
        auto &gp = this->gp;
        gp[eax] = this->flags.increment(pidx, 4, false);
        gp[edx] = this->flags.plus(poff, logic::part_stride, 4);
        this->flags.minus(gp[eax], pcnt, 4);
        return gp[eax];
    }

    void epilogue(bool popped_ebx) {
        auto &gp = this->gp;
        if (popped_ebx) gp[ebx] = this->pop(0x17ccf8u);
        gp[edi] = this->pop(0x17ccf9u);
        gp[esi] = this->pop(0x17ccfau);
        gp[ebp] = this->pop(0x17ccfbu);
        gp[esp] = this->flags.plus(gp[esp], 0x94u, 4);
        this->ret(0x17cd02u, 8u);
        this->publish(0x17cd02u);
    }

    void hit_no_parts() { this->reached(no_parts); }
    void hit_part_tag_lens() { this->reached(part_tag_lens); }
    void hit_part_tag_mgs2() { this->reached(part_tag_mgs2); }
    void hit_part_tag_tdtl() { this->reached(part_tag_tdtl); }
    void hit_part_tag_other() { this->reached(part_tag_other); }
    void hit_part_datum_none() { this->reached(part_datum_none); }
    void hit_loc_idx_neg() { this->reached(loc_idx_neg); }
    void hit_loc_idx_oob() { this->reached(loc_idx_oob); }
    void hit_owner_obj_none() { this->reached(owner_obj_none); }
    void hit_owner_obj_mismatch() { this->reached(owner_obj_mismatch); }
    void hit_mode_158290_zero() { this->reached(mode_158290_zero); }
    void hit_mode_158290_nonzero() { this->reached(mode_158290_nonzero); }
    void hit_loc_first_null() { this->reached(loc_first_null); }
    void hit_scale_flag_set() { this->reached(scale_flag_set); }
    void hit_scale_flag_clear() { this->reached(scale_flag_clear); }
    void hit_mul_flag_set() { this->reached(mul_flag_set); }
    void hit_mul_flag_clear() { this->reached(mul_flag_clear); }
    void hit_node_none() { this->reached(node_none); }
    void hit_lens_cap_reached() { this->reached(lens_cap_reached); }
    void hit_lens_dur_zero() { this->reached(lens_dur_zero); }
    void hit_mgs2_dur_zero() { this->reached(mgs2_dur_zero); }
    void hit_mgs2_blocks_empty() { this->reached(mgs2_blocks_empty); }
    void hit_mgs2_block_flag10() { this->reached(mgs2_block_flag10); }
    void hit_tdtl_dur_nonpos() { this->reached(tdtl_dur_nonpos); }
    void hit_loc_next_present() { this->reached(loc_next_present); }
    void hit_loc_next_done() { this->reached(loc_next_done); }

    void run() {
        try {
            logic::submit_effect_attachments(*this);
        } catch (...) {
            if (!in_child) {
                this->s.gp = this->gp;
                this->s.flags = this->flags;
            }
            throw;
        }
    }
};

template<class State, class Reference, class Dispatch, class Direct>
bool bridge(State &s, Reference reference, Dispatch dispatch, Direct direct,
            const native_frame_marked_submission::Inputs *input = nullptr) {
    return run_owner(s, 0x17c710u, 0x17cd02u, reference_mode(), verify_mode(),
                     coverage(), summary(), reference,
                     [&](State &v, std::uint32_t *cursor, Trace<State> *trace) {
                         return Adapter<State, Dispatch, Direct>{v, cursor, trace, dispatch, direct, input};
                     });
}

} // namespace halo2::native_effect_attachment_submit_detail
