#pragma once
// Thin ABI boundary for native TU1.5 character surface-slide solver (1FA510).
// EAX = vel_ctx, ECX = in_dir_ptr; stack args [ESP+4..+24] = phys_ctx,
// use_vel_ctx, out_normal, out_plane_index, out_push_float, out_object_index (RET 24).
// Direct children: 10F080 (RET 4), 1FB120 (RET 8), 1FAD40 (RET 24).
// HALO2_REFERENCE_CHARACTER_SURFACE_SLIDE=1 restores the translated body.
// HALO2_VERIFY_CHARACTER_SURFACE_SLIDE=1 verifies native execution against it.
#include "gameplay/native_tu15_small_queries_common.hpp"
#include "physics/runtime/native_tu15_character_surface_slide_systems.hpp"
#include "physics/runtime/native_tu15_slide_contacts.hpp"
#include "physics/runtime/native_tu15_matrix_leaves.hpp"
#include "physics/runtime/native_tu15_world_leaves.hpp"
#include <atomic>
#include <cmath>
#include <cstdint>
#include <iterator>

namespace halo2::native_character_surface_slide_detail {

using native_object_tick_detail::Trace;
using namespace native_object_tick_detail::boundary;
using native_small_queries_detail::flag;
using native_small_queries_detail::run_owner;
using native_small_queries_detail::VerifySummary;
using native_tu15_leaves::ordered_mul_ss;
using native_world_leaves_detail::ordered_add_ss;
namespace logic = halo2::native_character_surface_slide;
namespace fp_math = halo2::physics_step_detail;
using Access = logic::Access;
using Kept = logic::Kept;

inline bool reference_mode() {
    static const bool value = flag("HALO2_REFERENCE_CHARACTER_SURFACE_SLIDE");
    return value;
}
inline bool verify_mode() {
    static const bool value = flag("HALO2_VERIFY_CHARACTER_SURFACE_SLIDE");
    return value;
}

enum Branch : unsigned {
    use_vel_ctx,
    no_support_obj,
    support_vel_false,
    support_vel_true,
    no_preferred_surface,
    pref_no_contacts,
    pref_handle_miss,
    pref_not_walkable,
    pref_1fb120_false,
    pref_match_accept,
    def_bit3_no_phys_bit1,
    def_bit3_phys_bit1,
    phys_bit1_set,
    same_support_copy,
    vz_nonneg,
    vz_neg_damp,
    override_vel_nonzero,
    override_vel_zero,
    vel_too_small,
    vel_len_zero,
    enter_slide_loop,
    slide_no_contacts,
    slide_1fb120_false,
    slide_no_phys_bit1,
    slide_no_pref_surface,
    slide_surface_mismatch,
    slide_surface_match,
    slide_dot_above_thresh,
    slide_dot_not_better,
    slide_dot_better,
    slide_found_plane,
    stop_with_planes,
    stop_no_def_bit3,
    stop_zero_contacts,
    fallback_plane0,
    project_1_plane,
    project_2_planes,
    project_3_planes,
    cross_tiny,
    cross_normalize,
    final_no_contacts,
    final_1fb120_false,
    final_no_bit1,
    final_depth_skip,
    final_push_not_greater,
    final_push_update,
    final_no_obj,
    final_obj_first,
    final_obj_skip,
    final_obj_override_biped,
    ret_false_no_planes,
    ret_false_steep,
    ret_true,
    branch_count,
};

inline std::atomic<std::uint64_t> &coverage() {
    static std::atomic<std::uint64_t> value{0};
    return value;
}
inline VerifySummary &summary() {
    static VerifySummary value{"Character surface slide"};
    return value;
}

inline constexpr std::uint32_t sites[]{
    0x1fa518u, 0x1fa51fu, 0x1fa52au, 0x1fa52fu, 0x1fa532u, 0x1fa53au, 0x1fa53cu, 0x1fa53fu,
    0x1fa543u, 0x1fa54au, 0x1fa54eu, 0x1fa552u, 0x1fa557u, 0x1fa559u, 0x1fa55du, 0x1fa561u,
    0x1fa563u, 0x1fa566u, 0x1fa569u, 0x1fa56cu, 0x1fa573u, 0x1fa576u, 0x1fa57du, 0x1fa583u,
    0x1fa58au, 0x1fa58eu, 0x1fa596u, 0x1fa59eu, 0x1fa5b4u, 0x1fa5bau, 0x1fa5c0u, 0x1fa5c6u,
    0x1fa5ccu, 0x1fa5d2u, 0x1fa5d8u, 0x1fa5deu, 0x1fa5e6u, 0x1fa5ecu, 0x1fa5f0u, 0x1fa5f6u,
    0x1fa5fcu, 0x1fa601u, 0x1fa607u, 0x1fa60du, 0x1fa612u, 0x1fa618u, 0x1fa61cu, 0x1fa620u,
    0x1fa624u, 0x1fa628u, 0x1fa62cu, 0x1fa630u, 0x1fa636u, 0x1fa63eu, 0x1fa646u, 0x1fa64cu,
    0x1fa652u, 0x1fa655u, 0x1fa65au, 0x1fa65du, 0x1fa662u, 0x1fa668u, 0x1fa66bu, 0x1fa675u,
    0x1fa688u, 0x1fa68eu, 0x1fa692u, 0x1fa69cu, 0x1fa6cfu, 0x1fa6d7u, 0x1fa6dcu, 0x1fa6e1u,
    0x1fa6f2u, 0x1fa6f8u, 0x1fa6feu, 0x1fa6a2u, 0x1fa6a8u, 0x1fa6aeu, 0x1fa6b4u, 0x1fa6b7u,
    0x1fa6c0u, 0x1fa706u, 0x1fa70cu, 0x1fa714u, 0x1fa717u, 0x1fa71eu, 0x1fa720u, 0x1fa724u,
    0x1fa727u, 0x1fa72au, 0x1fa730u, 0x1fa734u, 0x1fa73au, 0x1fa73eu, 0x1fa74bu, 0x1fa753u,
    0x1fa75du, 0x1fa762u, 0x1fa767u, 0x1fa76cu, 0x1fa772u, 0x1fa778u, 0x1fa780u, 0x1fa785u,
    0x1fa78au, 0x1fa7b5u, 0x1fa7b7u, 0x1fa7bau, 0x1fa7beu, 0x1fa7c1u, 0x1fa7c7u, 0x1fa7cbu,
    0x1fa7d1u, 0x1fa7d5u, 0x1fa7dbu, 0x1fa7dfu, 0x1fa7e3u, 0x1fa7e7u, 0x1fa7edu, 0x1fa7f1u,
    0x1fa7f9u, 0x1fa7ffu, 0x1fa80fu, 0x1fa815u, 0x1fa837u, 0x1fa83du, 0x1fa843u, 0x1fa84fu,
    0x1fa853u, 0x1fa857u, 0x1fa85bu, 0x1fa85fu, 0x1fa865u, 0x1fa869u, 0x1fa86fu, 0x1fa873u,
    0x1fa880u, 0x1fa888u, 0x1fa890u, 0x1fa896u, 0x1fa89eu, 0x1fa8a6u, 0x1fa8b0u, 0x1fa8b6u,
    0x1fa8b9u, 0x1fa8c2u, 0x1fa8c6u, 0x1fa8cau, 0x1fa8d0u, 0x1fa8d4u, 0x1fa8d7u, 0x1fa8dau,
    0x1fa8dfu, 0x1fa8f3u, 0x1fa8fau, 0x1fa902u, 0x1fa906u, 0x1fa90du, 0x1fa911u, 0x1fa916u,
    0x1fa927u, 0x1fa92du, 0x1fa935u, 0x1fa942u, 0x1fa94du, 0x1fa951u, 0x1fa957u, 0x1fa95du,
    0x1fa961u, 0x1fa965u, 0x1fa96du, 0x1fa971u, 0x1fa97au, 0x1fa97eu, 0x1fa988u, 0x1fa98fu,
    0x1fa999u, 0x1fa99du, 0x1fa9a9u, 0x1fa9acu, 0x1fa9c2u, 0x1fa9c8u, 0x1fa9d0u, 0x1fa9d5u,
    0x1fa9dau, 0x1fa9eau, 0x1fa9f0u, 0x1fa9f4u, 0x1fa9fau, 0x1faa02u, 0x1faa08u, 0x1faa0cu,
    0x1faa14u, 0x1faa18u, 0x1faa1eu, 0x1faa22u, 0x1faa26u, 0x1faa2cu, 0x1faa32u, 0x1faa38u,
    0x1faa3eu, 0x1faa44u, 0x1faa4bu, 0x1faa4du, 0x1faa51u, 0x1faa5fu, 0x1faa70u, 0x1faa74u,
    0x1faa81u, 0x1faa88u, 0x1faa90u, 0x1faa93u, 0x1faa96u, 0x1faa9bu, 0x1faa9fu, 0x1faaa1u,
    0x1faaa4u, 0x1faaa6u, 0x1faaabu, 0x1faaafu, 0x1faab5u, 0x1faab7u, 0x1faabau, 0x1faabcu,
    0x1faac1u, 0x1faac5u, 0x1faacbu, 0x1faacfu, 0x1faad3u, 0x1faad9u, 0x1faaddu, 0x1faae5u,
    0x1faaebu, 0x1faaf7u, 0x1faaffu, 0x1fab08u, 0x1fab18u, 0x1fab2fu, 0x1fab4fu, 0x1fab57u,
    0x1fab5cu, 0x1fab61u, 0x1fab71u, 0x1fab8au, 0x1fab90u, 0x1fab98u, 0x1faba2u, 0x1faba9u,
    0x1fabafu, 0x1fabccu, 0x1fabcfu, 0x1fabd5u, 0x1fabd8u, 0x1fabddu, 0x1fabe6u, 0x1fabf1u,
    0x1fabfbu, 0x1fac01u, 0x1fac10u, 0x1fac16u, 0x1fac1au, 0x1fac1du, 0x1fac22u, 0x1fac26u,
    0x1fac41u, 0x1fac46u, 0x1fac4cu, 0x1fac51u, 0x1fac57u, 0x1fac64u, 0x1fac6au, 0x1fac7fu,
    0x1fac87u, 0x1fac8du, 0x1fac94u, 0x1fac99u, 0x1fac9du, 0x1faca5u, 0x1facacu, 0x1facb1u,
    0x1facb7u, 0x1facc4u, 0x1facd4u, 0x1facd6u, 0x1facdau, 0x1face1u, 0x1face5u, 0x1face9u,
    0x1facf2u, 0x1facfcu, 0x1fad04u, 0x1fad0bu, 0x1fad0eu, 0x1fad13u,
};
static_assert(std::size(sites) == unsigned(Access::count));

inline __m128 scalar(std::uint32_t bits) { return _mm_set_ss(fp_math::f(bits)); }
inline __m128 ordered_sub_ss(__m128 a, __m128 b) { return _mm_sub_ss(a, b); }
inline __m128 ordered_div_ss(__m128 a, __m128 b) { return _mm_div_ss(a, b); }
inline void set_high_byte(std::uint32_t &reg, std::uint32_t v) { reg = (reg & 0xffff00ffu) | ((v & 0xffu) << 8u); }

template<class State, class Direct>
struct Adapter : Port<State> {
    Direct &direct;
    using Contacts=native_slide_contacts::Calls<State>;
    using Site=native_slide_contacts::Site;
    bool direct_test(Site site,std::uint32_t radius,std::uint32_t flags,Kept& kept) {
        const auto* calls=Contacts::available(*this);
        if(!calls || !calls->test(calls->owner,this->s,this->gp,this->flags,
                {site,kept.phys_ctx,kept.vel_ctx,kept.contact_ptr,radius,flags}))return false;
        refresh(kept);
        return true;
    }

