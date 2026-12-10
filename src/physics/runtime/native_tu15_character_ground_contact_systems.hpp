#pragma once
// Native TU1.5 character ground-contact & walking surface evaluator (1F9C80).
// Evaluates contact points on the character's Havok component, selects the best
// walkable or dynamic/static ground contact, commits surface orientation via
// 122B60/1FA0B0 or falls back to 1FA510, invokes 1D9EC0, and reconciles ground
// object state when no surface handle is attached.
#include <cstdint>

namespace halo2::native_character_ground_contact {

inline constexpr std::uint32_t havok_components_global = 0x52be5cu;
inline constexpr std::uint32_t default_up_global = 0x474d10u;
inline constexpr std::uint32_t zero_vec_global = 0x474d04u;
inline constexpr std::uint32_t default_mat_addr = 0x48a0b0u;
inline constexpr std::uint32_t zero_constant = 0x46a0e8u;
inline constexpr std::uint32_t neg_init_addr = 0x44aac8u;
inline constexpr std::uint32_t walkable_thresh_addr = 0x46a720u;
inline constexpr std::uint32_t half_constant = 0x46a0ccu;
inline constexpr std::uint32_t depth_epsilon_addr = 0x46a0ecu;
inline constexpr std::uint32_t none = 0xffffffffu;
inline constexpr std::uint32_t handle_mask = 0xffffu;

enum class Access {
    ctx_havok_handle,
    havok_table,
    havok_data,
    ctx_flags_1,
    arg_phys_state,
    save_havok_entry,
    vel_z_x87,
    init_vel_nonzero,
    vel_y_x87,
    vel_x_x87,
    load_zero_x87,
    clear_vel_nonzero,
    arg_out_ctx_1,
    out_flags_1,
    store_out_flags_clr0,
    havok_body_ptr,
    load_def_up_1,
    def_up_1_x,
    load_neg_init,
    store_state_up_x_1,
    def_up_1_y,
    store_state_up_y_1,
    def_up_1_z,
    store_state_up_z_1,
    load_def_mat_1,
    store_state_mat_1,
    store_state_58_1,
    init_best_idx,
    init_best_any_idx,
    store_state_70_1,
    ctx_mode_ptr,
    ctx_mode_flags,
    save_biped_flag,
    havok_contact_count,
    init_best_walkable,
    init_best_dynamic,
    save_contact_count,
    havok_contacts_ptr_1,
    save_contacts_ptr,
    contact_nz_1,
    vel_z_dot,
    contact_ny_1,
    vel_y_dot,
    vel_x_dot,
    contact_nx_1,
    contact_nz_2,
    ctx_motion_z,
    contact_flags_1,
    reload_biped_flag_1,
    contact_ny_2,
    ctx_motion_y,
    ctx_motion_x,
    contact_nx_2,
    ctx_motion_dt,
    contact_flags_2,
    load_walkable_thresh,
    store_walkable_1,
    store_walkable_0,
    contact_nz_3,
    store_best_any_idx,
    contact_body_handle,
    load_walkable_cur,
    reload_biped_flag_2,
    contact_ny_3,
    vel_y_xy,
    load_half_xy,
    reload_best_walkable_1,
    contact_depth_x87,
    load_depth_eps_x87,
    reload_walkable_accept,
    contact_nz_accept,
    store_best_idx,
    store_best_walkable,
    store_best_dynamic,
    reload_best_dynamic_1,
    contact_nz_dyn,
    reload_best_walkable_2,
    reload_best_dynamic_2,
    contact_nz_static,
    reload_contact_count,
    reload_best_idx_1,
    reload_best_walkable_3,
    reload_contacts_ptr,
    best_n_x,
    best_n_y,
    best_n_z,
    store_tmp_n_x,
    load_def_up_2,
    store_tmp_n_z,
    store_tmp_n_y,
    ctx_havok_handle_2,
    reload_havok_entry_1,
    reload_havok_entry_2,
    arg_out_ctx_2,
    load_vel_nonzero_arg,
    reload_best_any_idx,
    ctx_havok_handle_3,
    reload_best_idx_2,
    load_state_70,
    load_zero_70,
    arg_out_ctx_3,
    out_flags_or2_load,
    out_flags_or2_store,
    reload_best_walkable_4,
    arg_out_ctx_4,
    store_out_best_idx,
    out_flags_or1_fb_load,
    out_flags_or1_fb_store,
    ctx_flags_2,
    load_def_up_3,
    def_up_3_x,
    store_state_up_x_2,
    def_up_3_y,
    store_state_up_y_2,
    def_up_3_z,
    store_state_up_z_2,
    load_def_mat_2,
    store_state_mat_2,
    store_state_58_2,
    store_state_70_2,
    arg_out_ctx_5,
    out_flags_or1_air_load,
    out_flags_or1_air_store,
    arg_out_ctx_6,
    out_flags_clr0_d9_load,
    out_flags_clr0_d9_store,
    ctx_surface_handle_1,
    load_zero_vec_ptr,
    zero_vec_1_x,
    store_state_0_1x,
    zero_vec_1_y,
    store_state_0_1y,
    zero_vec_1_z,
    arg_out_ctx_7,
    store_state_0_1z,
    out_flags_check_b0,
    out_best_idx_check,
    ctx_ground_obj,
    havok_contacts_ptr_2,
    contact_obj_cmp,
    ctx_surface_handle_2,
    store_out_ground_obj,
    zero_vec_2_x,
    store_state_0_2x,
    zero_vec_2_y,
    store_state_0_2y,
    zero_vec_2_z,
    store_state_0_2z,
    count,
};

struct Kept {
    std::uint32_t havok_entry{};
    std::uint32_t phys_state{};
    std::uint32_t ctx{};
};

template<class Memory, class Frame>
void evaluate_ground_contact(Memory &memory, Frame &frame, std::uint32_t ctx) {
    using enum Access;
    frame.open_frame();
    const auto hhandle = memory.load32(ctx_havok_handle, ctx + 0x40u);
    frame.save_ebx();
    const auto hoff = frame.havok_offset_lo(hhandle);
    const auto htbl = memory.load32(havok_table, havok_components_global);
    const auto hdata = memory.load32(havok_data, htbl + 0x44u);
    const auto cflags = memory.load32(ctx_flags_1, ctx + 0x18u);
    frame.shift_and_save_ebp(hoff);
    Kept kept{};
    kept.ctx = ctx;
    kept.phys_state = memory.load32(arg_phys_state, frame.slot(0x34u));
    kept.havok_entry = frame.finish_havok_entry_and_save_esi(hdata, cflags);
    memory.store32(save_havok_entry, frame.slot(0x10u), kept.havok_entry);

    const bool skip_scan = frame.gate_skip_ground_scan(cflags);

    frame.push_x87(memory.load32(vel_z_x87, kept.phys_state + 8u));
    memory.store8(init_vel_nonzero, frame.slot(0x18u), 1u);
    frame.push_x87(memory.load32(vel_y_x87, kept.phys_state + 4u));
    frame.push_x87(memory.load32(vel_x_x87, kept.phys_state));
    frame.compute_vel_len_x87();
    const auto zero_b = memory.load32(load_zero_x87, zero_constant);
    if (frame.vel_len_is_zero(zero_b)) {
        memory.store8(clear_vel_nonzero, frame.slot(0x18u), 0u);
    }

    const auto out1 = memory.load32(arg_out_ctx_1, frame.slot(0x3cu));
    const auto of1 = memory.load32(out_flags_1, out1 + 4u);
    const auto of1_clr = frame.clear_out_bit0_and_test_skip(of1, skip_scan);
    memory.store32(store_out_flags_clr0, out1 + 4u, of1_clr);

    if (!skip_scan) {
        const auto bptr = memory.load32(havok_body_ptr, kept.havok_entry + 0x70u);
        const auto dup1 = memory.load32(load_def_up_1, default_up_global);
        const auto dup1x = memory.load32(def_up_1_x, dup1);
        frame.zero_xmm3();
        frame.set_xmm0(memory.load32(load_neg_init, neg_init_addr));
        const auto dst_up1 = frame.set_edx_only(kept.phys_state + 0x64u);
        memory.store32(store_state_up_x_1, dst_up1, dup1x);
        memory.store32(store_state_up_y_1, dst_up1 + 4u, memory.load32(def_up_1_y, dup1 + 4u));
        memory.store32(store_state_up_z_1, dst_up1 + 8u, memory.load32(def_up_1_z, dup1 + 8u));
        const auto dmat1 = memory.load16(load_def_mat_1, default_mat_addr);
        const auto all_ones = frame.set_eax_none();
        memory.store16(store_state_mat_1, kept.phys_state + 0x60u, dmat1);
        memory.store32(store_state_58_1, kept.phys_state + 0x58u, all_ones);
        memory.store32(init_best_idx, frame.slot(0x14u), all_ones);
        memory.store32(init_best_any_idx, frame.slot(0x1cu), all_ones);
        memory.store32(store_state_70_1, kept.phys_state + 0x70u, frame.xmm_bits(3u));

        const auto mptr = memory.load32(ctx_mode_ptr, kept.ctx);
        const auto mflags = memory.load32(ctx_mode_flags, mptr);
        const auto biped_b = frame.extract_biped_flag(mflags);
        memory.store8(save_biped_flag, frame.slot(0x0fu), biped_b);

        const auto ccount = memory.load32(havok_contact_count, kept.havok_entry + 0x8cu);
        const auto vel_ptr = frame.init_contact_loop(bptr, ccount);
        memory.store8(init_best_walkable, frame.slot(0x38u), 0u);
        memory.store8(init_best_dynamic, frame.slot(0x0eu), 0u);
        frame.broadcast_neg_init();
        memory.store32(save_contact_count, frame.slot(0x20u), ccount);

        bool committed_walkable = false;
        if (frame.has_contacts()) {
            const auto carr = memory.load32(havok_contacts_ptr_1, kept.havok_entry + 0x88u);
            memory.store32(save_contacts_ptr, frame.slot(0x24u), carr);
            auto cptr = frame.init_contact_ptr(carr);
            std::uint32_t cidx = 0u;

            do {
                frame.set_xmm2(memory.load32(contact_nz_1, cptr));
                frame.mul_xmm2(memory.load32(vel_z_dot, vel_ptr + 8u));
                frame.set_xmm1(memory.load32(contact_ny_1, cptr - 4u));
                frame.mul_xmm1(memory.load32(vel_y_dot, vel_ptr + 4u));
                frame.set_xmm0(memory.load32(vel_x_dot, vel_ptr));
                frame.mul_xmm0(memory.load32(contact_nx_1, cptr - 8u));
                frame.set_xmm7(memory.load32(contact_nz_2, cptr));
                frame.mul_xmm7(memory.load32(ctx_motion_z, kept.ctx + 0x30u));
                const auto cf1 = memory.load8(contact_flags_1, cptr + 0x14u);
                const auto bf1 = memory.load8(reload_biped_flag_1, frame.slot(0x0fu));
                frame.contact_vel_dot_finish();
                frame.set_xmm2(memory.load32(contact_ny_2, cptr - 4u));
                frame.contact_mot_y(memory.load32(ctx_motion_y, kept.ctx + 0x2cu));
                frame.set_xmm2(memory.load32(ctx_motion_x, kept.ctx + 0x28u));
                frame.contact_mot_x(memory.load32(contact_nx_2, cptr - 8u), cf1);
                frame.contact_mot_dt(memory.load32(ctx_motion_dt, kept.ctx + 0x34u), bf1);

                bool check_thresh = true;
                if (frame.biped_flag_zero()) {
                    const auto cf2 = memory.load8(contact_flags_2, cptr + 0x14u);
                    check_thresh = frame.contact_has_walkable_bit(cf2);
                }
                if (check_thresh) {
                    const auto wthr = memory.load32(load_walkable_thresh, walkable_thresh_addr);
                    const bool ok = frame.compare_walkable_thresh(wthr);
                    memory.store8(store_walkable_1, frame.slot(0x0du), 1u);
                    if (!ok) {
                        memory.store8(store_walkable_0, frame.slot(0x0du), 0u);
                    }
                } else {
                    memory.store8(store_walkable_0, frame.slot(0x0du), 0u);
                }

                const auto nz3 = memory.load32(contact_nz_3, cptr);
                if (frame.nz_beats_any_best(nz3)) {
                    memory.store32(store_best_any_idx, frame.slot(0x1cu), cidx);
                    frame.update_best_any_nz();
                }

                const auto cbody = memory.load32(contact_body_handle, cptr - 0x1cu);
                bool skip_cand = false;
                if (frame.contact_is_static_body(cbody)) {
                    if (frame.static_separating()) skip_cand = true;
                }

                if (!skip_cand) {
                    const auto wcur = memory.load8(load_walkable_cur, frame.slot(0x0du));
                    bool accept = false;
                    if (frame.cur_is_walkable(wcur)) {
                        const auto bf2 = memory.load8(reload_biped_flag_2, frame.slot(0x0fu));
                        bool xy_ok = true;
                        if (frame.test_biped_2(bf2)) {
                            frame.set_xmm2(memory.load32(contact_ny_3, cptr - 4u));
                            frame.xy_mul(memory.load32(vel_y_xy, vel_ptr + 4u));
                            xy_ok = frame.xy_within_half(memory.load32(load_half_xy, half_constant));
                        }
                        if (xy_ok) {
                            const auto bw1 = memory.load8(reload_best_walkable_1, frame.slot(0x38u));
                            bool vel_better = true;
                            if (frame.has_best_walkable(bw1)) {
                                vel_better = frame.beats_best_walkable_vel();
                            }
                            if (vel_better) {
                                frame.push_abs_depth(memory.load32(contact_depth_x87, cptr + 8u));
                                const auto deps = memory.load32(load_depth_eps_x87, depth_epsilon_addr);
                                accept = frame.depth_passes_eps(deps);
                            }
                        }
                    } else {
                        if (frame.cur_is_dynamic()) {
                            const auto bd1 = memory.load8(reload_best_dynamic_1, frame.slot(0x0eu));
                            if (frame.no_best_dynamic(bd1)) {
                                accept = true;
                            } else {
                                const auto nzd = memory.load32(contact_nz_dyn, cptr);
                                accept = frame.nz_beats_best_nz(nzd, true);
                            }
                        } else {
                            const auto bw2 = memory.load8(reload_best_walkable_2, frame.slot(0x38u));
                            if (frame.no_best_walkable_for_static(bw2)) {
                                const auto bd2 = memory.load8(reload_best_dynamic_2, frame.slot(0x0eu));
                                if (frame.no_best_dynamic_for_static(bd2)) {
                                    const auto nzs = memory.load32(contact_nz_static, cptr);
                                    accept = frame.nz_beats_best_nz(nzs, false);
                                }
                            }
                        }
                    }

                    if (accept) {
                        const auto w_acc = memory.load8(reload_walkable_accept, frame.slot(0x0du));
                        const auto nz_acc = memory.load32(contact_nz_accept, cptr);
                        frame.set_xmm4(nz_acc);
                        memory.store32(store_best_idx, frame.slot(0x14u), cidx);
                        memory.store8(store_best_walkable, frame.slot(0x38u), w_acc);
                        frame.update_best_vel();
                        memory.store8(store_best_dynamic, frame.slot(0x0eu), frame.dyn_byte());
                    }
                }

                const auto cnt_r = memory.load32(reload_contact_count, frame.slot(0x20u));
                if (!frame.advance_contact(cidx, cptr, cnt_r)) break;
            } while (true);

            const auto bidx1 = memory.load32(reload_best_idx_1, frame.slot(0x14u));
            if (frame.best_idx_valid_1(bidx1)) {
                const auto bw3 = memory.load8(reload_best_walkable_3, frame.slot(0x38u));
                if (frame.best_walkable_nonzero(bw3)) {
                    const auto carr_r = memory.load32(reload_contacts_ptr, frame.slot(0x24u));
                    const auto nptr = frame.best_contact_normal_addr(carr_r, bidx1);
                    const auto nx = memory.load32(best_n_x, nptr);
                    const auto ny = memory.load32(best_n_y, nptr + 4u);
                    const auto nz = memory.load32(best_n_z, nptr + 8u);
                    memory.store32(store_tmp_n_x, frame.slot(0x28u), nx);
                    (void)memory.load32(load_def_up_2, default_up_global);
                    memory.store32(store_tmp_n_z, frame.slot(0x30u), nz);
                    frame.set_eax_tmp_n();
                    memory.store32(store_tmp_n_y, frame.slot(0x2cu), ny);
                    frame.call_122b60(kept);
                    (void)memory.load32(ctx_havok_handle_2, kept.ctx + 0x40u);
                    frame.call_1fa0b0_walkable(kept);
                    kept.havok_entry = memory.load32(reload_havok_entry_1, frame.slot(0x10u));
                    committed_walkable = true;
                }
            }
            if (!committed_walkable) {
                kept.havok_entry = memory.load32(reload_havok_entry_2, frame.slot(0x10u));
            }
        }

        if (!committed_walkable) {
            const auto out2 = memory.load32(arg_out_ctx_2, frame.slot(0x3cu));
            frame.push_1fa510_head(out2, kept.phys_state);
            const auto vnz = memory.load32(load_vel_nonzero_arg, frame.slot(0x24u));
            const bool fb_ok = frame.call_1fa510(vnz, kept);
            if (fb_ok) {
                (void)memory.load32(reload_best_any_idx, frame.slot(0x1cu));
                (void)memory.load32(ctx_havok_handle_3, kept.ctx + 0x40u);
                frame.call_1fa0b0_fallback(kept);
                const auto bidx2 = memory.load32(reload_best_idx_2, frame.slot(0x14u));
                if (frame.best_idx_valid_2(bidx2)) {
                    const auto s70 = memory.load32(load_state_70, kept.phys_state + 0x70u);
                    frame.set_xmm0(s70);
                    const auto z70 = memory.load32(load_zero_70, zero_constant);
                    if (frame.state_70_positive(z70)) {
                        const auto out3 = memory.load32(arg_out_ctx_3, frame.slot(0x3cu));
                        const auto of3 = memory.load32(out_flags_or2_load, out3 + 4u);
                        memory.store32(out_flags_or2_store, out3 + 4u, frame.or_bit1(of3));
                    }
                    const auto bw4 = memory.load8(reload_best_walkable_4, frame.slot(0x38u));
                    if (frame.best_walkable_zero_for_store(bw4)) {
                        const auto out4 = memory.load32(arg_out_ctx_4, frame.slot(0x3cu));
                        memory.store32(store_out_best_idx, out4 + 8u, frame.sx16_idx(bidx2));
                    }
                }
            } else {
                const auto of_fb = memory.load32(out_flags_or1_fb_load, out2 + 4u);
                memory.store32(out_flags_or1_fb_store, out2 + 4u, frame.or_bit0_fb(of_fb));
            }
        }
    } else {
        const auto cflags2 = memory.load32(ctx_flags_2, kept.ctx + 0x18u);
        if (frame.airborne_needs_reset(cflags2)) {
            const auto dup3 = memory.load32(load_def_up_3, default_up_global);
            const auto dup3x = memory.load32(def_up_3_x, dup3);
            frame.zero_xmm0();
            const auto dst_up2 = frame.set_ecx_only(kept.phys_state + 0x64u);
            memory.store32(store_state_up_x_2, dst_up2, dup3x);
            memory.store32(store_state_up_y_2, dst_up2 + 4u, memory.load32(def_up_3_y, dup3 + 4u));
            memory.store32(store_state_up_z_2, dst_up2 + 8u, memory.load32(def_up_3_z, dup3 + 8u));
            const auto dmat2 = memory.load16(load_def_mat_2, default_mat_addr);
            memory.store16(store_state_mat_2, kept.phys_state + 0x60u, dmat2);
            memory.store32(store_state_58_2, kept.phys_state + 0x58u, none);
            memory.store32(store_state_70_2, kept.phys_state + 0x70u, frame.xmm_bits(0u));
            if (frame.airborne_sets_bit0()) {
                const auto out5 = memory.load32(arg_out_ctx_5, frame.slot(0x3cu));
                const auto of5 = memory.load32(out_flags_or1_air_load, out5 + 4u);
                memory.store32(out_flags_or1_air_store, out5 + 4u, frame.or_bit0_air(of5));
            }
        }
    }

    if (!frame.call_1d9ec0(kept)) {
        const auto out6 = memory.load32(arg_out_ctx_6, frame.slot(0x3cu));
        const auto of6 = memory.load32(out_flags_clr0_d9_load, out6 + 4u);
        memory.store32(out_flags_clr0_d9_store, out6 + 4u, frame.clear_bit0_d9(of6));
    }

    const auto surf1 = memory.load32(ctx_surface_handle_1, kept.ctx + 8u);
    if (frame.surface_is_none_1(surf1)) {
        const auto zvec = memory.load32(load_zero_vec_ptr, zero_vec_global);
        const auto zsrc = frame.copy_ecx_to_edx(zvec);
        const auto zvx = memory.load32(zero_vec_1_x, zsrc);
        const auto dst0 = frame.set_eax_only(kept.phys_state);
        memory.store32(store_state_0_1x, dst0, zvx);
        memory.store32(store_state_0_1y, dst0 + 4u, memory.load32(zero_vec_1_y, zsrc + 4u));
        const auto zvz = memory.load32(zero_vec_1_z, zsrc + 8u);
        const auto out7 = memory.load32(arg_out_ctx_7, frame.slot(0x3cu));
        memory.store32(store_state_0_1z, dst0 + 8u, zvz);

        const auto ob0 = memory.load8(out_flags_check_b0, out7 + 4u);
        if (frame.out_bit0_clear(ob0)) {
            const auto oidx = memory.load32(out_best_idx_check, out7 + 8u);
            if (frame.out_best_idx_valid(oidx)) {
                const auto gobj = memory.load32(ctx_ground_obj, kept.ctx + 4u);
                const auto carr2 = memory.load32(havok_contacts_ptr_2, kept.havok_entry + 0x88u);
                const auto cobj = memory.load32(contact_obj_cmp, carr2 + frame.scale_contact_idx(oidx) + 0x18u);
                if (frame.ground_obj_matches(cobj, gobj)) {
                    const auto surf2 = memory.load32(ctx_surface_handle_2, kept.ctx + 8u);
                    if (frame.surface_is_none_2(surf2)) {
                        memory.store32(store_out_ground_obj, out7, gobj);
                        memory.store32(store_state_0_2x, kept.phys_state, memory.load32(zero_vec_2_x, zvec));
                        memory.store32(store_state_0_2y, kept.phys_state + 4u, memory.load32(zero_vec_2_y, zvec + 4u));
                        memory.store32(store_state_0_2z, kept.phys_state + 8u, memory.load32(zero_vec_2_z, zvec + 8u));
                    }
                }
            }
        }
    }

    frame.finish();
}

} // namespace halo2::native_character_ground_contact
