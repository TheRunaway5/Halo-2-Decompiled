#pragma once
// Pure native domain logic for stepping active particles in an emitter list and updating bounds (250450).
#include <cstddef>
#include <cstdint>

namespace halo2::native_effect_particle_frame_step_particle_emitter_list {

inline constexpr std::uint32_t kFrameSize = 0x18u;
inline constexpr std::uint32_t kTagInstancesPtrAddr = 0x4f0414u;
inline constexpr std::uint32_t kParticlesTablePtrAddr = 0x52d714u;
inline constexpr std::uint32_t kOneFloatAddr = 0x46a0d0u;
inline constexpr std::uint32_t kEpsilonFloatAddr = 0x46a0e8u;
inline constexpr std::uint32_t kMinVelSqFloatAddr = 0x46a4b0u;
inline constexpr std::uint32_t kInvalidHandle = 0xffffffffu;
inline constexpr std::uint32_t kResolveInterfaceTarget = 0x13a6b0u;
inline constexpr std::uint32_t kVtableExpireOffset = 0x34u;
inline constexpr std::uint32_t kOnParticleExpireTarget = 0x251650u;
inline constexpr std::uint32_t kFreeParticleDatumTarget = 0x16e8a0u;
inline constexpr std::uint32_t kPostStepForcesTarget = 0x2c40d0u;

struct ParticleDatum {
    std::uint16_t salt;
    std::uint16_t flags;
    std::uint32_t next_handle;
    std::uint32_t age;
    std::uint32_t age_rate;
    std::uint8_t pad_10[0xcu];
    std::uint32_t pos_x;
    std::uint32_t pos_y;
    std::uint32_t pos_z;
    std::uint32_t vel_x;
    std::uint32_t vel_y;
    std::uint32_t vel_z;
    std::uint32_t spin_rate;
    std::uint32_t spin_angle;
};
static_assert(offsetof(ParticleDatum, flags) == 0x2u);
static_assert(offsetof(ParticleDatum, next_handle) == 0x4u);
static_assert(offsetof(ParticleDatum, age) == 0x8u);
static_assert(offsetof(ParticleDatum, age_rate) == 0xcu);
static_assert(offsetof(ParticleDatum, pos_x) == 0x1cu);
static_assert(offsetof(ParticleDatum, vel_x) == 0x28u);
static_assert(offsetof(ParticleDatum, spin_rate) == 0x34u);
static_assert(offsetof(ParticleDatum, spin_angle) == 0x38u);

struct Bounds3D {
    std::uint32_t min_x;
    std::uint32_t max_x;
    std::uint32_t min_y;
    std::uint32_t max_y;
    std::uint32_t min_z;
    std::uint32_t max_z;
};
static_assert(offsetof(Bounds3D, max_x) == 0x4u);
static_assert(offsetof(Bounds3D, min_y) == 0x8u);
static_assert(offsetof(Bounds3D, max_y) == 0xcu);
static_assert(offsetof(Bounds3D, min_z) == 0x10u);
static_assert(offsetof(Bounds3D, max_z) == 0x14u);

namespace effect_particle_frame_step_particle_emitter_list {

enum class Access : unsigned {
    holder_tag_r,
    bounds_arg_r,
    tag_instances_r,
    tag_def_r,
    tag_def_slot_w,
    tag_def_zero_w,
    arg2_def_r,
    def_iface_id_r,
    emitter_state_arg_r,
    emitter_flags_r,
    iface_slot_w,
    list_holder_arg_r,
    first_particle_r,
    prev_ptr_init_w,
    any_expired_init_w,
    iface_reload_r,
    particles_tbl_r,
    dt_arg_r,
    one_const_r,
    particles_data_r,
    p_age_rate_r,
    p_next_r,
    p_age_r,
    next_handle_slot_w,
    p_age_w,
    em_flags_loop_r,
    em_flags_bit0_r,
    wrap_spill_a_w,
    wrap_reload_a_r,
    wrap_age_r,
    wrap_age_w,
    def_alt_arg_r,
    def_alt_flags_r,
    sys_arg_r,
    sys_age_r,
    eps_const_r,
    wrap_spill_b_w,
    wrap_reload_b_r,
    p_flags_expire_r,
    p_flags_expire_w,
    any_expired_set_w,
    p_flags_step_r,
    p_age_check_r,
    p_vx_sq_r,
    p_vy_sq_r,
    p_vz_sq_r,
    min_vel_sq_r,
    p_flags_sleep_w,
    p_vx_int_r,
    p_px_int_r,
    p_px_int_w,
    p_vy_int_r,
    p_py_int_r,
    p_py_int_w,
    p_vz_int_r,
    p_pz_int_r,
    p_pz_int_w,
    p_spin_rate_r,
    p_spin_angle_r,
    p_flags_awake_w,
    p_spin_angle_w,
    vtable_ptr_r,
    vtable_slot_r,
    p_flags_vexp_r,
    p_flags_vexp_w,
    p_flags_alive_r,
    b_min_x_r,
    p_px_min_r,
    prev_ptr_set_w,
    p_px_min_take_r,
    b_min_x_keep_r,
    b_min_x_w,
    b_min_y_r,
    p_py_min_r,
    p_py_min_take_r,
    b_min_y_keep_r,
    b_min_y_w,
    b_min_z_r,
    p_pz_min_r,
    p_pz_min_take_r,
    b_min_z_keep_r,
    b_min_z_w,
    b_max_x_r,
    p_px_max_r,
    p_px_max_take_r,
    b_max_x_w,
    b_max_y_r,
    p_py_max_r,
    p_py_max_take_r,
    b_max_y_w,
    b_max_z_r,
    p_pz_max_r,
    b_max_z_keep_w,
    p_pz_max_take_r,
    b_max_z_take_w,
    dead_holder_r,
    dead_em_arg_r,
    dead_tbl_r,
    dead_prev_r,
    dead_next_prev_r,
    dead_prev_next_w,
    dead_next_head_r,
    dead_holder_head_r,
    dead_holder_next_w,
    loop_next_r,
    loop_em_arg_r,
    post_tag_def_r,
    post_holder_r,
    post_first_r,
    post_dt_r,
    post_sys_r,
    post_def_r,
    post_def_flag_r,
    post_any_expired_r,
    post_em_arg_r,
    post_em_flags_r,
    post_em_flags_w,
};

enum class Outcome : unsigned {
    emitter_inactive,
    empty_list,
    stepped_alive,
    expired_removed,
};

template<class Memory, class Adapter>
Outcome run(Memory &memory, Adapter &adapter) {
    const std::uint32_t tag_h = memory.load32(Access::holder_tag_r, adapter.eax_reg() + 0x4u);
    adapter.alloc_and_push_ebx_ebp(tag_h);
    memory.load32(Access::bounds_arg_r, adapter.sp_off(0x38u));
    if (!adapter.last_zf()) {
        const std::uint32_t tags = memory.load32(Access::tag_instances_r, kTagInstancesPtrAddr);
        const std::uint32_t off = adapter.scale_tag_handle(tag_h);
        const std::uint32_t tdef = memory.load32(Access::tag_def_r, tags + off + 0x8u);
        memory.store32(Access::tag_def_slot_w, adapter.sp_off(0x10u), tdef);
    } else {
        memory.store32(Access::tag_def_zero_w, adapter.sp_off(0x10u), 0u);
    }

    const std::uint32_t def = memory.load32(Access::arg2_def_r, adapter.sp_off(0x30u));
    memory.load32(Access::def_iface_id_r, def + 0x4u);
    const std::uint32_t iface = adapter.call_resolve_interface();
    const std::uint32_t em_state = memory.load32(Access::emitter_state_arg_r, adapter.sp_off(0x28u));
    adapter.set_ecx_iface(iface);
    const std::uint8_t em_flags = memory.load8(Access::emitter_flags_r, em_state + 0xcu);
    const bool active = adapter.test_emitter_active(em_flags);
    memory.store32(Access::iface_slot_w, adapter.sp_off(0x14u), iface);
    if (!active) {
        adapter.finish();
        return Outcome::emitter_inactive;
    }

    const std::uint32_t holder = memory.load32(Access::list_holder_arg_r, adapter.sp_off(0x24u));
    adapter.push_edi();
    std::uint32_t cur_h = memory.load32(Access::first_particle_r, holder + 0x4u);
    const bool has_particles = adapter.check_first_particle(cur_h);
    memory.store32(Access::prev_ptr_init_w, adapter.sp_off(0x10u), 0u);
    memory.store8(Access::any_expired_init_w, adapter.sp_off(0x3cu), 0u);

    bool any_expired = false;
    bool any_alive = false;
    if (has_particles) {
        adapter.push_esi();
        bool first_iter = true;
        for (;;) {
            if (!first_iter) {
                memory.load32(Access::iface_reload_r, adapter.sp_off(0x1cu));
            }
            first_iter = false;
            const std::uint32_t ptbl = memory.load32(Access::particles_tbl_r, kParticlesTablePtrAddr);
            const std::uint32_t dt = memory.load32(Access::dt_arg_r, adapter.sp_off(0x3cu));
            const std::uint32_t one = memory.load32(Access::one_const_r, kOneFloatAddr);
            const std::uint32_t poff = adapter.load_dt_one_and_scale(dt, one, cur_h);
            const std::uint32_t pdata = memory.load32(Access::particles_data_r, ptbl + 0x44u);
            const std::uint32_t part = adapter.add_particle_base(poff, pdata);
            const std::uint32_t rate = memory.load32(Access::p_age_rate_r, part + offsetof(ParticleDatum, age_rate));
            const std::uint32_t next_h = memory.load32(Access::p_next_r, part + offsetof(ParticleDatum, next_handle));
            const std::uint32_t old_age = memory.load32(Access::p_age_r, part + offsetof(ParticleDatum, age));
            const std::uint32_t new_age = adapter.sse_advance_age(rate, old_age);
            const bool age_gt_one = adapter.compare_age_gt_one();
            memory.store32(Access::next_handle_slot_w, adapter.sp_off(0x10u), next_h);
            memory.store32(Access::p_age_w, part + offsetof(ParticleDatum, age), new_age);

            if (age_gt_one) {
                const std::uint32_t em2 = adapter.edx_reg();
                const std::uint8_t ef1 = memory.load8(Access::em_flags_loop_r, em2 + 0xcu);
                bool wrapped = false;
                if (adapter.test_bit6(ef1)) {
                    const std::uint8_t ef0 = memory.load8(Access::em_flags_bit0_r, em2 + 0xcu);
                    if (adapter.test_bit0(ef0)) {
                        wrapped = true;
                        memory.store32(Access::wrap_spill_a_w, adapter.sp_off(0x20u), new_age);
                        const std::uint32_t rel = memory.load32(Access::wrap_reload_a_r, adapter.sp_off(0x20u));
                        adapter.sse_trunc_to_eax(rel);
                    }
                }
                if (!wrapped) {
                    const std::uint32_t d_alt = memory.load32(Access::def_alt_arg_r, adapter.sp_off(0x38u));
                    const std::uint8_t df17 = memory.load8(Access::def_alt_flags_r, d_alt + 0x17u);
                    if (adapter.test_bit0(df17)) {
                        const std::uint32_t sys = memory.load32(Access::sys_arg_r, adapter.sp_off(0x34u));
                        const std::uint32_t sage = memory.load32(Access::sys_age_r, sys + 0x1cu);
                        const std::uint32_t eps = memory.load32(Access::eps_const_r, kEpsilonFloatAddr);
                        if (adapter.compare_gt(sage, eps)) {
                            wrapped = true;
                            memory.store32(Access::wrap_spill_b_w, adapter.sp_off(0x24u), new_age);
                            const std::uint32_t rel = memory.load32(Access::wrap_reload_b_r, adapter.sp_off(0x24u));
                            adapter.sse_trunc_to_eax(rel);
                        }
                    }
                }
                if (wrapped) {
                    const std::uint32_t cur_a = memory.load32(Access::wrap_age_r, part + offsetof(ParticleDatum, age));
                    memory.store32(Access::wrap_age_w, part + offsetof(ParticleDatum, age), adapter.sse_wrap_age(cur_a));
                } else {
                    const std::uint16_t pf = memory.load16(Access::p_flags_expire_r, part + offsetof(ParticleDatum, flags));
                    memory.store16(Access::p_flags_expire_w, part + offsetof(ParticleDatum, flags), adapter.or_flag_bx(pf));
                    memory.store8(Access::any_expired_set_w, adapter.sp_off(0x40u), adapter.bl_byte());
                }
            }

            const std::uint16_t pf_step = memory.load16(Access::p_flags_step_r, part + offsetof(ParticleDatum, flags));
            bool do_integrate = adapter.test_low_byte_9(pf_step);
            if (do_integrate) {
                const std::uint32_t a_chk = memory.load32(Access::p_age_check_r, part + offsetof(ParticleDatum, age));
                do_integrate = adapter.compare_one_ge(a_chk);
            }
            if (do_integrate) {
                bool sleep = false;
                if (adapter.test_low_byte_10(pf_step)) {
                    const std::uint32_t vx = memory.load32(Access::p_vx_sq_r, part + offsetof(ParticleDatum, vel_x));
                    const std::uint32_t vy = memory.load32(Access::p_vy_sq_r, part + offsetof(ParticleDatum, vel_y));
                    const std::uint32_t vz = memory.load32(Access::p_vz_sq_r, part + offsetof(ParticleDatum, vel_z));
                    const std::uint32_t mvs = memory.load32(Access::min_vel_sq_r, kMinVelSqFloatAddr);
                    sleep = adapter.sse_vel_sq_le(vx, vy, vz, mvs);
                }
                if (sleep) {
                    memory.store16(Access::p_flags_sleep_w, part + offsetof(ParticleDatum, flags), adapter.or_eax_8());
                } else {
                    const std::uint32_t vx = memory.load32(Access::p_vx_int_r, part + offsetof(ParticleDatum, vel_x));
                    const std::uint32_t px = memory.load32(Access::p_px_int_r, part + offsetof(ParticleDatum, pos_x));
                    memory.store32(Access::p_px_int_w, part + offsetof(ParticleDatum, pos_x), adapter.sse_fma_dt(vx, px));
                    const std::uint32_t vy = memory.load32(Access::p_vy_int_r, part + offsetof(ParticleDatum, vel_y));
                    const std::uint32_t py = memory.load32(Access::p_py_int_r, part + offsetof(ParticleDatum, pos_y));
                    memory.store32(Access::p_py_int_w, part + offsetof(ParticleDatum, pos_y), adapter.sse_fma_dt(vy, py));
                    const std::uint32_t vz = memory.load32(Access::p_vz_int_r, part + offsetof(ParticleDatum, vel_z));
                    const std::uint32_t pz = memory.load32(Access::p_pz_int_r, part + offsetof(ParticleDatum, pos_z));
                    memory.store32(Access::p_pz_int_w, part + offsetof(ParticleDatum, pos_z), adapter.sse_fma_dt(vz, pz));
                    const std::uint32_t sr = memory.load32(Access::p_spin_rate_r, part + offsetof(ParticleDatum, spin_rate));
                    const std::uint16_t awake_flags = adapter.and_eax_ffef();
                    const std::uint32_t sa = memory.load32(Access::p_spin_angle_r, part + offsetof(ParticleDatum, spin_angle));
                    const std::uint32_t new_sa = adapter.sse_fma_dt(sr, sa);
                    memory.store16(Access::p_flags_awake_w, part + offsetof(ParticleDatum, flags), awake_flags);
                    memory.store32(Access::p_spin_angle_w, part + offsetof(ParticleDatum, spin_angle), new_sa);
                }
            } else {
                if (adapter.test_bit3_shifted()) {
                    const std::uint32_t vtbl = memory.load32(Access::vtable_ptr_r, adapter.ecx_reg());
                    const std::uint32_t slot_target = memory.load32(Access::vtable_slot_r, vtbl + kVtableExpireOffset);
                    if (adapter.call_vtable_expire(slot_target)) {
                        const std::uint16_t pf = memory.load16(Access::p_flags_vexp_r, part + offsetof(ParticleDatum, flags));
                        memory.store16(Access::p_flags_vexp_w, part + offsetof(ParticleDatum, flags), adapter.or_flag_bx(pf));
                    }
                }
            }

            const std::uint8_t alive_b = memory.load8(Access::p_flags_alive_r, part + offsetof(ParticleDatum, flags));
            if (adapter.is_particle_alive(alive_b)) {
                any_alive = true;
                const std::uint32_t b = adapter.bounds_ptr();
                // min_x
                const std::uint32_t b_mnx = memory.load32(Access::b_min_x_r, b + offsetof(Bounds3D, min_x));
                const std::uint32_t p_px = memory.load32(Access::p_px_min_r, part + offsetof(ParticleDatum, pos_x));
                const bool take_mnx = adapter.compare_gt_xmm0(b_mnx, p_px);
                memory.store32(Access::prev_ptr_set_w, adapter.sp_off(0x14u), part);
                std::uint32_t out_mnx = 0u;
                if (take_mnx) {
                    out_mnx = memory.load32(Access::p_px_min_take_r, part + offsetof(ParticleDatum, pos_x));
                } else {
                    out_mnx = memory.load32(Access::b_min_x_keep_r, b + offsetof(Bounds3D, min_x));
                }
                adapter.set_xmm0(out_mnx);
                memory.store32(Access::b_min_x_w, b + offsetof(Bounds3D, min_x), out_mnx);

                // min_y
                const std::uint32_t b_mny = memory.load32(Access::b_min_y_r, b + offsetof(Bounds3D, min_y));
                const std::uint32_t p_py = memory.load32(Access::p_py_min_r, part + offsetof(ParticleDatum, pos_y));
                std::uint32_t out_mny = 0u;
                if (adapter.compare_gt_xmm0(b_mny, p_py)) {
                    out_mny = memory.load32(Access::p_py_min_take_r, part + offsetof(ParticleDatum, pos_y));
                } else {
                    out_mny = memory.load32(Access::b_min_y_keep_r, b + offsetof(Bounds3D, min_y));
                }
                adapter.set_xmm0(out_mny);
                memory.store32(Access::b_min_y_w, b + offsetof(Bounds3D, min_y), out_mny);

                // min_z
                const std::uint32_t b_mnz = memory.load32(Access::b_min_z_r, b + offsetof(Bounds3D, min_z));
                const std::uint32_t p_pz = memory.load32(Access::p_pz_min_r, part + offsetof(ParticleDatum, pos_z));
                std::uint32_t out_mnz = 0u;
                if (adapter.compare_gt_xmm0(b_mnz, p_pz)) {
                    out_mnz = memory.load32(Access::p_pz_min_take_r, part + offsetof(ParticleDatum, pos_z));
                } else {
                    out_mnz = memory.load32(Access::b_min_z_keep_r, b + offsetof(Bounds3D, min_z));
                }
                adapter.set_xmm0(out_mnz);
                memory.store32(Access::b_min_z_w, b + offsetof(Bounds3D, min_z), out_mnz);

                // max_x
                const std::uint32_t b_mxx = memory.load32(Access::b_max_x_r, b + offsetof(Bounds3D, max_x));
                const std::uint32_t p_px2 = memory.load32(Access::p_px_max_r, part + offsetof(ParticleDatum, pos_x));
                std::uint32_t out_mxx = b_mxx;
                if (!adapter.compare_gt_xmm0(b_mxx, p_px2)) {
                    out_mxx = memory.load32(Access::p_px_max_take_r, part + offsetof(ParticleDatum, pos_x));
                    adapter.set_xmm0(out_mxx);
                }
                memory.store32(Access::b_max_x_w, b + offsetof(Bounds3D, max_x), out_mxx);

                // max_y
                const std::uint32_t b_mxy = memory.load32(Access::b_max_y_r, b + offsetof(Bounds3D, max_y));
                const std::uint32_t p_py2 = memory.load32(Access::p_py_max_r, part + offsetof(ParticleDatum, pos_y));
                std::uint32_t out_mxy = b_mxy;
                if (!adapter.compare_gt_xmm0(b_mxy, p_py2)) {
                    out_mxy = memory.load32(Access::p_py_max_take_r, part + offsetof(ParticleDatum, pos_y));
                    adapter.set_xmm0(out_mxy);
                }
                memory.store32(Access::b_max_y_w, b + offsetof(Bounds3D, max_y), out_mxy);

                // max_z
                const std::uint32_t b_mxz = memory.load32(Access::b_max_z_r, b + offsetof(Bounds3D, max_z));
                const std::uint32_t p_pz2 = memory.load32(Access::p_pz_max_r, part + offsetof(ParticleDatum, pos_z));
                if (adapter.compare_gt_xmm0(b_mxz, p_pz2)) {
                    memory.store32(Access::b_max_z_keep_w, b + offsetof(Bounds3D, max_z), b_mxz);
                } else {
                    const std::uint32_t out_mxz = memory.load32(Access::p_pz_max_take_r, part + offsetof(ParticleDatum, pos_z));
                    adapter.set_xmm0(out_mxz);
                    memory.store32(Access::b_max_z_take_w, b + offsetof(Bounds3D, max_z), out_mxz);
                }
            } else {
                any_expired = true;
                const std::uint32_t h_arg = memory.load32(Access::dead_holder_r, adapter.sp_off(0x2cu));
                adapter.push_holder(h_arg);
                memory.load32(Access::dead_em_arg_r, adapter.sp_off(0x34u));
                adapter.call_on_expire();
                memory.load32(Access::dead_tbl_r, kParticlesTablePtrAddr);
                adapter.call_free_particle();
                const std::uint32_t prev = memory.load32(Access::dead_prev_r, adapter.sp_off(0x14u));
                if (adapter.test_prev_and_set_bx1(prev)) {
                    const std::uint32_t nx = memory.load32(Access::dead_next_prev_r, adapter.sp_off(0x10u));
                    memory.store32(Access::dead_prev_next_w, prev + 0x4u, nx);
                } else {
                    const std::uint32_t nx = memory.load32(Access::dead_next_head_r, adapter.sp_off(0x10u));
                    const std::uint32_t hh = memory.load32(Access::dead_holder_head_r, adapter.sp_off(0x2cu));
                    memory.store32(Access::dead_holder_next_w, hh + 0x4u, nx);
                }
            }

            cur_h = memory.load32(Access::loop_next_r, adapter.sp_off(0x10u));
            const bool more = adapter.check_loop_next(cur_h);
            memory.load32(Access::loop_em_arg_r, adapter.sp_off(0x30u));
            if (!more) break;
        }
        adapter.pop_esi();
    }

    const std::uint32_t tdef = memory.load32(Access::post_tag_def_r, adapter.sp_off(0x14u));
    if (adapter.test_reg(tdef)) {
        const std::uint32_t pholder = memory.load32(Access::post_holder_r, adapter.sp_off(0x28u));
        const std::uint32_t pfirst = memory.load32(Access::post_first_r, pholder + 0x4u);
        if (!adapter.is_invalid_handle(pfirst)) {
            const std::uint32_t pdt = memory.load32(Access::post_dt_r, adapter.sp_off(0x38u));
            adapter.push_dt(pdt);
            const std::uint32_t psys = memory.load32(Access::post_sys_r, adapter.sp_off(0x34u));
            adapter.call_post_step_forces(psys);
        }
    }

    const std::uint32_t pdef = memory.load32(Access::post_def_r, adapter.sp_off(0x34u));
    const std::uint8_t pflag = memory.load8(Access::post_def_flag_r, pdef + 0x16u);
    if (adapter.test_def_flag_and_pop_edi(pflag)) {
        const std::uint8_t ae = memory.load8(Access::post_any_expired_r, adapter.sp_off(0x38u));
        if (adapter.test_byte_al(ae)) {
            const std::uint32_t pem = memory.load32(Access::post_em_arg_r, adapter.sp_off(0x28u));
            const std::uint8_t ef = memory.load8(Access::post_em_flags_r, pem + 0xcu);
            memory.store8(Access::post_em_flags_w, pem + 0xcu, adapter.clear_bit3_byte(ef));
        }
    }

    adapter.finish();
    if (!has_particles) return Outcome::empty_list;
    return any_expired ? Outcome::expired_removed : (any_alive ? Outcome::stepped_alive : Outcome::empty_list);
}

} // namespace effect_particle_frame_step_particle_emitter_list
} // namespace halo2::native_effect_particle_frame_step_particle_emitter_list