    Adapter(State &state, std::uint32_t *cursor, Trace<State> *trace, Direct &dir)
        : Port<State>(state, cursor, trace, {}), direct(dir) {}

    std::uint32_t instruction(Access access, std::uint32_t) const { return sites[unsigned(access)]; }

    void loaded(Access access, std::uint32_t, std::uint32_t value) {
        auto &gp = this->gp;
        auto &xmm = this->s.xmm;
        auto &fp = this->s.fp;
        using enum Access;
        switch (access) {
        case ctx_havok_handle:
        case havok_table:
        case in_dir_y:
        case load_def_up_ptr:
        case def_up_z:
        case ctx_support_obj_1:
        case copy_base_x:
        case ctx_pref_surface_2:
        case pref_char_def:
        case pref_def_0c:
        case load_pref_idx:
        case cond_def_flags:
        case cond_phys_flags_w:
        case vec_474d1c_x_2:
        case vec_474d1c_z_2:
        case copy_norm_z:
        case slide_contact_count:
        case slide_char_def:
        case reload_nz_ptr_match:
        case reload_nz_ptr_dot:
        case reload_nz_ptr_skip:
        case reload_slide_count_step:
        case load_best_idx_after:
        case reload_slide_count_none:
        case reload_work_y_fb:
        case reload_best_idx_fb:
        case load_chosen_1:
        case load_slide_iter:
        case arg_out_normal_2:
        case final_phys_flags_1:
        case final_char_def_2:
        case arg_out_push_2:
        case load_final_idx_2:
        case load_plane_count_ret:
        case ret_char_def: gp[eax] = value; break;
        case in_dir_z:
        case arg_out_normal_1:
        case arg_out_plane_1:
        case copy_base_y:
        case pref_contact_count:
        case reload_pref_count:
        case load_474d1c_ptr:
        case copy_norm_x:
        case slide_pref_surf:
        case load_scan_idx_win:
        case load_scan_idx_step:
        case load_plane_count_none:
        case fb_def_flags:
        case reload_work_z_fb:
        case arg_out_plane_2:
        case load_plane_count_commit:
        case p2_contacts_ptr:
        case load_plane_count_call:
        case arg_use_vel_u32:
        case final_contact_count_1:
        case final_def_0c_2:
        case obj_table_ptr:
        case obj_table_data:
        case final_contact_count_2:
        case arg_out_normal_3: gp[ecx] = value; break;
        case havok_data:
        case in_dir_x:
        case arg_out_push_1:
        case def_up_x:
        case def_up_y:
        case arg_out_obj_1:
        case copy_base_z:
        case cond_char_def:
        case ctx_prev_support:
        case vec_474d1c_z_1:
        case vec_474d1c_y_2:
        case copy_norm_y:
        case slide_def_0c:
        case reload_scan_contact:
        case fb_char_def:
        case reload_work_x_fb:
        case load_chosen_0:
        case final_char_def_1:
        case arg_out_obj_2:
        case load_final_off_2:
        case reload_havok_final_step: gp[edx] = value; break;
        case pref_phys_flags:
        case reload_havok_pref:
        case slide_phys_flags:
        case reload_phys_flags_shr1:
        case load_scan_contact_step:
        case reload_havok_slide:
        case reload_havok_final:
        case load_final_off_1:
        case final_phys_flags_2: gp[ebx] = value; break;
        case arg_phys_ctx: gp[ebp] = value; break;
        case pref_contacts_ptr:
        case vec_474d1c_x_1:
        case vec_474d1c_y_1:
        case slide_contacts_ptr:
        case fb_contacts_ptr:
        case final_contacts_ptr:
        case final_contact_obj: gp[edi] = value; break;
        case arg_use_vel_ctx:
        case load_has_bit1: set_low_byte(gp[eax], value); break;
        case pref_arg_use_vel:
        case slide_arg_use_vel:
        case final_arg_use_vel:
        case obj_type_byte: set_low_byte(gp[ecx], value); break;
        case sub_plat_base_x:
        case sub_plat_base_y:
        case sub_plat_base_z:
        case sub_ctx_base_x:
        case sub_ctx_base_y:
        case sub_ctx_base_z:
        case pref_contact_nz:
        case pref_neg_scale:
        case ctx_override_z:
        case load_one_1:
        case load_best_dot_init:
        case slide_n_y:
        case fb_n_z:
        case p1_n_x:
        case load_one_2:
        case ret_out_normal_z: xmm[0] = scalar(value); break;
        case pref_n_y:
        case load_work_y_1:
        case reload_work_y_474d1c_1:
        case reload_work_y_474d1c_2:
        case reload_slide_z:
        case load_dot_thresh:
        case reload_best_dot:
        case p1_n_y:
        case load_cross_z_xmm:
        case final_n_z: xmm[1] = scalar(value); break;
        case pref_n_z:
        case load_work_z_1:
        case reload_work_z_474d1c_1:
        case reload_work_z_474d1c_2:
        case p1_n_z:
        case load_cross_y_xmm: xmm[2] = scalar(value); break;
        case pref_n_x:
        case load_work_x_1:
        case reload_work_x_474d1c_1:
        case reload_work_x_474d1c_2:
        case fb_neg_scale:
        case load_best_dot_proj:
        case reload_cross_x_raw: xmm[3] = scalar(value); break;
        case ctx_override_y:
        case fb_n_x:
        case load_work_x_proj: xmm[4] = scalar(value); break;
        case ctx_override_x:
        case reload_vel_len:
        case fb_n_y:
        case load_work_y_proj: xmm[5] = scalar(value); break;
        case load_slide_x_init:
        case load_slide_x_fb: xmm[6] = scalar(value); break;
        case load_slide_y_init:
        case load_slide_y_fb:
        case final_ctx_24: xmm[7] = scalar(value); break;
        case slide_n_x:
            xmm[1] = ordered_mul_ss(scalar(value), xmm[6]);
            xmm[0] = ordered_mul_ss(xmm[0], xmm[7]);
            xmm[0] = ordered_add_ss(xmm[0], xmm[1]);
            break;
        case slide_n_z:
            xmm[1] = ordered_mul_ss(xmm[1], scalar(value));
            xmm[0] = ordered_add_ss(xmm[0], xmm[1]);
            break;
        case norm_y_1:
        case norm_x_1:
        case norm_z_1:
        case p2_n0_y:
        case p2_n0_z_1:
        case p2_n1_x_1:
        case p2_n0_x_1:
        case p2_n0_x_2:
        case p2_n1_x_2:
        case cross_len_y_1:
        case cross_len_x_1:
            fp.push(fp_math::ext(fp_math::f(value)));
            break;
        case norm_y_2:
        case p2_n1_z_1:
        case p2_n0_z_2:
        case p2_n1_y_2:
        case cross_len_z:
            fp.st(0) = fp_math::mul(fp.st(0), fp_math::ext(fp_math::f(value)));
            break;
        case norm_x_2:
        case cross_len_y_2:
            fp.st(0) = fp_math::mul(fp.st(0), fp_math::ext(fp_math::f(value)));
            fp.st(1) = fp_math::add(fp.st(1), fp.st(0));
            fp.pop();
            break;
        case norm_z_2:
        case cross_len_x_2:
            fp.st(0) = fp_math::mul(fp.st(0), fp_math::ext(fp_math::f(value)));
            fp.st(1) = fp_math::add(fp.st(1), fp.st(0));
            fp.pop();
            fp.st(0) = physics_solver_detail::root(fp.st(0));
            break;
        case p2_n1_y_1:
        case p2_n1_z_2:
        case p2_n0_y_2:
            fp.st(0) = fp_math::mul(fp.st(0), fp_math::ext(fp_math::f(value)));
            fp.st(1) = fp_math::sub(fp.st(1), fp.st(0));
            fp.pop();
            break;
        case final_base_z:
            xmm[1] = ordered_mul_ss(xmm[1], scalar(value));
            break;
        case final_n_y:
            xmm[0] = scalar(value);
            break;
        case final_base_y:
            xmm[0] = ordered_mul_ss(xmm[0], scalar(value));
            break;
        case final_base_x:
            xmm[0] = scalar(value);
            break;
        case final_n_x:
            xmm[0] = ordered_mul_ss(xmm[0], scalar(value));
            break;
        case final_def_0c_f:
            xmm[7] = ordered_add_ss(xmm[7], scalar(value));
            break;
        case load_depth_offset:
            xmm[1] = ordered_sub_ss(xmm[7], scalar(value));
            break;
        case vel_ctx_sub_x:
            xmm[3] = ordered_sub_ss(xmm[3], scalar(value));
            break;
        case vel_ctx_sub_y:
            xmm[1] = ordered_sub_ss(xmm[1], scalar(value));
            break;
        case vel_ctx_sub_z:
            xmm[2] = ordered_sub_ss(xmm[2], scalar(value));
            break;
        case reload_cross_len:
            xmm[0] = ordered_div_ss(xmm[0], scalar(value));
            xmm[3] = xmm[0];
            break;
        case reload_cross_x_norm:
            xmm[3] = ordered_mul_ss(xmm[3], scalar(value));
            xmm[2] = ordered_mul_ss(xmm[2], xmm[0]);
            xmm[1] = ordered_mul_ss(xmm[1], xmm[0]);
            break;
        default: break;
        }
    }

