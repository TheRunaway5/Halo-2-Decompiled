#pragma once
// Pure native domain logic for resolving position, velocity, and clamped scale for a sound emitter (230B10).
#include <cstddef>
#include <cstdint>

namespace halo2::native_effect_particle_frame_init_particle_emitter_sound_params {

inline constexpr std::uint32_t kFrameSize = 0x94u;
inline constexpr std::uint32_t kEmitterNodesTablePtrAddr = 0x52be5cu;
inline constexpr std::uint32_t kObjectsTablePtrAddr = 0x4ecbd0u;
inline constexpr std::uint32_t kDefaultVelocityPtrAddr = 0x474d04u;
inline constexpr std::uint32_t kHalfFloatAddr = 0x46a0ccu;
inline constexpr std::uint32_t kOneFloatAddr = 0x46a0d0u;
inline constexpr std::uint32_t kMarkerNameTag = 0x60005bdu;
inline constexpr std::uint32_t kInvalidHandle = 0xffffffffu;
inline constexpr std::uint32_t kQueryMarkerTarget = 0xbad60u;
inline constexpr std::uint32_t kFallbackOriginTarget = 0xbbe00u;
inline constexpr std::uint32_t kEncodeNormalTarget = 0x18bbc0u;
inline constexpr std::uint32_t kResolveNodeIdxTarget = 0xb87d0u;

struct DatumTable {
    std::uint8_t pad_00[0x44u];
    std::uint32_t data_ptr;
};
static_assert(offsetof(DatumTable, data_ptr) == 0x44u);

struct EmitterState {
    std::uint8_t pad_00[0x8u];
    std::int16_t mode_count;
    std::uint8_t pad_0a[0x4u];
    std::uint8_t use_marker;
    std::uint8_t pad_0f[0xeu];
    std::uint8_t scale_select;
    std::uint8_t pad_1e[0x6u];
    std::uint32_t node_handle_a;
    std::uint32_t node_handle_b;
    std::uint8_t pad_2c[0x1cu];
    std::uint32_t scale_alt;
    std::uint32_t scale_main;
    std::uint32_t normal_x;
    std::uint8_t pad_54[0x14u];
    std::uint32_t fallback_pos_x;
    std::uint32_t fallback_pos_y;
    std::uint32_t fallback_pos_z;
};
static_assert(offsetof(EmitterState, mode_count) == 0x8u);
static_assert(offsetof(EmitterState, use_marker) == 0xeu);
static_assert(offsetof(EmitterState, scale_select) == 0x1du);
static_assert(offsetof(EmitterState, node_handle_a) == 0x24u);
static_assert(offsetof(EmitterState, node_handle_b) == 0x28u);
static_assert(offsetof(EmitterState, scale_alt) == 0x48u);
static_assert(offsetof(EmitterState, scale_main) == 0x4cu);
static_assert(offsetof(EmitterState, normal_x) == 0x50u);
static_assert(offsetof(EmitterState, fallback_pos_x) == 0x68u);

struct EmitterNode {
    std::uint8_t pad_00[0x8u];
    std::uint32_t object_handle;
    std::uint8_t pad_0c[0x10u];
    std::int8_t node_type;
    std::uint8_t pad_1d[0x53u];
    std::uint32_t nodes_array_ptr;
};
static_assert(offsetof(EmitterNode, object_handle) == 0x8u);
static_assert(offsetof(EmitterNode, node_type) == 0x1cu);
static_assert(offsetof(EmitterNode, nodes_array_ptr) == 0x70u);

struct SoundParamsOut {
    std::uint32_t pos_x;
    std::uint32_t pos_y;
    std::uint32_t pos_z;
    std::uint32_t encoded_normal;
    std::uint32_t vel_x;
    std::uint32_t vel_y;
    std::uint32_t vel_z;
    std::uint32_t location_0;
    std::uint32_t location_1;
};
static_assert(offsetof(SoundParamsOut, encoded_normal) == 0xcu);
static_assert(offsetof(SoundParamsOut, vel_x) == 0x10u);
static_assert(offsetof(SoundParamsOut, location_0) == 0x1cu);
static_assert(offsetof(SoundParamsOut, location_1) == 0x20u);

namespace effect_particle_frame_init_particle_emitter_sound_params {

enum class Access : unsigned {
    emitter_tbl_r,
    obj_tbl_r,
    obj_data_r,
    arg1_out_r,
    arg0_emitter_r,
    node_h_a_r,
    emitter_data_r,
    node_obj_h_r,
    obj_ptr_r,
    obj_ptr_slot_w,
    scale_select_r,
    scale_alt_r,
    scale_main_r,
    use_marker_r,
    raw_scale_w,
    marker_x_r,
    marker_y_r,
    marker_x_w,
    marker_z_r,
    marker_y_w,
    marker_z_w,
    fallback_obj_h_r,
    reload_emitter_r,
    default_vel_ptr_r,
    raw_scale_r,
    encoded_normal_w,
    vel_x_r,
    vel_x_w,
    vel_y_r,
    vel_y_w,
    vel_z_r,
    vel_z_w,
    obj_ptr_reload_r,
    obj_loc0_r,
    out_loc0_w,
    obj_loc1_r,
    out_loc1_w,
    arg2_zero_r,
    out_scale_zero_w,
    fb_pos_x_r,
    fb_pos_x_w,
    fb_pos_y_r,
    fb_pos_y_w,
    fb_pos_z_r,
    fb_pos_z_w,
    mode_count_r,
    node_h_b_r,
    node_h_a_dual_r,
    emitter_data_dual_r,
    n1_type_r,
    n2_flag_clear_w,
    n1_arr_r,
    n1_entry_r,
    n1_body_r,
    n1_tx_r,
    n1_tx_spill_w,
    n1_ty_r,
    n1_tx_reload_r,
    n1_ty_spill_w,
    n1_tz_r,
    n1_ty_reload_r,
    n1_px_w,
    n1_tz_spill_w,
    n1_tz_reload_r,
    n1_py_w,
    n1_pz_w,
    n2_type_r,
    n2_arr_r,
    n2_entry_r,
    n2_body_r,
    n2_tx_r,
    n2_ty_r,
    n2_tz_r,
    n2_tx_spill_w,
    n2_tx_reload_r,
    n2_px_w,
    n2_ty_spill_w,
    n2_ty_reload_r,
    n2_tz_spill_w,
    n2_tz_reload_r,
    n2_py_w,
    n2_pz_w,
    n2_flag_set_w,
    n2_skip_z_r,
    n2_skip_y_r,
    n2_skip_x_r,
    n2_flag_check_r,
    half_const_r,
    avg_x_r,
    avg_y_r,
    avg_z_r,
    avg_px_w,
    avg_py_w,
    avg_pz_w,
    single_type_r,
    single_arr_r,
    single_entry_r,
    single_body_r,
    single_tx_r,
    single_tz_r,
    single_ty_r,
    single_px_w,
    single_py_w,
    single_pz_w,
    one_const_r,
    arg2_one_r,
    out_scale_one_w,
    arg2_raw_r,
    out_scale_raw_w,
};

enum class Outcome : unsigned {
    marker_hit,
    marker_fallback,
    fallback_pos_only,
    single_node_pos,
    dual_node_averaged,
};

template<class Memory, class Adapter>
Outcome run(Memory &memory, Adapter &adapter) {
    adapter.alloc_frame();
    const std::uint32_t emit_tbl = memory.load32(Access::emitter_tbl_r, kEmitterNodesTablePtrAddr);
    adapter.push_ebx();
    const std::uint32_t obj_tbl = memory.load32(Access::obj_tbl_r, kObjectsTablePtrAddr);
    const std::uint32_t obj_data = memory.load32(Access::obj_data_r, obj_tbl + offsetof(DatumTable, data_ptr));
    adapter.push_ebp();
    const std::uint32_t out_ptr = memory.load32(Access::arg1_out_r, adapter.sp_off(0xa4u));
    adapter.push_esi();
    const std::uint32_t em = memory.load32(Access::arg0_emitter_r, adapter.sp_off(0xa4u));
    const std::uint32_t nh_a = memory.load32(Access::node_h_a_r, em + offsetof(EmitterState, node_handle_a));
    const std::uint32_t n_idx = adapter.mask_and_push_edi(nh_a);
    const std::uint32_t emit_data = memory.load32(Access::emitter_data_r, emit_tbl + offsetof(DatumTable, data_ptr));
    const std::uint32_t n_off = adapter.shift_node_offset(n_idx);
    const std::uint32_t obj_h = memory.load32(Access::node_obj_h_r, emit_data + n_off + offsetof(EmitterNode, object_handle));
    const std::uint32_t node_a = adapter.finalize_node_a_and_obj_off(n_off, emit_data, obj_h);
    const std::uint32_t obj_ptr = memory.load32(Access::obj_ptr_r, obj_data + adapter.eax_x4() + 0x8u);
    memory.store32(Access::obj_ptr_slot_w, adapter.sp_off(0x30u), obj_ptr);

    const std::uint8_t sel = memory.load8(Access::scale_select_r, em + offsetof(EmitterState, scale_select));
    if (adapter.is_scale_select_3(sel)) {
        const std::uint32_t s_alt = memory.load32(Access::scale_alt_r, em + offsetof(EmitterState, scale_alt));
        adapter.set_xmm0(s_alt);
    } else {
        const std::uint32_t s_main = memory.load32(Access::scale_main_r, em + offsetof(EmitterState, scale_main));
        adapter.set_xmm0(s_main);
    }

    const std::uint8_t use_m = memory.load8(Access::use_marker_r, em + offsetof(EmitterState, use_marker));
    const bool do_marker = adapter.test_use_marker(use_m);
    memory.store32(Access::raw_scale_w, adapter.sp_off(0x14u), adapter.xmm0_bits());

    Outcome outcome = Outcome::fallback_pos_only;
    if (do_marker) {
        if (adapter.call_query_marker()) {
            outcome = Outcome::marker_hit;
            const std::uint32_t mx = memory.load32(Access::marker_x_r, adapter.sp_off(0x94u));
            const std::uint32_t my = memory.load32(Access::marker_y_r, adapter.sp_off(0x98u));
            adapter.set_ecx_out();
            memory.store32(Access::marker_x_w, out_ptr + 0x0u, mx);
            const std::uint32_t mz = memory.load32(Access::marker_z_r, adapter.sp_off(0x9cu));
            memory.store32(Access::marker_y_w, out_ptr + 0x4u, my);
            memory.store32(Access::marker_z_w, out_ptr + 0x8u, mz);
        } else {
            outcome = Outcome::marker_fallback;
            memory.load32(Access::fallback_obj_h_r, adapter.node_a_ptr() + offsetof(EmitterNode, object_handle));
            adapter.call_fallback_origin();
            memory.load32(Access::reload_emitter_r, adapter.sp_off(0xa8u));
        }
    } else {
        const std::uint32_t fb_src = adapter.select_fallback_pos(em);
        const std::uint32_t fx = memory.load32(Access::fb_pos_x_r, fb_src + 0x0u);
        adapter.set_ecx_out();
        memory.store32(Access::fb_pos_x_w, out_ptr + 0x0u, fx);
        const std::uint32_t fy = memory.load32(Access::fb_pos_y_r, fb_src + 0x4u);
        memory.store32(Access::fb_pos_y_w, out_ptr + 0x4u, fy);
        const std::uint32_t fz = memory.load32(Access::fb_pos_z_r, fb_src + 0x8u);
        memory.store32(Access::fb_pos_z_w, out_ptr + 0x8u, fz);

        const std::uint16_t mc = memory.load16(Access::mode_count_r, em + offsetof(EmitterState, mode_count));
        if (adapter.mode_count_positive(mc)) {
            const std::uint32_t nh_b = memory.load32(Access::node_h_b_r, em + offsetof(EmitterState, node_handle_b));
            if (adapter.is_invalid_handle(nh_b)) {
                const std::uint8_t nt = memory.load8(Access::single_type_r, node_a + offsetof(EmitterNode, node_type));
                if (adapter.node_type_le_3(nt)) {
                    if (adapter.call_resolve_node_valid(node_a, 0x230dafu, 0x230db4u)) {
                        const std::uint32_t off2 = adapter.call_resolve_node_scaled(node_a, 0x230dc0u, 0x230dc5u);
                        const std::uint32_t arr = memory.load32(Access::single_arr_r, node_a + offsetof(EmitterNode, nodes_array_ptr));
                        const std::uint32_t off_s = adapter.shift_edx_5(off2);
                        const std::uint32_t entry = memory.load32(Access::single_entry_r, arr + off_s + 0x40u);
                        const std::uint32_t body = memory.load32(Access::single_body_r, entry + 0x3cu);
                        const std::uint32_t tx = memory.load32(Access::single_tx_r, body + 0x70u);
                        const std::uint32_t tz = memory.load32(Access::single_tz_r, body + 0x78u);
                        const std::uint32_t ty = memory.load32(Access::single_ty_r, body + 0x74u);
                        adapter.set_xmm01_and_add_70(tz, ty);
                        memory.store32(Access::single_px_w, out_ptr + 0x0u, tx);
                        memory.store32(Access::single_py_w, out_ptr + 0x4u, ty);
                        memory.store32(Access::single_pz_w, out_ptr + 0x8u, tz);
                        outcome = Outcome::single_node_pos;
                    }
                }
            } else {
                const std::uint32_t nh_a2 = memory.load32(Access::node_h_a_dual_r, em + offsetof(EmitterState, node_handle_a));
                const std::uint32_t edata2 = memory.load32(Access::emitter_data_dual_r, emit_tbl + offsetof(DatumTable, data_ptr));
                const std::uint32_t n2_off = adapter.compute_n2_pre(nh_a2);
                const std::uint8_t n1_t = memory.load8(Access::n1_type_r, node_a + offsetof(EmitterNode, node_type));
                const std::uint32_t node_b = adapter.finalize_n2_and_check_n1(n2_off, edata2, n1_t);
                memory.store8(Access::n2_flag_clear_w, adapter.sp_off(0x13u), 0u);
                if (adapter.last_le_3()) {
                    if (adapter.call_resolve_node_valid(node_a, 0x230c74u, 0x230c79u)) {
                        const std::uint16_t idx1 = adapter.call_resolve_node_raw(node_a, 0x230c81u, 0x230c86u);
                        const std::uint32_t arr1 = memory.load32(Access::n1_arr_r, node_a + offsetof(EmitterNode, nodes_array_ptr));
                        const std::uint32_t off1 = adapter.scale_idx_ecx(idx1);
                        const std::uint32_t entry1 = memory.load32(Access::n1_entry_r, arr1 + off1 + 0x40u);
                        const std::uint32_t body1 = memory.load32(Access::n1_body_r, entry1 + 0x3cu);
                        const std::uint32_t tx = memory.load32(Access::n1_tx_r, body1 + 0x70u);
                        const std::uint32_t base1 = adapter.set_xmm0_and_add_70(tx);
                        memory.store32(Access::n1_tx_spill_w, adapter.sp_off(0x18u), tx);
                        const std::uint32_t ty = memory.load32(Access::n1_ty_r, base1 + 0x4u);
                        adapter.set_xmm0(ty);
                        const std::uint32_t tx_r = memory.load32(Access::n1_tx_reload_r, adapter.sp_off(0x18u));
                        memory.store32(Access::n1_ty_spill_w, adapter.sp_off(0x1cu), ty);
                        const std::uint32_t tz = memory.load32(Access::n1_tz_r, base1 + 0x8u);
                        adapter.set_xmm0(tz);
                        const std::uint32_t ty_r = memory.load32(Access::n1_ty_reload_r, adapter.sp_off(0x1cu));
                        adapter.set_ecx_out();
                        memory.store32(Access::n1_px_w, out_ptr + 0x0u, tx_r);
                        memory.store32(Access::n1_tz_spill_w, adapter.sp_off(0x20u), tz);
                        const std::uint32_t tz_r = memory.load32(Access::n1_tz_reload_r, adapter.sp_off(0x20u));
                        memory.store32(Access::n1_py_w, out_ptr + 0x4u, ty_r);
                        memory.store32(Access::n1_pz_w, out_ptr + 0x8u, tz_r);
                        adapter.set_bl_one();
                    }
                }

                const std::uint8_t n2_t = memory.load8(Access::n2_type_r, node_b + offsetof(EmitterNode, node_type));
                bool did_n2 = false;
                if (adapter.node_type_le_3(n2_t)) {
                    if (adapter.call_resolve_node_valid(node_b, 0x230cddu, 0x230ce2u)) {
                        did_n2 = true;
                        const std::uint16_t idx2 = adapter.call_resolve_node_raw(node_b, 0x230ceau, 0x230cefu);
                        const std::uint32_t arr2 = memory.load32(Access::n2_arr_r, node_b + offsetof(EmitterNode, nodes_array_ptr));
                        const std::uint32_t off2 = adapter.scale_idx_eax(idx2);
                        const std::uint32_t entry2 = memory.load32(Access::n2_entry_r, arr2 + off2 + 0x40u);
                        const std::uint32_t body2 = memory.load32(Access::n2_body_r, entry2 + 0x3cu);
                        const std::uint32_t tx2 = memory.load32(Access::n2_tx_r, body2 + 0x70u);
                        const std::uint32_t ty2 = memory.load32(Access::n2_ty_r, body2 + 0x74u);
                        const std::uint32_t tz2 = memory.load32(Access::n2_tz_r, body2 + 0x78u);
                        adapter.set_xmm210_and_add_70(tx2, ty2, tz2);
                        memory.store32(Access::n2_tx_spill_w, adapter.sp_off(0x24u), tx2);
                        const std::uint32_t tx2_r = memory.load32(Access::n2_tx_reload_r, adapter.sp_off(0x24u));
                        adapter.set_eax_out();
                        memory.store32(Access::n2_px_w, out_ptr + 0x0u, tx2_r);
                        memory.store32(Access::n2_ty_spill_w, adapter.sp_off(0x28u), ty2);
                        const std::uint32_t ty2_r = memory.load32(Access::n2_ty_reload_r, adapter.sp_off(0x28u));
                        memory.store32(Access::n2_tz_spill_w, adapter.sp_off(0x2cu), tz2);
                        const std::uint32_t tz2_r = memory.load32(Access::n2_tz_reload_r, adapter.sp_off(0x2cu));
                        memory.store32(Access::n2_py_w, out_ptr + 0x4u, ty2_r);
                        memory.store32(Access::n2_pz_w, out_ptr + 0x8u, tz2_r);
                        memory.store8(Access::n2_flag_set_w, adapter.sp_off(0x13u), 1u);
                    }
                }
                if (!did_n2) {
                    const std::uint32_t sz = memory.load32(Access::n2_skip_z_r, adapter.sp_off(0x2cu));
                    const std::uint32_t sy = memory.load32(Access::n2_skip_y_r, adapter.sp_off(0x28u));
                    const std::uint32_t sx = memory.load32(Access::n2_skip_x_r, adapter.sp_off(0x24u));
                    adapter.set_xmm012(sz, sy, sx);
                }
                if (adapter.test_bl()) {
                    const std::uint8_t f2 = memory.load8(Access::n2_flag_check_r, adapter.sp_off(0x13u));
                    if (adapter.test_byte_al(f2)) {
                        const std::uint32_t half = memory.load32(Access::half_const_r, kHalfFloatAddr);
                        const std::uint32_t ax = memory.load32(Access::avg_x_r, adapter.sp_off(0x18u));
                        const std::uint32_t ay = memory.load32(Access::avg_y_r, adapter.sp_off(0x1cu));
                        const std::uint32_t az = memory.load32(Access::avg_z_r, adapter.sp_off(0x20u));
                        adapter.sse_average_nodes(half, ax, ay, az);
                        memory.store32(Access::avg_px_w, out_ptr + 0x0u, adapter.reg_xmm_bits(2));
                        memory.store32(Access::avg_py_w, out_ptr + 0x4u, adapter.reg_xmm_bits(1));
                        memory.store32(Access::avg_pz_w, out_ptr + 0x8u, adapter.reg_xmm_bits(0));
                        outcome = Outcome::dual_node_averaged;
                    }
                }
                memory.load32(Access::reload_emitter_r, adapter.sp_off(0xa8u));
            }
        }
    }

    const std::uint32_t enc = adapter.call_encode_normal();
    const std::uint32_t vel_ptr = memory.load32(Access::default_vel_ptr_r, kDefaultVelocityPtrAddr);
    adapter.zero_xmm0();
    const std::uint32_t rscale = memory.load32(Access::raw_scale_r, adapter.sp_off(0x14u));
    const bool neg_scale = adapter.compare_zero_vs_scale(rscale);
    const std::uint32_t out_now = adapter.out_ptr();
    memory.store32(Access::encoded_normal_w, out_now + offsetof(SoundParamsOut, encoded_normal), enc);
    const std::uint32_t vx = memory.load32(Access::vel_x_r, vel_ptr + 0x0u);
    const std::uint32_t out_vel = adapter.select_out_vel(out_now);
    memory.store32(Access::vel_x_w, out_vel + 0x0u, vx);
    const std::uint32_t vy = memory.load32(Access::vel_y_r, vel_ptr + 0x4u);
    memory.store32(Access::vel_y_w, out_vel + 0x4u, vy);
    const std::uint32_t vz = memory.load32(Access::vel_z_r, vel_ptr + 0x8u);
    memory.store32(Access::vel_z_w, out_vel + 0x8u, vz);

    const std::uint32_t obj_p = memory.load32(Access::obj_ptr_reload_r, adapter.sp_off(0x30u));
    const std::uint32_t loc0 = memory.load32(Access::obj_loc0_r, obj_p + 0x28u);
    adapter.pop_edi();
    memory.store32(Access::out_loc0_w, out_now + offsetof(SoundParamsOut, location_0), loc0);
    const std::uint32_t loc1 = memory.load32(Access::obj_loc1_r, obj_p + 0x2cu);
    adapter.pop_esi();
    memory.store32(Access::out_loc1_w, out_now + offsetof(SoundParamsOut, location_1), loc1);
    adapter.pop_ebp_ebx();

    if (neg_scale) {
        const std::uint32_t out_sc = memory.load32(Access::arg2_zero_r, adapter.sp_off(0xa0u));
        memory.store32(Access::out_scale_zero_w, out_sc, adapter.reg_xmm_bits(0));
        adapter.finish_at(0x230c29u);
        return outcome;
    }

    const std::uint32_t one = memory.load32(Access::one_const_r, kOneFloatAddr);
    if (adapter.compare_scale_gt_one(one)) {
        const std::uint32_t out_sc = memory.load32(Access::arg2_one_r, adapter.sp_off(0xa0u));
        memory.store32(Access::out_scale_one_w, out_sc, adapter.reg_xmm_bits(0));
        adapter.finish_at(0x230e18u);
        return outcome;
    }

    const std::uint32_t out_sc = memory.load32(Access::arg2_raw_r, adapter.sp_off(0xa0u));
    adapter.copy_xmm0_from_xmm1();
    memory.store32(Access::out_scale_raw_w, out_sc, adapter.reg_xmm_bits(0));
    adapter.finish_at(0x230e2fu);
    return outcome;
}

} // namespace effect_particle_frame_init_particle_emitter_sound_params
} // namespace halo2::native_effect_particle_frame_init_particle_emitter_sound_params
