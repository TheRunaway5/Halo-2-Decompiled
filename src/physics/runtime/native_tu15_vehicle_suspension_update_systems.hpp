#pragma once
// Native TU1.5 vehicle suspension update (F8BD0).
// Iterates a vehicle's model suspension points (1E5160), queries marker transforms
// (BAD60), checks damaged-region alternate geometry, sweeps suspension compression
// via Havok sphere cast (185670) or fallback ray test (16BDA0) with 4-tick caching,
// quantizes and smooths compression (121E30), triggers landing/impact effects
// (18BE50), and notifies object state changes (BDA50).
#include <cstdint>

namespace halo2::native_vehicle_suspension_update {

inline constexpr std::uint32_t objects_global = 0x4ecbd0u;
inline constexpr std::uint32_t tags_global = 0x4f0414u;
inline constexpr std::uint32_t game_time_global = 0x51df54u;
inline constexpr std::uint32_t havok_components_global = 0x52be5cu;
inline constexpr std::uint32_t one_constant = 0x46a0d0u;
inline constexpr std::uint32_t inv255_constant = 0x46a0c4u;
inline constexpr std::uint32_t half_constant = 0x46a0ccu;
inline constexpr std::uint32_t impact_threshold_addr = 0x456918u;
inline constexpr std::uint32_t impact_scale_addr = 0x46aae8u;
inline constexpr std::uint32_t effect_vec_a_global = 0x474d08u;
inline constexpr std::uint32_t effect_vec_b_global = 0x474ce8u;
inline constexpr std::uint32_t none = 0xffffffffu;
inline constexpr std::uint32_t handle_mask = 0xffffu;
inline constexpr std::uint32_t float_one_bits = 0x3f800000u;

enum class Access {
    arg_obj_handle,
    objects_table,
    objects_data,
    tags_table_1,
    vehicle_entry,
    vehicle_tag_handle,
    vehicle_sub_offset,
    vehicle_tag_def,
    tag_flags_byte,
    init_impact_flag,
    save_tag_def,
    save_vehicle_sub,
    vehicle_field_118,
    vehicle_field_11a,
    model_tag_handle_1,
    model_tag_def_1,
    init_iter_0,
    init_iter_8,
    init_iter_c,
    init_iter_10,
    init_iter_20,
    init_iter_24,
    init_iter_26,
    init_iter_28,
    init_iter_2a,
    init_max_delta,
    save_regions_ptr,
    init_any_changed,
    iter_susp_idx,
    prev_quant_byte,
    load_one_prev,
    load_inv255_prev,
    iter_marker_name,
    arg_obj_handle_bad60,
    store_prev_comp,
    reload_tag_def_1,
    region_count,
    regions_table_ptr,
    iter_region_name,
    region_name_cmp,
    region_dmg_idx_cmp,
    region_dmg_idx,
    reload_regions_ptr,
    region_dmg_state,
    region_dmg_thresh,
    alt_z,
    alt_x,
    store_z_alt,
    alt_y,
    norm_z,
    norm_x,
    store_z_norm,
    norm_y,
    marker_flag_word,
    xform_px,
    xform_py,
    xform_pz,
    store_ray_ox_1,
    store_ray_oy_1,
    axis_x,
    store_len_y,
    store_ray_dx_1,
    reload_ray_dx,
    store_ray_oz_1,
    axis_y,
    axis_z,
    reload_ray_ox,
    store_ray_dy_1,
    store_ray_ox_2,
    reload_ray_dy,
    reload_ray_oy,
    store_ray_dz_1,
    store_ray_oy_2,
    reload_ray_dz,
    reload_ray_oz,
    store_ray_oz_2,
    reload_len_y,
    store_ray_dx_2,
    store_ray_dy_2,
    store_ray_dz_2,
    arg_update_flag_1,
    game_time_ptr,
    game_tick_count,
    cached_raw_byte,
    load_one_cached,
    load_inv255_cached,
    store_cached_scaled,
    havok_comp_handle,
    havok_table,
    havok_data,
    havok_flags,
    havok_body_ptr,
    sweep_len_y,
    sweep_z_off,
    sweep_hit_t,
    load_one_sweep,
    store_sweep_raw,
    store_sweep_clamp0,
    store_sweep_clamp1,
    arg_obj_handle_16b,
    load_one_fallback,
    store_fallback_raw,
    reload_raw_for_quant,
    store_raw_byte,
    store_zero_flag_raw,
    reload_raw_comp,
    reload_prev_comp,
    load_max_delta_cmp,
    store_max_delta,
    arg_update_flag_2,
    load_half_smooth,
    store_smoothed_comp,
    reload_smoothed_comp,
    load_old_quant,
    set_any_changed,
    store_new_quant,
    reload_vehicle_sub,
    model_tag_handle_2,
    tags_table_2,
    model_tag_def_2,
    reload_tag_def_2,
    impact_effect_tag,
    load_impact_thresh,
    reload_max_delta,
    arg_update_flag_3,
    load_impact_scale,
    store_impact_zero,
    load_one_impact,
    store_impact_one,
    store_impact_val,
    reload_impact_scale,
    arg_obj_handle_18be,
    load_effect_vec_a,
    load_effect_vec_b,
    set_impact_flag,
    load_any_changed,
    arg_obj_handle_bda50,
    arg_update_flag_exit,
    load_impact_return,
    load_obj_flag_set,
    store_obj_flag_set,
    load_obj_flag_clr,
    store_obj_flag_clr,
    count,
};

struct Kept {
    std::uint32_t vehicle_sub{};
    std::uint32_t susp_idx{};
    std::uint32_t tags_or_marker{};
    std::uint32_t vehicle{};
};

template<class Memory, class Frame>
void update_suspension(Memory &memory, Frame &frame) {
    using enum Access;
    frame.open_frame();
    const auto obj_h = memory.load32(arg_obj_handle, frame.slot(0xf0u));
    const auto objs = memory.load32(objects_table, objects_global);
    const auto obj_data = memory.load32(objects_data, objs + 0x44u);
    const auto obj_off = frame.prepare_obj_and_save_ebx(obj_h);
    frame.save_esi();
    Kept kept{};
    kept.tags_or_marker = memory.load32(tags_table_1, tags_global);
    frame.save_edi();
    kept.vehicle = memory.load32(vehicle_entry, obj_data + obj_off * 4u + 8u);
    const auto vtag = memory.load32(vehicle_tag_handle, kept.vehicle);
    const auto sub_off = memory.load16(vehicle_sub_offset, kept.vehicle + 0x12au);
    const auto vtag_off = frame.tag_offset(vtag);
    const auto tag_def = memory.load32(vehicle_tag_def, vtag_off + kept.tags_or_marker + 8u);
    const auto tflags = memory.load8(tag_flags_byte, tag_def + 0x2acu);
    kept.vehicle_sub = frame.compute_sub_and_test_flag(sub_off, kept.vehicle, tflags);
    memory.store8(init_impact_flag, frame.slot(0x0eu), 0u);
    memory.store32(save_tag_def, frame.slot(0x24u), tag_def);
    memory.store32(save_vehicle_sub, frame.slot(0x58u), kept.vehicle_sub);

    if (!frame.suspension_disabled()) {
        const auto f118 = memory.load16(vehicle_field_118, kept.vehicle + 0x118u);
        const auto f11a = memory.load16(vehicle_field_11a, kept.vehicle + 0x11au);
        const auto m_idx = frame.compute_region_index(f118);
        const auto mtag = memory.load32(model_tag_handle_1, kept.vehicle_sub + 0x68u);
        const auto regions = frame.compute_regions_and_save_ebp(f11a, kept.vehicle, m_idx, mtag, kept);
        const auto mdef = memory.load32(model_tag_def_1, frame.edx_reg() + kept.tags_or_marker + 8u);
        const auto iter_ptr = frame.iter_addr();
        memory.store32(init_iter_0, frame.slot(0x60u), kept.susp_idx);
        memory.store32(init_iter_8, frame.slot(0x68u), frame.xmm_bits(0u));
        memory.store32(init_iter_c, frame.slot(0x6cu), frame.xmm_bits(0u));
        memory.store32(init_iter_10, frame.slot(0x70u), frame.xmm_bits(0u));
        memory.store32(init_iter_20, frame.slot(0x80u), kept.susp_idx);
        memory.store16(init_iter_24, frame.slot(0x84u), kept.susp_idx);
        memory.store16(init_iter_26, frame.slot(0x86u), kept.susp_idx);
        memory.store16(init_iter_28, frame.slot(0x88u), kept.susp_idx);
        memory.store16(init_iter_2a, frame.slot(0x8au), kept.susp_idx);
        memory.store32(init_max_delta, frame.slot(0x18u), frame.xmm_bits(0u));
        memory.store32(save_regions_ptr, frame.slot(0x58u), regions);
        memory.store8(init_any_changed, frame.slot(0x13u), 0u);

        bool has_point = frame.call_1e5160_initial(iter_ptr, mdef, kept);
        while (has_point) {
            kept.susp_idx = memory.load32(iter_susp_idx, frame.slot(0x80u));
            const auto pq = memory.load8(prev_quant_byte, kept.vehicle + kept.susp_idx + 0x398u);
            if (frame.prev_quant_is_max(pq)) {
                frame.set_xmm0(memory.load32(load_one_prev, one_constant));
            } else {
                frame.convert_byte_to_xmm0(pq);
                frame.mul_xmm0(memory.load32(load_inv255_prev, inv255_constant));
            }

            kept.tags_or_marker = memory.load32(iter_marker_name, frame.slot(0x60u));
            const auto oh_b = memory.load32(arg_obj_handle_bad60, frame.slot(0x100u));
            frame.prepare_bad60_args(kept.tags_or_marker, oh_b, kept);
            memory.store32(store_prev_comp, frame.slot(0x2cu), frame.xmm_bits(0u));
            const bool marker_ok = frame.call_bad60_and_check(kept);

            if (marker_ok) {
                const auto tdef1 = memory.load32(reload_tag_def_1, frame.slot(0x28u));
                const auto rcnt = memory.load32(region_count, tdef1 + 0x2f0u);
                bool use_alt = false;
                if (frame.has_regions(rcnt)) {
                    auto rptr = memory.load32(regions_table_ptr, tdef1 + 0x2f4u);
                    kept.tags_or_marker = memory.load32(iter_region_name, frame.slot(0x64u));
                    frame.noop_ebx();
                    std::uint32_t ridx = 0u;
                    do {
                        const auto rname = memory.load32(region_name_cmp, rptr + 0x44u);
                        if (frame.equals_u32(rname, kept.tags_or_marker)) {
                            const auto didx_c = memory.load32(region_dmg_idx_cmp, rptr + 0x48u);
                            if (frame.not_none(didx_c)) {
                                const auto didx = memory.load32(region_dmg_idx, rptr + 0x48u);
                                const auto rbase = memory.load32(reload_regions_ptr, frame.slot(0x58u));
                                const auto dstate = memory.load8(region_dmg_state, rbase + didx * 8u + 1u);
                                const auto dthresh = memory.load16(region_dmg_thresh, rptr + 0x42u);
                                use_alt = frame.region_is_damaged(dstate, dthresh);
                                break;
                            }
                        }
                    } while (frame.advance_region(ridx, rptr, rcnt));
                }

                if (use_alt) {
                    const auto az = memory.load32(alt_z, frame.slot(0x7cu));
                    const auto ax = memory.load32(alt_x, frame.slot(0x74u));
                    frame.set_xmm1_xmm0(az, ax);
                    memory.store32(store_z_alt, frame.slot(0x2cu), frame.xmm_bits(1u));
                    const auto ay = memory.load32(alt_y, frame.slot(0x78u));
                    frame.set_xmm1(ay);
                } else {
                    const auto nz = memory.load32(norm_z, frame.slot(0x70u));
                    const auto nx = memory.load32(norm_x, frame.slot(0x68u));
                    frame.set_xmm1_xmm0(nz, nx);
                    memory.store32(store_z_norm, frame.slot(0x2cu), frame.xmm_bits(1u));
                    const auto ny = memory.load32(norm_y, frame.slot(0x6cu));
                    frame.set_xmm1(ny);
                }

                const auto mflag = memory.load16(marker_flag_word, frame.slot(0x8cu));
                frame.compare_marker_flag(mflag);
                const auto px = memory.load32(xform_px, frame.slot(0xecu));
                const auto py = memory.load32(xform_py, frame.slot(0xf0u));
                const auto pz = memory.load32(xform_pz, frame.slot(0xf4u));
                memory.store32(store_ray_ox_1, frame.slot(0x30u), px);
                memory.store32(store_ray_oy_1, frame.slot(0x34u), py);
                const auto axis_ptr = frame.vehicle_axis_addr(kept.vehicle);
                const auto ax0 = memory.load32(axis_x, axis_ptr);
                memory.store32(store_len_y, frame.slot(0x1cu), frame.xmm_bits(1u));
                memory.store32(store_ray_dx_1, frame.slot(0x3cu), ax0);
                frame.set_xmm1(memory.load32(reload_ray_dx, frame.slot(0x3cu)));
                memory.store32(store_ray_oz_1, frame.slot(0x38u), pz);
                const auto ay0 = memory.load32(axis_y, axis_ptr + 4u);
                const auto az0 = memory.load32(axis_z, axis_ptr + 8u);
                frame.ray_mul_x();
                frame.ray_add_x(memory.load32(reload_ray_ox, frame.slot(0x30u)));
                memory.store32(store_ray_dy_1, frame.slot(0x40u), ay0);
                memory.store32(store_ray_ox_2, frame.slot(0x30u), frame.xmm_bits(2u));
                frame.ray_mul_y(memory.load32(reload_ray_dy, frame.slot(0x40u)));
                frame.ray_add_y(memory.load32(reload_ray_oy, frame.slot(0x34u)));
                memory.store32(store_ray_dz_1, frame.slot(0x44u), az0);
                memory.store32(store_ray_oy_2, frame.slot(0x34u), frame.xmm_bits(3u));
                frame.ray_mul_z(memory.load32(reload_ray_dz, frame.slot(0x44u)));
                frame.ray_add_z(memory.load32(reload_ray_oz, frame.slot(0x38u)));
                memory.store32(store_ray_oz_2, frame.slot(0x38u), frame.xmm_bits(4u));
                frame.ray_zero_x4_x0();
                frame.ray_scale_dir(memory.load32(reload_len_y, frame.slot(0x1cu)));
                memory.store32(store_ray_dx_2, frame.slot(0x3cu), frame.xmm_bits(1u));
                memory.store32(store_ray_dy_2, frame.slot(0x40u), frame.xmm_bits(2u));
                memory.store32(store_ray_dz_2, frame.slot(0x44u), frame.xmm_bits(3u));

                bool skip_reload_raw = false;
                if (frame.marker_flag_is_nonzero()) {
                    memory.store32(store_zero_flag_raw, frame.slot(0x14u), frame.xmm_bits(4u));
                } else {
                    const auto uflag1 = memory.load8(arg_update_flag_1, frame.slot(0x104u));
                    bool do_sweep = true;
                    if (frame.update_flag_nonzero(uflag1)) {
                        const auto gtime = memory.load32(game_time_ptr, game_time_global);
                        const auto tick = memory.load32(game_tick_count, gtime + 8u);
                        if (!frame.tick_should_sweep(tick, kept.susp_idx)) {
                            do_sweep = false;
                            const auto cbyte = memory.load8(cached_raw_byte, kept.vehicle + kept.susp_idx + 0x390u);
                            if (frame.cached_byte_is_max(cbyte)) {
                                frame.set_xmm1(memory.load32(load_one_cached, one_constant));
                                skip_reload_raw = true;
                            } else {
                                frame.convert_byte_to_xmm0(cbyte);
                                frame.mul_xmm0(memory.load32(load_inv255_cached, inv255_constant));
                                memory.store32(store_cached_scaled, frame.slot(0x14u), frame.xmm_bits(0u));
                            }
                        }
                    }

                    if (do_sweep) {
                        const auto hcomp = memory.load32(havok_comp_handle, kept.vehicle + 0xb4u);
                        bool swept_hit = false;
                        if (frame.havok_handle_valid(hcomp)) {
                            const auto htbl = memory.load32(havok_table, havok_components_global);
                            const auto hdata = memory.load32(havok_data, htbl + 0x44u);
                            const auto hoff = frame.havok_entry_offset(hcomp);
                            const auto hflags = memory.load32(havok_flags, hoff + hdata + 4u);
                            const auto hentry = frame.havok_entry_and_test(hoff, hdata, hflags);
                            if (frame.havok_active()) {
                                kept.tags_or_marker = memory.load32(havok_body_ptr, hentry + 0x9cu);
                                if (frame.havok_body_nonzero(kept.tags_or_marker)) {
                                    swept_hit = frame.call_185670_sweep(kept);
                                }
                            }
                        }

                        if (swept_hit) {
                            const auto slen = memory.load32(sweep_len_y, frame.slot(0x1cu));
                            const auto szoff = memory.load32(sweep_z_off, frame.slot(0x2cu));
                            const auto sht = memory.load32(sweep_hit_t, frame.slot(0x48u));
                            frame.sweep_ratio_a(slen, szoff, sht);
                            const auto one = memory.load32(load_one_sweep, one_constant);
                            const bool below_zero = frame.sweep_ratio_b(one);
                            memory.store32(store_sweep_raw, frame.slot(0x14u), frame.xmm_bits(0u));
                            if (below_zero) {
                                memory.store32(store_sweep_clamp0, frame.slot(0x14u), frame.xmm_bits(2u));
                            } else if (frame.sweep_above_one()) {
                                memory.store32(store_sweep_clamp1, frame.slot(0x14u), frame.xmm_bits(1u));
                            }
                        } else {
                            const auto oh_f = memory.load32(arg_obj_handle_16b, frame.slot(0x100u));
                            const bool hit_f = frame.call_16bda0_fallback(oh_f, kept);
                            const auto one = memory.load32(load_one_fallback, one_constant);
                            frame.set_fallback_result(one, hit_f);
                            memory.store32(store_fallback_raw, frame.slot(0x14u), frame.xmm_bits(0u));
                        }

                        const auto raw_q = memory.load32(reload_raw_for_quant, frame.slot(0x14u));
                        const auto qbyte = frame.call_121e30_raw(raw_q, kept);
                        memory.store8(store_raw_byte, kept.vehicle + kept.susp_idx + 0x390u, qbyte);
                    }
                }

                if (!skip_reload_raw) {
                    frame.set_xmm1(memory.load32(reload_raw_comp, frame.slot(0x14u)));
                }
                const auto pcomp = memory.load32(reload_prev_comp, frame.slot(0x20u));
                frame.compute_delta(pcomp);
                const auto md_cmp = memory.load32(load_max_delta_cmp, frame.slot(0x18u));
                if (frame.delta_exceeds_max(md_cmp)) {
                    memory.store32(store_max_delta, frame.slot(0x18u), frame.xmm_bits(0u));
                }
                const auto uflag2 = memory.load8(arg_update_flag_2, frame.slot(0x104u));
                if (frame.wants_smooth(uflag2)) {
                    frame.smooth_add();
                    frame.smooth_mul(memory.load32(load_half_smooth, half_constant));
                }
                memory.store32(store_smoothed_comp, frame.slot(0x24u), frame.xmm_bits(1u));
                const auto sm_q = memory.load32(reload_smoothed_comp, frame.slot(0x24u));
                const auto new_q = frame.call_121e30_smoothed(sm_q, kept);
                const auto old_q = memory.load8(load_old_quant, kept.vehicle + kept.susp_idx + 0x398u);
                if (frame.quant_changed(old_q, new_q)) {
                    memory.store8(set_any_changed, frame.slot(0x13u), 1u);
                    memory.store8(store_new_quant, kept.vehicle + kept.susp_idx + 0x398u, new_q);
                }
            }

            const auto vsub = memory.load32(reload_vehicle_sub, frame.slot(0x5cu));
            const auto mtag2 = memory.load32(model_tag_handle_2, vsub + 0x68u);
            const auto tags2 = memory.load32(tags_table_2, tags_global);
            const auto moff2 = frame.tag_offset(mtag2);
            const auto mdef2 = memory.load32(model_tag_def_2, moff2 + tags2 + 8u);
            has_point = frame.call_1e5160_next(mdef2, kept);
            if (!has_point) kept.susp_idx = frame.set_ebp_none();
        }

        const auto tdef2 = memory.load32(reload_tag_def_2, frame.slot(0x28u));
        kept.vehicle_sub = memory.load32(impact_effect_tag, tdef2 + 0x288u);
        if (frame.impact_tag_valid(kept.vehicle_sub, kept.susp_idx)) {
            const auto thresh = memory.load32(load_impact_thresh, impact_threshold_addr);
            const auto mdelta = memory.load32(reload_max_delta, frame.slot(0x18u));
            if (frame.impact_above_thresh(thresh, mdelta)) {
                const auto uflag3 = memory.load8(arg_update_flag_3, frame.slot(0x104u));
                if (frame.impact_update_enabled(uflag3)) {
                    frame.impact_sub_thresh();
                    const auto iscale = memory.load32(load_impact_scale, impact_scale_addr);
                    if (frame.impact_scaled_below_zero(iscale)) {
                        memory.store32(store_impact_zero, frame.slot(0x18u), frame.xmm_bits(1u));
                    } else {
                        const auto one = memory.load32(load_one_impact, one_constant);
                        const bool within_one = frame.impact_compare_one(one);
                        memory.store32(store_impact_one, frame.slot(0x18u), frame.xmm_bits(1u));
                        if (within_one) {
                            memory.store32(store_impact_val, frame.slot(0x18u), frame.xmm_bits(0u));
                        }
                    }
                    const auto isc = memory.load32(reload_impact_scale, frame.slot(0x18u));
                    const auto oh_e = memory.load32(arg_obj_handle_18be, frame.slot(0x100u));
                    frame.push_impact_scale(isc);
                    (void)memory.load32(load_effect_vec_a, effect_vec_a_global);
                    frame.push_impact_tail(kept.susp_idx, oh_e);
                    (void)memory.load32(load_effect_vec_b, effect_vec_b_global);
                    frame.call_18be50_effect(kept);
                    memory.store8(set_impact_flag, frame.slot(0x12u), 1u);
                }
            }
        }

        const auto any_ch = memory.load8(load_any_changed, frame.slot(0x13u));
        const bool notify = frame.test_any_changed_and_pop_ebp(any_ch);
        if (notify) {
            (void)memory.load32(arg_obj_handle_bda50, frame.slot(0xfcu));
            frame.call_bda50_notify(kept);
        }
    }

    const auto uflag_exit = memory.load8(arg_update_flag_exit, frame.slot(0x100u));
    const bool set_bit = frame.test_exit_update_flag(uflag_exit);
    (void)memory.load8(load_impact_return, frame.slot(0x0eu));
    if (set_bit) {
        const auto cur = memory.load8(load_obj_flag_set, kept.vehicle + 0x349u);
        memory.store8(store_obj_flag_set, kept.vehicle + 0x349u, frame.set_bit0(cur));
        frame.finish_set();
    } else {
        const auto cur = memory.load8(load_obj_flag_clr, kept.vehicle + 0x349u);
        memory.store8(store_obj_flag_clr, kept.vehicle + 0x349u, frame.clear_bit0(cur));
        frame.finish_clear();
    }
}

} // namespace halo2::native_vehicle_suspension_update