    void stored(Access access, std::uint32_t, std::uint32_t) {
        if (access == Access::store_cross_x || access == Access::store_cross_y) {
            this->s.fp.pop();
        }
    }

    std::uint32_t read4(Access access, std::uint32_t addr) { return Memory<Adapter>{*this}.load32(access, addr); }
    std::uint32_t read1(Access access, std::uint32_t addr) { return Memory<Adapter>{*this}.load8(access, addr); }
    void write4(Access access, std::uint32_t addr, std::uint32_t val) { Memory<Adapter>{*this}.store32(access, addr, val); }
    void write1(Access access, std::uint32_t addr, std::uint32_t val) { Memory<Adapter>{*this}.store8(access, addr, val); }

    std::uint32_t slot(std::uint32_t offset) const { return this->gp[esp] + offset; }
    std::uint32_t xmm_bits(unsigned reg) const { return fp_math::u(_mm_cvtss_f32(this->s.xmm[reg])); }

    void refresh(Kept &kept) {
        auto &gp = this->gp;
        kept.havok_entry = gp[ebx];
        kept.phys_ctx = gp[ebp];
        kept.vel_ctx = gp[esi];
        kept.contact_ptr = gp[edi];
    }

    void prologue(Kept &kept, std::uint32_t &in_dir) {
        auto &gp = this->gp;
        gp[esp] = this->flags.minus(gp[esp], 0x64u, 4);
        this->s.xmm[6] = _mm_xor_ps(this->s.xmm[6], this->s.xmm[6]);
        this->push(0x1fa516u, gp[ebx]);
        this->push(0x1fa517u, gp[ebp]);
        kept.phys_ctx = this->read4(Access::arg_phys_ctx, this->slot(0x70u));
        this->push(0x1fa51cu, gp[esi]);
        gp[esi] = gp[eax];
        kept.vel_ctx = gp[esi];
        in_dir = gp[ecx];
    }

