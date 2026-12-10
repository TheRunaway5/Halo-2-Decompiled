#pragma once
// Native TU1.5 Havok capsule/sphere contact collector (185190).
// Filters swept contact hits by root body/entity type, property 0x2001 object
// handle, shape-type virtual queries (vtable+0x14), slot range, and best
// distance; resolves BSP/instanced-geometry surface planes (14CE30, 184C50,
// 1F66D0) or dynamic rigid-body materials (186C10, 185A00, 1D7530, 1D75B0);
// and publishes winning contacts passing the normal-Z threshold.
#include <cstdint>

namespace halo2::native_physics_capsule_sweep {

inline constexpr std::uint32_t structure_bsp_global = 0x4ecc18u;
inline constexpr std::uint32_t bsp_collision_global = 0x4ecc10u;
inline constexpr std::uint32_t zero_constant = 0x46a0e8u;
inline constexpr std::uint32_t property_key_object = 0x2001u;
inline constexpr std::uint32_t none = 0xffffffffu;

enum class Access {
    arg_hit_info,
    hit_target_cd,
    target_parent_1,
    hit_sphere_cd,
    save_sphere_cd,
    save_target_cd,
    walk_parent_1,
    root_type,
    root_entity,
    entity_prop_count,
    entity_props_ptr,
    prop_key_cmp,
    prop_value_load,
    walk_parent_2,
    vcall1_shape,
    vcall1_vtable,
    vcall1_target,
    filter_shape_ptr,
    filter_key_1,
    filter_key_2,
    filter_key_3,
    filter_byte_1e,
    reload_sphere_cd_1,
    vcall2_shape,
    vcall2_vtable,
    vcall2_target,
    collector_ignore_obj,
    reload_sphere_cd_2,
    sphere_parent,
    sphere_slot_idx,
    sphere_parent_shape,
    vcall3_vtable,
    vcall3_target,
    adj_target_shape,
    adj_target_key,
    adj_parent_1,
    adj_parent_2,
    adj_parent_offset,
    collector_max_slots,
    sphere_sub_shape,
    sub_shape_58,
    sphere_shape_ptr,
    store_local_18,
    sub_shape_54,
    store_local_14,
    sub_shape_50,
    arg_hit_info_2,
    hit_pos_y,
    hit_pos_x,
    store_local_38,
    hit_pos_z,
    store_local_34,
    hit_dist,
    collector_out_1,
    store_local_30,
    sphere_shape_radius,
    out_best_dist,
    store_local_2c,
    store_local_28,
    vcall4_shape,
    vcall4_vtable,
    store_accept_1,
    store_mat_a_init,
    store_mat_b_init,
    vcall4_target,
    bsp_shape_ptr,
    bsp_shape_key,
    save_bsp_shape,
    inst_bsp_global,
    inst_table_ptr,
    inst_def_idx,
    inst_defs_ptr,
    inst_surfaces_ptr,
    inst_plane_idx,
    inst_plane_y,
    inst_plane_z,
    inst_plane_x,
    inst_m1c,
    inst_m10,
    inst_m14,
    inst_m04,
    inst_m08,
    inst_m20,
    inst_m24,
    inst_m18,
    inst_m0c,
    inst_m30,
    inst_m2c,
    inst_m00,
    inst_plane_d,
    store_inst_nz,
    load_local_18_inst,
    inst_m28,
    store_inst_ny,
    load_local_14_inst,
    store_inst_nx,
    load_local_38_inst,
    inst_zero_cmp,
    collector_out_inst,
    reload_inst_nx,
    reload_inst_ny,
    store_out_inst_nx,
    reload_inst_nz,
    store_out_inst_ny,
    store_out_inst_nz,
    bsp_coll_global,
    bsp_surfaces_ptr,
    bsp_plane_idx,
    bsp_surf_flags,
    collector_out_bsp1,
    bsp_surf_mat_idx,
    collector_out_bsp2,
    reload_bsp_shape,
    store_out_bsp_mat,
    bsp_plane_y,
    load_local_14_bsp,
    bsp_plane_z,
    load_local_18_bsp,
    bsp_plane_x,
    load_local_38_bsp,
    bsp_plane_d,
    bsp_zero_cmp,
    collector_out_bsp3,
    reload_bsp_nx,
    reload_bsp_ny,
    store_out_bsp_nx,
    reload_bsp_nz,
    store_out_bsp_ny,
    store_out_bsp_nz,
    store_accept_0,
    load_1f66d0_word,
    collector_out_1f6,
    store_out_word_8,
    load_accept_check,
    dyn_body_type,
    dyn_body_entity,
    collector_out_dyn,
    reload_target_cd_dyn,
    dyn_target_shape,
    store_dyn_mat_a,
    store_dyn_mat_b,
    arg_hit_info_3,
    hit_normal_z,
    collector_min_nz,
    collector_out_pub1,
    store_out_hit_flag,
    collector_out_pub2,
    reload_pos_x,
    store_out_pos_x,
    reload_pos_y,
    store_out_pos_y,
    reload_pos_z,
    store_out_pos_z,
    collector_out_pub3,
    hit_normal_z_pub,
    hit_normal_y_pub,
    hit_normal_x_pub,
    store_out_nx_pub,
    reload_mat_a_pub,
    store_out_nz_pub,
    reload_dist_pub,
    store_out_ny_pub,
    collector_out_pub4,
    store_out_dist_pub,
    collector_out_pub5,
    store_out_mat_a_pub,
    collector_out_pub6,
    reload_mat_b_pub,
    store_out_mat_b_pub,
    count,
};

struct Kept {
    std::uint32_t target_cd{};
    std::uint32_t collector{};
    std::uint32_t object_handle{};
    std::uint32_t slot_or_parent{};
};

template<class Memory, class Frame>
void collect_contact(Memory &memory, Frame &frame, std::uint32_t collector) {
    using enum Access;
    frame.open_frame();
    const auto hit_info = memory.load32(arg_hit_info, frame.slot(0x48u));
    frame.save_ebx();
    Kept kept{};
    kept.target_cd = memory.load32(hit_target_cd, hit_info + 0x24u);
    frame.save_ebp_edi();
    kept.collector = collector;
    kept.slot_or_parent = memory.load32(target_parent_1, kept.target_cd + 0x0cu);
    const bool has_parent = frame.test_parent_and_set_collector(kept.slot_or_parent, collector);
    const auto sphere_cd = memory.load32(hit_sphere_cd, hit_info + 0x20u);
    memory.store32(save_sphere_cd, frame.slot(0x10u), sphere_cd);
    memory.store32(save_target_cd, frame.slot(0x20u), kept.target_cd);
    auto root = frame.init_root(kept.target_cd);

    if (has_parent) {
        auto cur = frame.begin_walk1(kept.slot_or_parent);
        do {
            root = frame.step_walk1_set_root(cur);
            cur = memory.load32(walk_parent_1, root + 0x0cu);
        } while (frame.nonzero_ptr(cur));
    }

    const auto rtype = memory.load32(root_type, root + 0x18u);
    if (!frame.root_is_body(rtype)) { frame.finish_no_esi(); return; }
    const auto entity = memory.load32(root_entity, root + 0x20u);
    if (!frame.entity_nonzero(entity)) { frame.finish_no_esi(); return; }

    const auto pcount = memory.load32(entity_prop_count, entity + 0x34u);
    frame.save_esi_and_test_props(pcount);
    bool prop_found = false;
    if (frame.has_properties()) {
        const auto props_base = memory.load32(entity_props_ptr, entity + 0x30u);
        auto prop_ptr = frame.init_prop_scan(props_base);
        std::uint32_t idx = 0u;
        for (;;) {
            const auto key = memory.load32(prop_key_cmp, prop_ptr);
            if (frame.is_object_property(key)) {
                kept.object_handle = memory.load32(prop_value_load, props_base + idx * 8u + 4u);
                prop_found = true;
                break;
            }
            if (!frame.advance_prop_scan(idx, prop_ptr, pcount)) break;
        }
    }
    if (!prop_found) {
        kept.object_handle = frame.clear_object_handle();
    }

    if (frame.test_parent2(kept.slot_or_parent)) {
        auto cur = frame.begin_walk2(kept.slot_or_parent);
        do {
            cur = memory.load32(walk_parent_2, cur + 0x0cu);
        } while (frame.nonzero_ptr(cur));
    }

    if (frame.object_not_none(kept.object_handle)) {
        const auto shape1 = memory.load32(vcall1_shape, kept.target_cd);
        const auto vt1 = memory.load32(vcall1_vtable, shape1);
        const auto fn1 = memory.load32(vcall1_target, vt1 + 0x14u);
        const auto type1 = frame.vcall(0x185210u, fn1, kept);
        if (!frame.type_is_bsp_18(type1)) {
            const auto fshape = memory.load32(filter_shape_ptr, kept.target_cd);
            const auto fkey1 = memory.load32(filter_key_1, fshape + 8u);
            if (frame.filter_key_nonzero(fkey1)) {
                const auto fkey2 = memory.load32(filter_key_2, fshape + 8u);
                if (frame.filter_key_out_of_1_16(fkey2)) {
                    const auto fkey3 = memory.load32(filter_key_3, fshape + 8u);
                    const auto b1e = memory.load8(filter_byte_1e, fkey3 + 0x1eu);
                    if (frame.filter_byte_rejects(b1e)) { frame.finish_with_esi(); return; }
                }
            }
        }
    }

    const auto scd1 = memory.load32(reload_sphere_cd_1, frame.slot(0x14u));
    const auto shape2 = memory.load32(vcall2_shape, scd1);
    const auto vt2 = memory.load32(vcall2_vtable, shape2);
    const auto fn2 = memory.load32(vcall2_target, vt2 + 0x14u);
    const auto type2 = frame.vcall(0x185256u, fn2, kept);
    if (!frame.sphere_type_is_4(type2)) { frame.finish_with_esi(); return; }

    const auto ign = memory.load32(collector_ignore_obj, kept.collector + 0x14u);
    if (frame.matches_ignored_object(ign, kept.object_handle)) { frame.finish_with_esi(); return; }

    const auto scd2 = memory.load32(reload_sphere_cd_2, frame.slot(0x14u));
    const auto sp_parent = memory.load32(sphere_parent, scd2 + 0x0cu);
    const bool has_sp_parent = frame.test_sphere_parent(sp_parent);
    kept.slot_or_parent = memory.load32(sphere_slot_idx, scd1 + 4u);
    if (has_sp_parent) {
        const auto sp_shape = memory.load32(sphere_parent_shape, sp_parent);
        if (frame.sp_shape_nonzero(sp_shape)) {
            const auto vt3 = memory.load32(vcall3_vtable, sp_shape);
            const auto fn3 = memory.load32(vcall3_target, vt3 + 0x14u);
            const auto type3 = frame.vcall(0x18528au, fn3, kept);
            if (frame.type_is_9(type3)) {
                const auto ash = memory.load32(adj_target_shape, kept.target_cd);
                const auto akey = memory.load32(adj_target_key, ash + 8u);
                if (frame.key_in_1_16_adjust(akey)) {
                    const auto ap1 = memory.load32(adj_parent_1, scd2 + 0x0cu);
                    const auto ap2 = memory.load32(adj_parent_2, ap1);
                    const auto aoff = memory.load32(adj_parent_offset, ap2 + 8u);
                    kept.slot_or_parent = frame.adjust_slot_index(kept.slot_or_parent, aoff);
                }
            }
        }
    }

    if (frame.slot_index_negative(kept.slot_or_parent)) {
        const auto zero_cmp = frame.clear_eax_for_slot();
        if (!frame.slot_equals_limit(zero_cmp, kept.slot_or_parent)) { frame.finish_with_esi(); return; }
    } else {
        const auto max_slots = memory.load32(collector_max_slots, kept.collector + 0x10u);
        const auto last_slot = frame.dec_max_slots(max_slots);
        if (!frame.slot_within_max(kept.slot_or_parent, last_slot)) {
            if (!frame.slot_equals_limit(last_slot, kept.slot_or_parent)) { frame.finish_with_esi(); return; }
        }
    }

    const auto sub_shape = memory.load32(sphere_sub_shape, scd2 + 8u);
    kept.slot_or_parent = frame.scale_slot_offset(kept.slot_or_parent);
    const auto s58 = memory.load32(sub_shape_58, sub_shape + 0x58u);
    const auto sp_shape_ptr = memory.load32(sphere_shape_ptr, scd2);
    const auto sub_50 = frame.set_xmm0_and_sub50(s58, sub_shape);
    memory.store32(store_local_18, frame.slot(0x18u), frame.xmm_bits(0u));
    const auto s54 = memory.load32(sub_shape_54, sub_50 + 4u);
    frame.set_xmm0(s54);
    memory.store32(store_local_14, frame.slot(0x14u), frame.xmm_bits(0u));
    const auto s50 = memory.load32(sub_shape_50, sub_50);
    frame.set_xmm0(s50);
    const auto hit_info2 = memory.load32(arg_hit_info_2, frame.slot(0x58u));
    const auto hy = memory.load32(hit_pos_y, hit_info2 + 4u);
    const auto hx = memory.load32(hit_pos_x, hit_info2);
    frame.set_xmm1_xmm2(hy, hx);
    memory.store32(store_local_38, frame.slot(0x38u), frame.xmm_bits(0u));
    const auto hz = memory.load32(hit_pos_z, hit_info2 + 8u);
    frame.set_xmm0(hz);
    memory.store32(store_local_34, frame.slot(0x34u), frame.xmm_bits(0u));
    const auto hdist = memory.load32(hit_dist, hit_info2 + 0x0cu);
    frame.set_xmm0(hdist);
    const auto out_base1 = memory.load32(collector_out_1, kept.collector + 8u);
    memory.store32(store_local_30, frame.slot(0x30u), frame.xmm_bits(1u));
    const auto srad = memory.load32(sphere_shape_radius, sp_shape_ptr + 0x0cu);
    const auto total_dist = frame.add_radius(srad);
    const auto best_dist = memory.load32(out_best_dist, out_base1 + kept.slot_or_parent + 4u);
    const bool closer = frame.is_closer(best_dist);
    memory.store32(store_local_2c, frame.slot(0x2cu), frame.xmm_bits(2u));
    memory.store32(store_local_28, frame.slot(0x28u), total_dist);
    if (!closer) { frame.finish_with_esi(); return; }

    const auto shape4 = memory.load32(vcall4_shape, kept.target_cd);
    const auto vt4 = memory.load32(vcall4_vtable, shape4);
    const auto all_ones = frame.set_eax_none();
    memory.store8(store_accept_1, frame.slot(0x13u), 1u);
    memory.store32(store_mat_a_init, frame.slot(0x1cu), all_ones);
    memory.store32(store_mat_b_init, frame.slot(0x20u), all_ones);
    const auto fn4 = memory.load32(vcall4_target, vt4 + 0x14u);
    const auto type4 = frame.vcall(0x185365u, fn4, kept);

    if (frame.type4_is_bsp_18(type4)) {
        kept.target_cd = memory.load32(bsp_shape_ptr, kept.target_cd);
        const auto bkey = memory.load32(bsp_shape_key, kept.target_cd + 8u);
        const bool key_nonzero = frame.test_bsp_key(bkey);
        memory.store32(save_bsp_shape, frame.slot(0x24u), kept.target_cd);

        if (key_nonzero) {
            if (frame.bsp_key_is_world_surface(bkey)) {
                const auto bcoll = memory.load32(bsp_coll_global, bsp_collision_global);
                const auto surfs = memory.load32(bsp_surfaces_ptr, bcoll + 0x2cu);
                const auto surf_addr = frame.bsp_surface_addr(surfs);
                const auto pidx = memory.load16(bsp_plane_idx, surf_addr);
                frame.call_14ce30_bsp(bcoll, pidx, kept);
                const auto sflags = memory.load8(bsp_surf_flags, surf_addr + 4u);
                if (frame.bsp_surf_has_material_flag(sflags)) {
                    const auto out_b1 = memory.load32(collector_out_bsp1, kept.collector + 8u);
                    const auto midx = memory.load16(bsp_surf_mat_idx, surf_addr + 6u);
                    const auto mat_byte = frame.call_184c50_bsp(out_b1, midx, kept);
                    const auto out_b2 = memory.load32(collector_out_bsp2, kept.collector + 8u);
                    kept.target_cd = memory.load32(reload_bsp_shape, frame.slot(0x24u));
                    memory.store8(store_out_bsp_mat, out_b2 + kept.slot_or_parent + 0x2cu, mat_byte);
                }

                const auto py = memory.load32(bsp_plane_y, frame.slot(0x48u));
                const auto cy = memory.load32(load_local_14_bsp, frame.slot(0x14u));
                const auto pz = memory.load32(bsp_plane_z, frame.slot(0x4cu));
                const auto cz = memory.load32(load_local_18_bsp, frame.slot(0x18u));
                const auto px = memory.load32(bsp_plane_x, frame.slot(0x44u));
                const auto cx = memory.load32(load_local_38_bsp, frame.slot(0x38u));
                const auto pd = memory.load32(bsp_plane_d, frame.slot(0x50u));
                const auto zc = memory.load32(bsp_zero_cmp, zero_constant);
                if (frame.bsp_plane_front(py, cy, pz, cz, px, cx, pd, zc)) {
                    const auto out_b3 = memory.load32(collector_out_bsp3, kept.collector + 8u);
                    const auto nx = memory.load32(reload_bsp_nx, frame.slot(0x44u));
                    const auto dst = frame.bsp_normal_dst(out_b3, kept.slot_or_parent);
                    const auto ny = memory.load32(reload_bsp_ny, frame.slot(0x48u));
                    memory.store32(store_out_bsp_nx, dst, nx);
                    const auto nz = memory.load32(reload_bsp_nz, frame.slot(0x4cu));
                    memory.store32(store_out_bsp_ny, dst + 4u, ny);
                    memory.store32(store_out_bsp_nz, dst + 8u, nz);
                } else {
                    memory.store8(store_accept_0, frame.slot(0x13u), 0u);
                }
            } else {
                const auto sbsp = memory.load32(inst_bsp_global, structure_bsp_global);
                const auto itbl = memory.load32(inst_table_ptr, sbsp + 0x144u);
                const auto inst = frame.inst_entry_addr(itbl);
                const auto idef_i = memory.load16(inst_def_idx, inst + 0x34u);
                const auto idefs = memory.load32(inst_defs_ptr, sbsp + 0x13cu);
                const auto idef = frame.inst_def_addr(idefs, idef_i);
                const auto isurfs = memory.load32(inst_surfaces_ptr, idef + 0x9cu);
                const auto ipidx = memory.load16(inst_plane_idx, isurfs + frame.inst_surf_idx() * 8u);
                frame.call_14ce30_inst(idef, ipidx, kept);

                const auto py = memory.load32(inst_plane_y, frame.slot(0x48u));
                const auto pz = memory.load32(inst_plane_z, frame.slot(0x4cu));
                const auto px = memory.load32(inst_plane_x, frame.slot(0x44u));
                const auto m1c = memory.load32(inst_m1c, inst + 0x1cu);
                const auto m10 = memory.load32(inst_m10, inst + 0x10u);
                const auto m14 = memory.load32(inst_m14, inst + 0x14u);
                frame.inst_xform_1(py, pz, px, m1c, m10, m14);
                const auto m04 = memory.load32(inst_m04, inst + 0x04u);
                frame.inst_xform_2(m04);
                const auto m08 = memory.load32(inst_m08, inst + 0x08u);
                frame.inst_xform_3(m08);
                const auto m20 = memory.load32(inst_m20, inst + 0x20u);
                frame.inst_xform_4(m20);
                const auto m24 = memory.load32(inst_m24, inst + 0x24u);
                frame.inst_xform_5(m24);
                const auto m18 = memory.load32(inst_m18, inst + 0x18u);
                frame.inst_xform_6(m18);
                const auto m0c = memory.load32(inst_m0c, inst + 0x0cu);
                frame.inst_xform_7(m0c);
                const auto m30 = memory.load32(inst_m30, inst + 0x30u);
                frame.inst_xform_8(m30);
                const auto m2c = memory.load32(inst_m2c, inst + 0x2cu);
                frame.inst_xform_9(m2c);
                const auto m00 = memory.load32(inst_m00, inst);
                const auto pd = memory.load32(inst_plane_d, frame.slot(0x50u));
                frame.inst_xform_10(m00, pd);
                memory.store32(store_inst_nz, frame.slot(0x4cu), frame.xmm_bits(0u));
                const auto cz = memory.load32(load_local_18_inst, frame.slot(0x18u));
                frame.inst_xform_11(cz);
                const auto m28 = memory.load32(inst_m28, inst + 0x28u);
                memory.store32(store_inst_ny, frame.slot(0x48u), frame.xmm_bits(2u));
                const auto cy = memory.load32(load_local_14_inst, frame.slot(0x14u));
                frame.inst_xform_12(m28, cy);
                memory.store32(store_inst_nx, frame.slot(0x44u), frame.xmm_bits(1u));
                const auto cx = memory.load32(load_local_38_inst, frame.slot(0x38u));
                const auto zc = memory.load32(inst_zero_cmp, zero_constant);
                if (frame.inst_plane_front(cx, zc)) {
                    const auto out_i = memory.load32(collector_out_inst, kept.collector + 8u);
                    const auto nx = memory.load32(reload_inst_nx, frame.slot(0x44u));
                    const auto dst = frame.inst_normal_dst(out_i, kept.slot_or_parent);
                    const auto ny = memory.load32(reload_inst_ny, frame.slot(0x48u));
                    memory.store32(store_out_inst_nx, dst, nx);
                    const auto nz = memory.load32(reload_inst_nz, frame.slot(0x4cu));
                    memory.store32(store_out_inst_ny, dst + 4u, ny);
                    memory.store32(store_out_inst_nz, dst + 8u, nz);
                } else {
                    memory.store8(store_accept_0, frame.slot(0x13u), 0u);
                }
            }
        }

        const auto mat_ptr = frame.call_1f66d0(kept);
        const auto mword = memory.load16(load_1f66d0_word, mat_ptr);
        const auto out_1f6 = memory.load32(collector_out_1f6, kept.collector + 8u);
        memory.store16(store_out_word_8, out_1f6 + kept.slot_or_parent + 8u, mword);
        const auto acc = memory.load8(load_accept_check, frame.slot(0x13u));
        if (!frame.bsp_accepted(acc)) { frame.finish_with_esi(); return; }
    } else {
        const auto droot = frame.call_186c10_dyn(kept);
        const auto dtype = memory.load32(dyn_body_type, droot + 0x18u);
        std::uint32_t dent = 0u;
        if (frame.dyn_type_is_body(dtype)) {
            dent = memory.load32(dyn_body_entity, droot + 0x20u);
        } else {
            dent = frame.clear_dyn_entity();
        }
        kept.object_handle = dent;
        const auto out_d = memory.load32(collector_out_dyn, kept.collector + 8u);
        const auto tcd_r = memory.load32(reload_target_cd_dyn, frame.slot(0x24u));
        const auto tshape = memory.load32(dyn_target_shape, tcd_r);
        frame.call_185a00_dyn(out_d, tshape, kept);
        if (frame.dyn_entity_nonzero(kept.object_handle)) {
            const auto ma = frame.call_1d7530_dyn(kept);
            memory.store32(store_dyn_mat_a, frame.slot(0x1cu), ma);
            const auto mb = frame.call_1d75b0_dyn(kept);
            memory.store32(store_dyn_mat_b, frame.slot(0x20u), mb);
        }
    }

    const auto hit_info3 = memory.load32(arg_hit_info_3, frame.slot(0x58u));
    const auto hnz = memory.load32(hit_normal_z, hit_info3 + 0x18u);
    const auto min_nz = memory.load32(collector_min_nz, kept.collector + 0x0cu);
    if (!frame.normal_z_passes(hnz, min_nz)) { frame.finish_with_esi(); return; }

    const auto out_p1 = memory.load32(collector_out_pub1, kept.collector + 8u);
    memory.store8(store_out_hit_flag, out_p1 + kept.slot_or_parent, 1u);
    const auto out_p2 = memory.load32(collector_out_pub2, kept.collector + 8u);
    const auto pos_dst = frame.pub_pos_dst(out_p2, kept.slot_or_parent);
    const auto px_p = memory.load32(reload_pos_x, frame.slot(0x2cu));
    memory.store32(store_out_pos_x, pos_dst, px_p);
    const auto py_p = memory.load32(reload_pos_y, frame.slot(0x30u));
    memory.store32(store_out_pos_y, pos_dst + 4u, py_p);
    const auto pz_p = memory.load32(reload_pos_z, frame.slot(0x34u));
    memory.store32(store_out_pos_z, pos_dst + 8u, pz_p);

    const auto out_p3 = memory.load32(collector_out_pub3, kept.collector + 8u);
    const auto nz_p = memory.load32(hit_normal_z_pub, hit_info3 + 0x18u);
    const auto ny_p = memory.load32(hit_normal_y_pub, hit_info3 + 0x14u);
    const auto nx_p = memory.load32(hit_normal_x_pub, hit_info3 + 0x10u);
    const auto nrm_dst = frame.pub_normal_dst(out_p3, kept.slot_or_parent, nz_p, ny_p);
    memory.store32(store_out_nx_pub, nrm_dst, nx_p);
    const auto ma_p = memory.load32(reload_mat_a_pub, frame.slot(0x1cu));
    memory.store32(store_out_nz_pub, nrm_dst + 8u, frame.xmm_bits(0u));
    const auto dist_p = memory.load32(reload_dist_pub, frame.slot(0x28u));
    frame.set_xmm0(dist_p);
    memory.store32(store_out_ny_pub, nrm_dst + 4u, frame.xmm_bits(1u));
    const auto out_p4 = memory.load32(collector_out_pub4, kept.collector + 8u);
    memory.store32(store_out_dist_pub, out_p4 + kept.slot_or_parent + 4u, frame.xmm_bits(0u));
    const auto out_p5 = memory.load32(collector_out_pub5, kept.collector + 8u);
    memory.store32(store_out_mat_a_pub, out_p5 + kept.slot_or_parent + 0x24u, ma_p);
    const auto out_p6 = memory.load32(collector_out_pub6, kept.collector + 8u);
    const auto mb_p = memory.load32(reload_mat_b_pub, frame.slot(0x20u));
    memory.store32(store_out_mat_b_pub, out_p6 + kept.slot_or_parent + 0x28u, mb_p);

    frame.finish_with_esi();
}

} // namespace halo2::native_physics_capsule_sweep