    void push_edi() { this->push(0x1fa589u, this->gp[edi]); }

    std::uint32_t mask_havok_idx(std::uint32_t handle) {
        auto &gp = this->gp;
        gp[eax] = this->flags.logic(handle & logic::handle_mask, 4);
        gp[ebx] = gp[eax] + gp[eax] * 4u;
        return gp[ebx];
    }
    std::uint32_t compute_havok_entry(std::uint32_t idx5, std::uint32_t base) {
        auto &gp = this->gp;
        gp[ebx] = this->flags.shift(idx5, 5u, 4);
        gp[ebx] = this->flags.plus(gp[ebx], base, 4);
        return gp[ebx];
    }

    bool test_byte_nz(std::uint32_t v) {
        this->flags.logic((v & 0xffu) & (v & 0xffu), 1);
        return !this->flags.zf;
    }
    bool test_dword_nz(std::uint32_t v) {
        this->flags.logic(v & v, 4);
        return !this->flags.zf;
    }
    bool test_signed_gt_zero(std::uint32_t v) {
        this->flags.logic(v & v, 4);
        return !(this->flags.zf || (this->flags.sf != this->flags.of));
    }
    bool is_none(std::uint32_t v) {
        this->flags.minus(v, logic::none, 4);
        return this->flags.zf;
    }
    bool cmp_equal(std::uint32_t a, std::uint32_t b) {
        this->flags.minus(a, b, 4);
        return this->flags.zf;
    }
    bool cmp_signed_lt(std::uint32_t a, std::uint32_t b) {
        this->flags.minus(a, b, 4);
        return this->flags.sf != this->flags.of;
    }
    bool signed_lt_flag() const { return this->flags.sf != this->flags.of; }
    bool zf_flag() const { return this->flags.zf; }

    std::uint32_t sub_f32_xmm0(std::uint32_t a, std::uint32_t b) {
        this->s.xmm[0] = ordered_sub_ss(scalar(a), scalar(b));
        return xmm_bits(0);
    }

    bool call_10f080(std::uint32_t support, Kept &kept) {
        auto &gp = this->gp;
        this->push(0x1fa5a6u, support);
        gp[edi] = this->slot(0x60u);
        this->call(0x1fa5abu, 0x1fa5b0u, 0x10f080u, [&](State &v) { direct(v, 0x10f080u); });
        refresh(kept);
        return test_byte_nz(gp[eax]);
    }

    bool comiss_gt(std::uint32_t a, std::uint32_t b) {
        this->flags.scalar_compare(scalar(a), scalar(b), false);
        return !(this->flags.cf || this->flags.zf);
    }
    bool comiss_gt_xmm1_xmm0(std::uint32_t lhs, std::uint32_t rhs) {
        this->flags.scalar_compare(scalar(lhs), scalar(rhs), false);
        return !(this->flags.cf || this->flags.zf);
    }
    bool comiss_gt_xmm0(std::uint32_t lhs, std::uint32_t rhs) {
        this->flags.scalar_compare(scalar(lhs), scalar(rhs), false);
        return !(this->flags.cf || this->flags.zf);
    }
    bool comiss_xmm6_gt_xmm2() {
        this->flags.scalar_compare(this->s.xmm[6], this->s.xmm[2], false);
        return !(this->flags.cf || this->flags.zf);
    }
    void mul_xmm2(std::uint32_t factor) {
        this->s.xmm[2] = ordered_mul_ss(this->s.xmm[2], scalar(factor));
    }

    bool call_1fb120_pref(std::uint32_t def_0c, std::uint32_t pflags, Kept &kept) {
        auto &gp = this->gp;
        if(direct_test(Site::preferred,def_0c,pflags,kept))return test_byte_nz(gp[eax]);
        this->push(0x1fa66eu, def_0c);
        gp[ecx] = kept.phys_ctx + 0x1cu;
        gp[ebx] = this->flags.right(pflags, 1u, 4, false);
        this->push(0x1fa674u, gp[ecx]);
        (void)this->read1(Access::pref_arg_use_vel, this->slot(0x84u));
        set_low_byte(gp[ebx], this->flags.logic(gp[ebx] & 1u, 1));
        gp[edx] = kept.contact_ptr;
        this->call(0x1fa681u, 0x1fa686u, 0x1fb120u, [&](State &v) { direct(v, 0x1fb120u); });
        refresh(kept);
        return test_byte_nz(gp[eax]);
    }
    void scale_pref_normal(std::uint32_t scale, std::uint32_t nx, std::uint32_t ny, std::uint32_t nz) {
        auto &xmm = this->s.xmm;
        xmm[0] = scalar(scale);
        xmm[3] = ordered_mul_ss(scalar(nx), xmm[0]);
        xmm[1] = ordered_mul_ss(scalar(ny), xmm[0]);
        xmm[2] = ordered_mul_ss(scalar(nz), xmm[0]);
    }
    std::uint32_t advance_pref_loop(std::uint32_t idx, std::uint32_t &cptr, std::uint32_t count) {
        auto &gp = this->gp;
        gp[eax] = this->flags.increment(idx, 4, false);
        gp[edi] = this->flags.plus(cptr, logic::contact_stride, 4);
        cptr = gp[edi];
        this->flags.minus(gp[eax], count, 4);
        return gp[eax];
    }

    bool test_bit3(std::uint32_t flags_val) {
        auto &gp = this->gp;
        gp[eax] = this->flags.right(flags_val, 3u, 4, false);
        this->flags.logic(gp[eax] & 1u, 1);
        return !this->flags.zf;
    }
    bool test_bit3_ecx(std::uint32_t flags_val) {
        auto &gp = this->gp;
        gp[ecx] = this->flags.right(flags_val, 3u, 4, false);
        this->flags.logic(gp[ecx] & 1u, 1);
        return !this->flags.zf;
    }
    bool test_bit1_byte(std::uint32_t b) {
        this->flags.logic(b & 2u, 1);
        return !this->flags.zf;
    }
    std::uint32_t mask_bit1_dword(std::uint32_t v) {
        this->gp[eax] = this->flags.logic(v & 2u, 4);
        return this->gp[eax];
    }
    void set_edx_copy(std::uint32_t ptr) { this->gp[edx] = ptr; }

    void sub_work_by_vel_ctx(std::uint32_t, std::uint32_t, std::uint32_t) {}

    bool override_len2_is_zero(std::uint32_t ox, std::uint32_t oy, std::uint32_t oz) {
        auto &xmm = this->s.xmm;
        xmm[5] = scalar(ox);
        xmm[4] = scalar(oy);
        xmm[0] = scalar(oz);
        xmm[7] = ordered_mul_ss(xmm[5], xmm[5]);
        xmm[5] = ordered_mul_ss(xmm[4], xmm[4]);
        xmm[4] = xmm[0];
        xmm[7] = ordered_add_ss(xmm[7], xmm[5]);
        xmm[4] = ordered_mul_ss(xmm[4], xmm[0]);
        xmm[7] = ordered_add_ss(xmm[7], xmm[4]);
        this->flags.scalar_compare(xmm[7], xmm[6], true);
        set_high_byte(this->gp[eax], this->flags.bits() | 2u);
        this->flags.logic(((this->gp[eax] >> 8u) & 0xffu) & 0x44u, 1);
        return !this->flags.pf;
    }

    std::uint32_t x87_vec_len(std::uint32_t, std::uint32_t, std::uint32_t,
                              std::uint32_t, std::uint32_t, std::uint32_t) {
        return fp_math::u(fp_math::spill(this->s.fp.st(0)));
    }

    void x87_fabs_st0() { this->s.fp.st(0) = std::fabs(this->s.fp.st(0)); }
    bool x87_eps_gt_abs_st0(std::uint32_t eps_bits) {
        auto &fp = this->s.fp;
        fp.push(fp_math::ext(fp_math::f(eps_bits)));
        this->s.flags = this->flags;
        this->s.compare_and_pop(fp.st(1));
        this->flags = this->s.flags;
        fp.pop();
        return !this->flags.cf && !this->flags.zf;
    }

    bool normalize_work_vel(std::uint32_t len_f, std::uint32_t one_f) {
        auto &xmm = this->s.xmm;
        xmm[5] = scalar(len_f);
        xmm[0] = scalar(one_f);
        this->flags.scalar_compare(xmm[5], xmm[6], true);
        xmm[0] = ordered_div_ss(xmm[0], xmm[5]);
        set_high_byte(this->gp[eax], this->flags.bits() | 2u);
        this->flags.logic(((this->gp[eax] >> 8u) & 0xffu) & 0x44u, 1);
        xmm[4] = xmm[0];
        xmm[1] = ordered_mul_ss(xmm[1], xmm[0]);
        xmm[4] = ordered_mul_ss(xmm[4], xmm[3]);
        xmm[0] = ordered_mul_ss(xmm[0], xmm[2]);
        return this->flags.pf;
    }

    std::uint32_t shr1_ebx(std::uint32_t v) {
        this->gp[ebx] = this->flags.right(v, 1u, 4, false);
        return this->gp[ebx];
    }
    void set_ecx_nz_ptr(std::uint32_t v) { this->gp[ecx] = v; }

    bool call_1fb120_slide(std::uint32_t def_0c, std::uint32_t pf_shr1, Kept &kept) {
        auto &gp = this->gp;
        if(direct_test(Site::scan,def_0c,pf_shr1,kept))return test_byte_nz(gp[eax]);
        (void)this->read1(Access::slide_arg_use_vel, this->slot(0x7cu));
        this->push(0x1fa8deu, def_0c);
        (void)this->read4(Access::reload_scan_contact, this->slot(0x24u));
        gp[eax] = kept.phys_ctx + 0x1cu;
        set_low_byte(gp[ebx], this->flags.logic(pf_shr1 & 1u, 1));
        this->push(0x1fa8e9u, gp[eax]);
        this->call(0x1fa8eau, 0x1fa8efu, 0x1fb120u, [&](State &v) { direct(v, 0x1fb120u); });
        refresh(kept);
        return test_byte_nz(gp[eax]);
    }

    std::uint32_t slide_plane_dot(std::uint32_t, std::uint32_t, std::uint32_t, std::uint32_t) const {
        return xmm_bits(0);
    }

    std::uint32_t add_eax_stride(std::uint32_t v) {
        this->gp[eax] = this->flags.plus(v, logic::contact_stride, 4);
        return this->gp[eax];
    }
    std::uint32_t inc_ecx(std::uint32_t v) {
        this->gp[ecx] = this->flags.increment(v, 4, false);
        return this->gp[ecx];
    }
    std::uint32_t add_ebx_stride(std::uint32_t v) {
        this->gp[ebx] = this->flags.plus(v, logic::contact_stride, 4);
        return this->gp[ebx];
    }

    void scale_fb_normal(std::uint32_t sc, std::uint32_t nx, std::uint32_t ny, std::uint32_t nz) {
        auto &xmm = this->s.xmm;
        xmm[3] = scalar(sc);
        xmm[4] = scalar(nx);
        xmm[5] = scalar(ny);
        xmm[0] = scalar(nz);
        xmm[1] = xmm[3];
        xmm[4] = ordered_mul_ss(xmm[4], xmm[3]);
        xmm[5] = ordered_mul_ss(xmm[5], xmm[1]);
    }
    void finish_fb_z() {
        this->s.xmm[0] = ordered_mul_ss(this->s.xmm[0], this->s.xmm[1]);
    }

    std::uint32_t commit_plane_step(std::uint32_t pcnt, std::uint32_t best_idx, std::uint32_t &cptr) {
        auto &gp = this->gp;
        gp[ecx] = this->flags.increment(pcnt, 4, false);
        gp[edx] = best_idx + best_idx * 8u;
        gp[eax] = this->flags.increment(gp[ecx], 4, true);
        gp[edi] = cptr + gp[edx] * 8u;
        cptr = gp[edi];
        return gp[ecx];
    }
    bool dec_eax_is_zero() {
        this->gp[eax] = this->flags.increment(this->gp[eax], 4, true);
        return this->flags.zf;
    }

    void project_1_plane_xy(std::uint32_t, std::uint32_t, std::uint32_t) {
        auto &xmm = this->s.xmm;
        xmm[0] = ordered_mul_ss(xmm[0], xmm[3]);
        xmm[6] = ordered_sub_ss(xmm[4], xmm[0]);
    }
    void project_1_plane_z(std::uint32_t wz) {
        auto &xmm = this->s.xmm;
        xmm[0] = scalar(wz);
        xmm[2] = ordered_mul_ss(xmm[2], xmm[3]);
        xmm[1] = ordered_mul_ss(xmm[1], xmm[3]);
        xmm[7] = xmm[5];
        xmm[0] = ordered_sub_ss(xmm[0], xmm[2]);
        xmm[7] = ordered_sub_ss(xmm[7], xmm[1]);
    }

    std::uint32_t compute_plane_normal_ptr_eax(std::uint32_t base, std::uint32_t idx1) {
        auto &gp = this->gp;
        gp[edx] = idx1 + idx1 * 8u;
        gp[eax] = 0x28u + base + gp[edx] * 8u;
        return gp[eax];
    }
    std::uint32_t compute_plane_off_edx(std::uint32_t idx0) {
        this->gp[edx] = idx0 + idx0 * 8u;
        return this->gp[edx];
    }
    std::uint32_t compute_plane_normal_ptr_ecx(std::uint32_t base, std::uint32_t off0) {
        this->gp[ecx] = 0x28u + base + off0 * 8u;
        return this->gp[ecx];
    }
    std::uint32_t x87_cross_comp(std::uint32_t, std::uint32_t, std::uint32_t, std::uint32_t) const {
        return fp_math::u(fp_math::spill(this->s.fp.st(0)));
    }
    std::uint32_t x87_cross_z_keep(std::uint32_t, std::uint32_t, std::uint32_t, std::uint32_t) const {
        return fp_math::u(fp_math::spill(this->s.fp.st(0)));
    }
    std::uint32_t x87_cross_len(std::uint32_t, std::uint32_t, std::uint32_t,
                                std::uint32_t, std::uint32_t) const {
        return fp_math::u(fp_math::spill(this->s.fp.st(0)));
    }
    void normalize_cross(std::uint32_t, std::uint32_t, std::uint32_t) {}

    void project_2_planes_xy() {
        auto &xmm = this->s.xmm;
        xmm[0] = ordered_mul_ss(xmm[2], xmm[5]);
        xmm[5] = ordered_mul_ss(xmm[3], xmm[4]);
        xmm[4] = xmm[1];
    }
    void project_2_planes_finish(std::uint32_t wz) {
        auto &xmm = this->s.xmm;
        xmm[4] = ordered_mul_ss(xmm[4], scalar(wz));
        xmm[0] = ordered_add_ss(xmm[0], xmm[5]);
        xmm[0] = ordered_add_ss(xmm[0], xmm[4]);
        xmm[3] = ordered_mul_ss(xmm[3], xmm[0]);
        xmm[2] = ordered_mul_ss(xmm[2], xmm[0]);
        xmm[1] = ordered_mul_ss(xmm[1], xmm[0]);
        xmm[6] = xmm[3];
        xmm[7] = xmm[2];
    }

    std::uint32_t inc_eax_cmp3(std::uint32_t iter) {
        auto &gp = this->gp;
        gp[eax] = this->flags.increment(iter, 4, false);
        this->flags.minus(gp[eax], 3u, 4);
        return gp[eax];
    }

    void call_1fad40(std::uint32_t out_n, std::uint32_t pcnt, Kept &kept) {
        auto &gp = this->gp;
        if(const auto* calls=Contacts::available(*this);
           calls && calls->normal(calls->owner,this->s,gp,this->flags,
                                  {kept.phys_ctx,kept.vel_ctx,pcnt,out_n})) {
            refresh(kept);
            this->s.xmm[6]=_mm_setzero_ps();
            return;
        }
        this->push(0x1fabadu, out_n);
        this->push(0x1fabaeu, pcnt);
        const std::uint32_t arg1_u32 = this->read4(Access::arg_use_vel_u32, this->slot(0x84u));
        gp[edx] = this->slot(0x70u);
        this->push(0x1fabbau, gp[edx]);
        gp[eax] = this->slot(0x44u);
        this->push(0x1fabbfu, gp[eax]);
        this->push(0x1fabc0u, arg1_u32);
        this->push(0x1fabc1u, kept.phys_ctx);
        gp[eax] = kept.vel_ctx;
        this->call(0x1fabc4u, 0x1fabc9u, 0x1fad40u, [&](State &v) { direct(v, 0x1fad40u); });
        refresh(kept);
        this->s.xmm[6] = _mm_xor_ps(this->s.xmm[6], this->s.xmm[6]);
    }

    std::uint32_t final_init_bit1(std::uint32_t pflags, std::uint32_t, std::uint32_t) {
        auto &gp = this->gp;
        gp[eax] = this->flags.right(pflags, 1u, 4, false);
        set_low_byte(gp[eax], this->flags.logic(gp[eax] & 1u, 1));
        return gp[eax] & 0xffu;
    }
    bool final_zero_and_cmp(std::uint32_t cnt) {
        auto &gp = this->gp;
        gp[eax] = this->flags.logic(gp[eax] ^ gp[eax], 4);
        this->flags.minus(cnt, gp[eax], 4);
        return !(this->flags.zf || (this->flags.sf != this->flags.of));
    }
    std::uint32_t add_edi_ebx(std::uint32_t base, std::uint32_t off) {
        this->gp[edi] = this->flags.plus(base, off, 4);
        return this->gp[edi];
    }

    bool call_1fb120_final(std::uint32_t def_0c, std::uint32_t pf2, Kept &kept) {
        auto &gp = this->gp;
        if(direct_test(Site::final,def_0c,pf2,kept))return test_byte_nz(gp[eax]);
        this->push(0x1fac25u, def_0c);
        (void)this->read1(Access::final_arg_use_vel, this->slot(0x80u));
        gp[eax] = kept.phys_ctx + 0x1cu;
        gp[ebx] = this->flags.right(pf2, 1u, 4, false);
        set_low_byte(gp[ebx], this->flags.logic(gp[ebx] & 1u, 1));
        this->push(0x1fac35u, gp[eax]);
        gp[edx] = kept.contact_ptr;
        this->call(0x1fac38u, 0x1fac3du, 0x1fb120u, [&](State &v) { direct(v, 0x1fb120u); });
        refresh(kept);
        return test_byte_nz(gp[eax]);
    }

    void final_dot_yz(std::uint32_t, std::uint32_t, std::uint32_t, std::uint32_t) {
        this->s.xmm[1] = ordered_add_ss(this->s.xmm[1], this->s.xmm[0]);
    }
    std::uint32_t final_dot_x_neg(std::uint32_t, std::uint32_t) {
        auto &xmm = this->s.xmm;
        xmm[1] = ordered_add_ss(xmm[1], xmm[0]);
        xmm[0] = ordered_sub_ss(xmm[6], xmm[1]);
        return xmm_bits(0);
    }
    bool final_depth_gt(std::uint32_t, std::uint32_t cdepth) {
        this->flags.scalar_compare(this->s.xmm[1], scalar(cdepth), false);
        return !(this->flags.cf || this->flags.zf);
    }

    std::uint32_t obj_idx_mul3(std::uint32_t cobj) {
        auto &gp = this->gp;
        gp[eax] = this->flags.logic(cobj & logic::handle_mask, 4);
        gp[eax] = gp[eax] + gp[eax] * 2u;
        return gp[eax];
    }
    bool obj_type_is_biped(std::uint32_t otype) {
        auto &gp = this->gp;
        gp[ebx] = 1u;
        gp[ebx] = this->flags.shift(gp[ebx], otype & 0xffu, 4);
        this->flags.logic(gp[ebx] & 1u, 1);
        return !this->flags.zf;
    }

    std::uint32_t add_edx_stride(std::uint32_t off) {
        this->gp[edx] = this->flags.plus(off, logic::contact_stride, 4);
        return this->gp[edx];
    }
    std::uint32_t inc_eax_cmp_ecx(std::uint32_t k, std::uint32_t lim) {
        auto &gp = this->gp;
        gp[eax] = this->flags.increment(k, 4, false);
        this->flags.minus(gp[eax], lim, 4);
        return gp[eax];
    }

    void epilogue(bool ok) {
        auto &gp = this->gp;
        if (ok) {
            gp[edi] = this->pop(0x1fad19u);
            gp[esi] = this->pop(0x1fad1au);
            gp[ebp] = this->pop(0x1fad1bu);
            gp[eax] = 1u;
            gp[ebx] = this->pop(0x1fad21u);
            gp[esp] = this->flags.plus(gp[esp], 0x64u, 4);
            this->ret(0x1fad25u, 24u);
            this->publish(0x1fad25u);
        } else {
            gp[edi] = this->pop(0x1fad28u);
            gp[esi] = this->pop(0x1fad29u);
            gp[ebp] = this->pop(0x1fad2au);
            gp[eax] = this->flags.logic(gp[eax] ^ gp[eax], 4);
            gp[ebx] = this->pop(0x1fad2du);
            gp[esp] = this->flags.plus(gp[esp], 0x64u, 4);
            this->ret(0x1fad31u, 24u);
            this->publish(0x1fad31u);
        }
    }

    void hit_use_vel_ctx() { this->reached(use_vel_ctx); }
    void hit_no_support_obj() { this->reached(no_support_obj); }
    void hit_support_vel_false() { this->reached(support_vel_false); }
    void hit_support_vel_true() { this->reached(support_vel_true); }
    void hit_no_preferred_surface() { this->reached(no_preferred_surface); }
    void hit_pref_no_contacts() { this->reached(pref_no_contacts); }
    void hit_pref_handle_miss() { this->reached(pref_handle_miss); }
    void hit_pref_not_walkable() { this->reached(pref_not_walkable); }
    void hit_pref_1fb120_false() { this->reached(pref_1fb120_false); }
    void hit_pref_match_accept() { this->reached(pref_match_accept); }
    void hit_def_bit3_no_phys_bit1() { this->reached(def_bit3_no_phys_bit1); }
    void hit_def_bit3_phys_bit1() { this->reached(def_bit3_phys_bit1); }
    void hit_phys_bit1_set() { this->reached(phys_bit1_set); }
    void hit_same_support_copy() { this->reached(same_support_copy); }
    void hit_vz_nonneg() { this->reached(vz_nonneg); }
    void hit_vz_neg_damp() { this->reached(vz_neg_damp); }
    void hit_override_vel_nonzero() { this->reached(override_vel_nonzero); }
    void hit_override_vel_zero() { this->reached(override_vel_zero); }
    void hit_vel_too_small() { this->reached(vel_too_small); }
    void hit_vel_len_zero() { this->reached(vel_len_zero); }
    void hit_enter_slide_loop() { this->reached(enter_slide_loop); }
    void hit_slide_no_contacts() { this->reached(slide_no_contacts); }
    void hit_slide_1fb120_false() { this->reached(slide_1fb120_false); }
    void hit_slide_no_phys_bit1() { this->reached(slide_no_phys_bit1); }
    void hit_slide_no_pref_surface() { this->reached(slide_no_pref_surface); }
    void hit_slide_surface_mismatch() { this->reached(slide_surface_mismatch); }
    void hit_slide_surface_match() { this->reached(slide_surface_match); }
    void hit_slide_dot_above_thresh() { this->reached(slide_dot_above_thresh); }
    void hit_slide_dot_not_better() { this->reached(slide_dot_not_better); }
    void hit_slide_dot_better() { this->reached(slide_dot_better); }
    void hit_slide_found_plane() { this->reached(slide_found_plane); }
    void hit_stop_with_planes() { this->reached(stop_with_planes); }
    void hit_stop_no_def_bit3() { this->reached(stop_no_def_bit3); }
    void hit_stop_zero_contacts() { this->reached(stop_zero_contacts); }
    void hit_fallback_plane0() { this->reached(fallback_plane0); }
    void hit_project_1_plane() { this->reached(project_1_plane); }
    void hit_project_2_planes() { this->reached(project_2_planes); }
    void hit_project_3_planes() { this->reached(project_3_planes); }
    void hit_cross_tiny() { this->reached(cross_tiny); }
    void hit_cross_normalize() { this->reached(cross_normalize); }
    void hit_final_no_contacts() { this->reached(final_no_contacts); }
    void hit_final_1fb120_false() { this->reached(final_1fb120_false); }
    void hit_final_no_bit1() { this->reached(final_no_bit1); }
    void hit_final_depth_skip() { this->reached(final_depth_skip); }
    void hit_final_push_not_greater() { this->reached(final_push_not_greater); }
    void hit_final_push_update() { this->reached(final_push_update); }
    void hit_final_no_obj() { this->reached(final_no_obj); }
    void hit_final_obj_first() { this->reached(final_obj_first); }
    void hit_final_obj_skip() { this->reached(final_obj_skip); }
    void hit_final_obj_override_biped() { this->reached(final_obj_override_biped); }
    void hit_ret_false_no_planes() { this->reached(ret_false_no_planes); }
    void hit_ret_false_steep() { this->reached(ret_false_steep); }
    void hit_ret_true() { this->reached(ret_true); }

    void run() {
        logic::solve_character_surface_slide(*this);
    }
};

template<class State, class Reference, class Direct>
bool bridge(State &s, Reference reference, Direct direct) {
    return run_owner(s, 0x1fa510u, 0x1fad31u, reference_mode(), verify_mode(),
                     coverage(), summary(), reference,
                     [&](State &v, std::uint32_t *cursor, Trace<State> *trace) {
                         return Adapter<State, Direct>{v, cursor, trace, direct};
                     });
}

} // namespace halo2::native_character_surface_slide_detail
