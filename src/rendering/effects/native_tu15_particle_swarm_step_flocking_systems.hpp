#pragma once
// Native TU1.5 particle swarm flocking step loop (2C3840).
// Evaluates swarm property curves via 176A40/24FFE0, accumulates neighbor
// cohesion/separation (2C3480), alignment (2C35E0), target attraction, and
// collision avoidance (2C3730), clamps acceleration, blends damped velocity,
// and enforces min/max speed bounds across every particle in the swarm list.
#include <cstddef>
#include <cstdint>

namespace halo2::native_particle_swarm_step_flocking {

inline constexpr std::uint32_t kParticleTablePtrAddr = 0x52d714u;
inline constexpr std::uint32_t kVelocityBlendOldAddr = 0x46a13cu;
inline constexpr std::uint32_t kVelocityBlendNewAddr = 0x46a130u;

inline constexpr std::uint32_t kStackFrameSize = 0xb4u;
inline constexpr std::uint32_t kStackPopBytes = 16u;
inline constexpr std::uint32_t kInvalidHandle = 0xffffffffu;
inline constexpr std::uint32_t kHandleIndexMask = 0xffffu;
inline constexpr std::uint32_t kParticleStrideShift = 0x6u;
inline constexpr std::uint32_t kFastSqrtBias = 0x1fc00000u;

inline constexpr std::uint32_t kEvalGlobalMask = 0x107f0u;
inline constexpr std::uint32_t kEvalClearPerParticleMask = 0xffff07f0u;
inline constexpr std::uint32_t kEvalPerParticleMask = 0xf80fu;

inline constexpr std::uint32_t kEvalContextInitTarget = 0x176a40u;
inline constexpr std::uint32_t kEvalCurveTarget = 0x24ffe0u;
inline constexpr std::uint32_t kFindNearestTarget = 0x2c33a0u;
inline constexpr std::uint32_t kCohesionSeparationTarget = 0x2c3480u;
inline constexpr std::uint32_t kAlignmentTarget = 0x2c35e0u;
inline constexpr std::uint32_t kCollisionAvoidanceTarget = 0x2c3730u;

struct SwarmDefinition {
    std::byte pad0[0x8];
    std::uint32_t properties_ptr;
    std::byte pad1[0x4];
    std::uint32_t eval_flags;
};
static_assert(offsetof(SwarmDefinition, properties_ptr) == 0x8u);
static_assert(offsetof(SwarmDefinition, eval_flags) == 0x10u);

struct ParticleDatumTable {
    std::byte pad0[0x44];
    std::uint32_t data_ptr;
};
static_assert(offsetof(ParticleDatumTable, data_ptr) == 0x44u);

struct SwarmTarget {
    std::byte pad0[0x10];
    float pos_x;
    float pos_y;
    float pos_z;
};
static_assert(offsetof(SwarmTarget, pos_x) == 0x10u);
static_assert(offsetof(SwarmTarget, pos_y) == 0x14u);
static_assert(offsetof(SwarmTarget, pos_z) == 0x18u);

struct SwarmParticle {
    std::uint32_t salt_and_flags;
    std::uint32_t next_handle;
    std::byte pad0[0x14];
    float pos_x;
    float pos_y;
    float pos_z;
    float vel_x;
    float vel_y;
    float vel_z;
};
static_assert(offsetof(SwarmParticle, next_handle) == 0x4u);
static_assert(offsetof(SwarmParticle, pos_x) == 0x1cu);
static_assert(offsetof(SwarmParticle, pos_y) == 0x20u);
static_assert(offsetof(SwarmParticle, pos_z) == 0x24u);
static_assert(offsetof(SwarmParticle, vel_x) == 0x28u);
static_assert(offsetof(SwarmParticle, vel_y) == 0x2cu);
static_assert(offsetof(SwarmParticle, vel_z) == 0x30u);

struct particle_swarm_step_flocking {
    enum class Access : unsigned {
        arg_head_init_read,
        arg_def_init_read,
        def_props_read,
        local_props_write,
        ctx_mask_init_write,
        ctx_owner_init_write,
        ctx_field2_init_write,
        ctx_particle_init_write,
        ctx_owner_set_write,
        ctx_mask_zero_write,
        def_flags_global_read,
        ctx_mask_global_read,
        ctx_mask_global_write,
        loop_def_read,
        loop_next_handle_read,
        loop_head_read,
        particle_table_read,
        particle_data_read,
        ctx_cached_particle_read,
        ctx_mask_reset_read,
        ctx_cached_particle_write,
        ctx_mask_reset_write,
        def_flags_particle_read,
        ctx_field2_particle_read,
        ctx_mask_particle_read,
        ctx_owner_particle_read,
        ctx_mask_post_eval_read,
        particle_next_handle_read,
        ctx_mask_post_eval_write,
        local_next_handle_write,
        props_min_speed_read,
        props_max_speed_read,
        local_min_speed_write,
        props_max_accel_read,
        local_max_speed_write,
        local_max_accel_write,
        accel_x_zero_write,
        accel_y_zero_write,
        accel_z_zero_write,
        props_cohesion_str_read,
        props_cohesion_rad_read,
        arg_cohesion_str_write,
        arg_cohesion_rad_write,
        props_align_w_read,
        arg_align_w_write,
        props_target_read,
        local_target_weight_write,
        arg_target_ptr_read,
        target_pos_y_read,
        target_pos_z_read,
        target_pos_x_read,
        self_pos_y_read,
        self_pos_z_read,
        self_pos_x_read,
        target_dsq_write,
        target_dsq_bits_read,
        target_approx_write,
        target_approx_read,
        local_target_weight_read,
        target_norm_dsq_write,
        target_norm_dsq_read,
        target_rsqrt_write,
        target_rsqrt_read,
        accel_x_target_read,
        accel_y_target_read,
        accel_z_target_read,
        accel_x_target_write,
        accel_y_target_write,
        accel_z_target_write,
        props_avoid_read,
        arg_avoid_dist_write,
        arg_dt_read,
        accel_x_dt_read,
        accel_y_dt_read,
        accel_z_dt_read,
        local_max_accel_read,
        accel_lsq_write,
        accel_lsq_bits_read,
        accel_approx_write,
        accel_approx_read,
        accel_norm_lsq_write,
        accel_norm_lsq_read,
        accel_rsqrt_write,
        accel_rsqrt_read,
        blend_old_const_read,
        vel_x_copy_read,
        local_old_vx_write,
        vel_y_copy_read,
        vel_z_copy_read,
        local_old_vx_read,
        local_old_vy_write,
        local_old_vy_read,
        local_old_vz_write,
        local_old_vz_read,
        vel_x_add_read,
        vel_x_add_write,
        vel_y_add_read,
        vel_y_add_write,
        vel_z_add_read,
        vel_z_add_write,
        blend_new_const_read,
        vel_x_scale_write,
        vel_y_scale_read,
        vel_y_scale_write,
        vel_z_scale_read,
        vel_z_scale_write,
        vel_x_blend_read,
        vel_x_blend_write,
        vel_y_blend_read,
        vel_y_blend_write,
        vel_z_blend_read,
        vel_z_blend_write,
        speed_vy_read,
        speed_vx_read,
        local_max_speed_read,
        hi_vy_read,
        hi_vz_read,
        hi_vx_read,
        hi_lsq_write,
        hi_lsq_read,
        hi_rsqrt_write,
        hi_rsqrt_read,
        hi_norm_vx_read,
        hi_norm_vx_write,
        hi_norm_vy_read,
        hi_norm_vz_read,
        hi_norm_vy_write,
        hi_norm_vz_write,
        hi_scale_vx_read,
        hi_scale_vx_write,
        hi_scale_vy_read,
        hi_scale_vy_write,
        hi_scale_vz_read,
        local_min_speed_read,
        lo_vy_read,
        lo_vz_read,
        lo_vx_read,
        lo_lsq_write,
        lo_lsq_read,
        lo_rsqrt_write,
        lo_rsqrt_read,
        lo_norm_vx_read,
        lo_norm_vx_write,
        lo_norm_vy_read,
        lo_norm_vz_read,
        lo_norm_vy_write,
        lo_norm_vz_write,
        lo_scale_vx_read,
        lo_scale_vx_write,
        lo_scale_vy_read,
        lo_scale_vy_write,
        lo_scale_vz_read,
        final_vel_z_write,
        loop_check_next_read,
    };

    enum class Outcome : unsigned {
        empty_list,
        stepped_in_range,
        stepped_clamped_max_speed,
        stepped_clamped_min_speed,
    };

    template<class Memory, class Abi>
    static Outcome run(Memory &memory, Abi &abi) {
        abi.prologue_alloc_and_push_ebx(kStackFrameSize);
        const std::uint32_t head_handle = memory.load32(Access::arg_head_init_read, abi.esp_val() + 0xc4u);
        abi.push_ebp();
        std::uint32_t def = memory.load32(Access::arg_def_init_read, abi.esp_val() + 0xc0u);
        const std::uint32_t props = memory.load32(Access::def_props_read, def + offsetof(SwarmDefinition, properties_ptr));
        abi.zero_ecx_and_push_esi();
        memory.store32(Access::local_props_write, abi.esp_val() + 0xcu, props);
        const bool has_owner = abi.init_owner_cmp_and_push_edi(head_handle);
        const std::uint32_t sp = abi.esp_val();
        memory.store32(Access::ctx_mask_init_write, sp + 0xb4u, 0u);
        memory.store32(Access::ctx_owner_init_write, sp + 0xb8u, 0u);
        memory.store32(Access::ctx_field2_init_write, sp + 0xbcu, 0u);
        memory.store32(Access::ctx_particle_init_write, sp + 0xc0u, 0u);
        if (has_owner) {
            const std::uint32_t owner_ptr = abi.move_edx_to_eax();
            memory.store32(Access::ctx_owner_set_write, sp + 0xb8u, owner_ptr);
            memory.store32(Access::ctx_mask_zero_write, sp + 0xb4u, 0u);
        }

        const std::uint32_t gflags = memory.load32(Access::def_flags_global_read, def + offsetof(SwarmDefinition, eval_flags));
        abi.eval_global_context(gflags, kEvalGlobalMask, kEvalContextInitTarget);
        const std::uint32_t gmask = memory.load32(Access::ctx_mask_global_read, sp + 0xb4u);
        const std::uint32_t next_gmask = abi.or_eval_mask_and_cmp_head(gmask, head_handle, kInvalidHandle);
        const bool head_empty = abi.last_zf();
        memory.store32(Access::ctx_mask_global_write, sp + 0xb4u, next_gmask);
        if (head_empty) {
            abi.finish(kStackFrameSize, kStackPopBytes);
            return Outcome::empty_list;
        }

        std::uint32_t cur_handle = head_handle;
        std::uint32_t head_h = head_handle;
        bool clamped_max = false;
        bool clamped_min = false;

        for (bool first = true;; first = false) {
            if (!first) {
                def = memory.load32(Access::loop_def_read, sp + 0xc8u);
                cur_handle = memory.load32(Access::loop_next_handle_read, sp + 0x20u);
                head_h = memory.load32(Access::loop_head_read, sp + 0xd0u);
            }
            const std::uint32_t ptbl = memory.load32(Access::particle_table_read, kParticleTablePtrAddr);
            const std::uint32_t pdata = memory.load32(Access::particle_data_read, ptbl + offsetof(ParticleDatumTable, data_ptr));
            const std::uint32_t cached_p = memory.load32(Access::ctx_cached_particle_read, sp + 0xc0u);
            const std::uint32_t particle = abi.resolve_particle_ptr(cur_handle, kHandleIndexMask, kParticleStrideShift, pdata);
            if (!abi.is_equal32(particle, cached_p)) {
                const std::uint32_t cmask = memory.load32(Access::ctx_mask_reset_read, sp + 0xb4u);
                const std::uint32_t reset_mask = abi.mask_particle_cache(particle, cmask, kEvalClearPerParticleMask);
                memory.store32(Access::ctx_cached_particle_write, sp + 0xc0u, particle);
                memory.store32(Access::ctx_mask_reset_write, sp + 0xb4u, reset_mask);
            }

            const std::uint32_t pflags = memory.load32(Access::def_flags_particle_read, def + offsetof(SwarmDefinition, eval_flags));
            const std::uint32_t ctx_f2 = memory.load32(Access::ctx_field2_particle_read, sp + 0xbcu);
            const auto evaluated = [&] {
                if constexpr (requires { abi.evaluate_particle_inputs(pflags, ctx_f2); })
                    return abi.evaluate_particle_inputs(pflags, ctx_f2);
                return false;
            };
            if (!evaluated()) {
                abi.push_eval_ctx_buf();
                const std::uint32_t ctx_mask_p = memory.load32(Access::ctx_mask_particle_read, abi.esp_val() + 0xb8u);
                abi.push_particle_for_eval();
                const std::uint32_t ctx_owner_p = memory.load32(Access::ctx_owner_particle_read, abi.esp_val() + 0xc0u);
                abi.finish_particle_eval(ctx_f2, ctx_mask_p, pflags, ctx_owner_p, kEvalPerParticleMask, kEvalContextInitTarget);
            }

            const std::uint32_t post_mask = memory.load32(Access::ctx_mask_post_eval_read, sp + 0xb4u);
            const std::uint32_t next_h = memory.load32(Access::particle_next_handle_read, particle + offsetof(SwarmParticle, next_handle));
            const std::uint32_t merged_mask = abi.or_eval_mask(post_mask);
            memory.store32(Access::ctx_mask_post_eval_write, sp + 0xb4u, merged_mask);
            memory.store32(Access::local_next_handle_write, sp + 0x20u, next_h);

            const std::uint32_t nearest = abi.find_nearest_neighbor(head_h, particle, kFindNearestTarget);

            const std::uint32_t pr1 = memory.load32(Access::props_min_speed_read, sp + 0x10u);
            const std::uint32_t min_speed = abi.eval_curve_with_ctx(pr1, 0x7cu, nearest, kEvalCurveTarget);
            const std::uint32_t pr2 = memory.load32(Access::props_max_speed_read, sp + 0x10u);
            abi.add_esi_offset(pr2, 0x90u);
            memory.store32(Access::local_min_speed_write, sp + 0x40u, min_speed);
            const std::uint32_t max_speed = abi.eval_max_speed_curve(kEvalCurveTarget);
            const std::uint32_t pr3 = memory.load32(Access::props_max_accel_read, sp + 0x10u);
            abi.add_esi_offset(pr3, 0xa4u);
            memory.store32(Access::local_max_speed_write, sp + 0x28u, max_speed);
            const std::uint32_t max_accel = abi.eval_max_accel_curve(kEvalCurveTarget);
            const bool has_nearest = abi.test_nearest_and_zero_xmm0(nearest);
            memory.store32(Access::local_max_accel_write, sp + 0x54u, max_accel);
            const std::uint32_t zero_bits = abi.zero_xmm0();
            memory.store32(Access::accel_x_zero_write, sp + 0x14u, zero_bits);
            memory.store32(Access::accel_y_zero_write, sp + 0x18u, zero_bits);
            memory.store32(Access::accel_z_zero_write, sp + 0x1cu, zero_bits);

            if (has_nearest) {
                const std::uint32_t pr4 = memory.load32(Access::props_cohesion_str_read, sp + 0x10u);
                const std::uint32_t coh_str = abi.eval_cohesion_str_curve(pr4, 0x18u, kEvalCurveTarget);
                const std::uint32_t pr5 = memory.load32(Access::props_cohesion_rad_read, sp + 0x10u);
                abi.push_float_slot_and_offset(pr5, 0x4u);
                memory.store32(Access::arg_cohesion_str_write, abi.esp_val(), coh_str);
                const std::uint32_t coh_rad = abi.eval_cohesion_rad_curve(kEvalCurveTarget);
                abi.prepare_cohesion_call(nearest, particle);
                memory.store32(Access::arg_cohesion_rad_write, abi.esp_val(), coh_rad);
                abi.call_cohesion_separation(kCohesionSeparationTarget);

                const std::uint32_t pr6 = memory.load32(Access::props_align_w_read, sp + 0x10u);
                const std::uint32_t align_w = abi.eval_align_w_curve(pr6, 0x54u, kEvalCurveTarget);
                abi.push_ecx_slot();
                memory.store32(Access::arg_align_w_write, abi.esp_val(), align_w);
                abi.call_alignment(nearest, particle, kAlignmentTarget);
            }

            const std::uint32_t pr7 = memory.load32(Access::props_target_read, sp + 0x10u);
            const std::uint32_t tgt_w = abi.eval_target_weight(pr7, 0x40u, kEvalCurveTarget);
            abi.set_esi_lea(pr7, 0x2cu);
            memory.store32(Access::local_target_weight_write, sp + 0x2cu, tgt_w);
            (void)abi.eval_target_radius(kEvalCurveTarget);
            if (abi.is_target_radius_positive()) {
                const std::uint32_t tgt = memory.load32(Access::arg_target_ptr_read, sp + 0xccu);
                const std::uint32_t ty = memory.load32(Access::target_pos_y_read, tgt + offsetof(SwarmTarget, pos_y));
                const std::uint32_t tz = memory.load32(Access::target_pos_z_read, tgt + offsetof(SwarmTarget, pos_z));
                const std::uint32_t tx = memory.load32(Access::target_pos_x_read, tgt + offsetof(SwarmTarget, pos_x));
                const std::uint32_t py = memory.load32(Access::self_pos_y_read, particle + offsetof(SwarmParticle, pos_y));
                const std::uint32_t pz = memory.load32(Access::self_pos_z_read, particle + offsetof(SwarmParticle, pos_z));
                const std::uint32_t px = memory.load32(Access::self_pos_x_read, particle + offsetof(SwarmParticle, pos_x));
                const std::uint32_t t_dsq = abi.compute_target_delta_and_dsq(tx, ty, tz, px, py, pz);
                memory.store32(Access::target_dsq_write, sp + 0x44u, t_dsq);
                const std::uint32_t t_dsq_b = memory.load32(Access::target_dsq_bits_read, sp + 0x44u);
                const std::uint32_t t_approx = abi.fast_sqrt_eax(t_dsq_b, kFastSqrtBias);
                memory.store32(Access::target_approx_write, sp + 0x58u, t_approx);
                const std::uint32_t t_approx_r = memory.load32(Access::target_approx_read, sp + 0x58u);
                const bool t_nz = abi.target_ucomiss_and_div(t_approx_r);
                const std::uint32_t tw_r = memory.load32(Access::local_target_weight_read, sp + 0x2cu);
                abi.target_mul_weight(tw_r);
                if (t_nz) {
                    memory.store32(Access::target_norm_dsq_write, sp + 0x4cu, abi.xmm5_bits());
                    const std::uint32_t nd = memory.load32(Access::target_norm_dsq_read, sp + 0x4cu);
                    const std::uint32_t inv = abi.compute_rsqrt_into_xmm0(nd);
                    memory.store32(Access::target_rsqrt_write, sp + 0x34u, inv);
                    const std::uint32_t inv_r = memory.load32(Access::target_rsqrt_read, sp + 0x34u);
                    abi.scale_target_dir(inv_r);
                }
                const std::uint32_t ax = memory.load32(Access::accel_x_target_read, sp + 0x14u);
                const std::uint32_t ay = memory.load32(Access::accel_y_target_read, sp + 0x18u);
                const std::uint32_t az = memory.load32(Access::accel_z_target_read, sp + 0x1cu);
                abi.add_target_accel(ax, ay, az);
                memory.store32(Access::accel_x_target_write, sp + 0x14u, abi.xmm1_bits());
                memory.store32(Access::accel_y_target_write, sp + 0x18u, abi.xmm2_bits());
                memory.store32(Access::accel_z_target_write, sp + 0x1cu, abi.xmm3_bits());
            }

            const std::uint32_t pr8 = memory.load32(Access::props_avoid_read, sp + 0x10u);
            const std::uint32_t avoid_d = abi.eval_avoid_dist(pr8, 0x68u, kEvalCurveTarget);
            abi.prepare_avoid_call(particle);
            memory.store32(Access::arg_avoid_dist_write, abi.esp_val(), avoid_d);
            abi.call_collision_avoidance(kCollisionAvoidanceTarget);

            const std::uint32_t dt = memory.load32(Access::arg_dt_read, sp + 0xd4u);
            const std::uint32_t ax_dt = memory.load32(Access::accel_x_dt_read, sp + 0x14u);
            const std::uint32_t ay_dt = memory.load32(Access::accel_y_dt_read, sp + 0x18u);
            const std::uint32_t az_dt = memory.load32(Access::accel_z_dt_read, sp + 0x1cu);
            const std::uint32_t a_lsq = abi.scale_accel_by_dt_and_lsq(dt, ax_dt, ay_dt, az_dt);
            const std::uint32_t ma_r = memory.load32(Access::local_max_accel_read, sp + 0x54u);
            abi.set_xmm4(ma_r);
            memory.store32(Access::accel_lsq_write, sp + 0x5cu, a_lsq);
            const std::uint32_t a_lsq_b = memory.load32(Access::accel_lsq_bits_read, sp + 0x5cu);
            const std::uint32_t a_approx = abi.fast_sqrt_ecx(a_lsq_b, kFastSqrtBias);
            memory.store32(Access::accel_approx_write, sp + 0x3cu, a_approx);
            const std::uint32_t a_approx_r = memory.load32(Access::accel_approx_read, sp + 0x3cu);
            if (abi.accel_exceeds_max(a_approx_r)) {
                if (abi.ucomiss_xmm0_xmm7()) {
                    memory.store32(Access::accel_norm_lsq_write, sp + 0x24u, abi.xmm0_bits());
                    const std::uint32_t nlsq = memory.load32(Access::accel_norm_lsq_read, sp + 0x24u);
                    const std::uint32_t inv = abi.compute_rsqrt_into_xmm0(nlsq);
                    memory.store32(Access::accel_rsqrt_write, sp + 0x6cu, inv);
                    const std::uint32_t inv_r = memory.load32(Access::accel_rsqrt_read, sp + 0x6cu);
                    abi.normalize_dv(inv_r);
                }
                abi.scale_dv_by_max_accel();
            }

            const std::uint32_t blend_old = memory.load32(Access::blend_old_const_read, kVelocityBlendOldAddr);
            const std::uint32_t vel = abi.setup_vel_ptr(blend_old, particle, offsetof(SwarmParticle, vel_x));
            const std::uint32_t ovx = memory.load32(Access::vel_x_copy_read, vel + 0x0u);
            memory.store32(Access::local_old_vx_write, sp + 0x60u, ovx);
            const std::uint32_t ovy = memory.load32(Access::vel_y_copy_read, vel + 0x4u);
            const std::uint32_t ovz = memory.load32(Access::vel_z_copy_read, vel + 0x8u);
            const std::uint32_t lovx = memory.load32(Access::local_old_vx_read, sp + 0x60u);
            abi.mul_old_vx(lovx);
            memory.store32(Access::local_old_vy_write, sp + 0x64u, ovy);
            const std::uint32_t lovy = memory.load32(Access::local_old_vy_read, sp + 0x64u);
            abi.set_xmm4(lovy);
            memory.store32(Access::local_old_vz_write, sp + 0x68u, ovz);
            const std::uint32_t lovz = memory.load32(Access::local_old_vz_read, sp + 0x68u);
            abi.mul_old_vyz(lovz);

            const std::uint32_t cvx = memory.load32(Access::vel_x_add_read, vel + 0x0u);
            memory.store32(Access::vel_x_add_write, vel + 0x0u, abi.add_dvx(cvx));
            const std::uint32_t cvy = memory.load32(Access::vel_y_add_read, vel + 0x4u);
            memory.store32(Access::vel_y_add_write, vel + 0x4u, abi.add_dvy(cvy));
            const std::uint32_t cvz = memory.load32(Access::vel_z_add_read, vel + 0x8u);
            memory.store32(Access::vel_z_add_write, vel + 0x8u, abi.add_dvz(cvz));

            const std::uint32_t blend_new = memory.load32(Access::blend_new_const_read, kVelocityBlendNewAddr);
            memory.store32(Access::vel_x_scale_write, vel + 0x0u, abi.scale_new_vx(blend_new));
            const std::uint32_t svy = memory.load32(Access::vel_y_scale_read, vel + 0x4u);
            memory.store32(Access::vel_y_scale_write, vel + 0x4u, abi.scale_new_comp(svy));
            const std::uint32_t svz = memory.load32(Access::vel_z_scale_read, vel + 0x8u);
            memory.store32(Access::vel_z_scale_write, vel + 0x8u, abi.scale_new_comp(svz));

            const std::uint32_t bvx = memory.load32(Access::vel_x_blend_read, vel + 0x0u);
            memory.store32(Access::vel_x_blend_write, vel + 0x0u, abi.blend_vx(bvx));
            const std::uint32_t bvy = memory.load32(Access::vel_y_blend_read, vel + 0x4u);
            memory.store32(Access::vel_y_blend_write, vel + 0x4u, abi.blend_vy(bvy));
            const std::uint32_t bvz = memory.load32(Access::vel_z_blend_read, vel + 0x8u);
            memory.store32(Access::vel_z_blend_write, vel + 0x8u, abi.blend_vz(bvz));

            const std::uint32_t sp_vy = memory.load32(Access::speed_vy_read, vel + 0x4u);
            abi.speed_sq_zy(sp_vy);
            const std::uint32_t sp_vx = memory.load32(Access::speed_vx_read, vel + 0x0u);
            abi.speed_sq_add_x(sp_vx);
            const std::uint32_t max_sp = memory.load32(Access::local_max_speed_read, sp + 0x28u);
            if (abi.speed_exceeds_max(max_sp)) {
                clamped_max = true;
                const std::uint32_t hvy = memory.load32(Access::hi_vy_read, vel + 0x4u);
                const std::uint32_t hvz = memory.load32(Access::hi_vz_read, vel + 0x8u);
                const std::uint32_t hvx = memory.load32(Access::hi_vx_read, vel + 0x0u);
                if (abi.recompute_len_sq_hi_and_test(hvx, hvy, hvz)) {
                    memory.store32(Access::hi_lsq_write, sp + 0x30u, abi.xmm0_bits());
                    const std::uint32_t hlsq = memory.load32(Access::hi_lsq_read, sp + 0x30u);
                    const std::uint32_t inv = abi.compute_rsqrt_into_xmm0(hlsq);
                    memory.store32(Access::hi_rsqrt_write, sp + 0x38u, inv);
                    const std::uint32_t inv_r = memory.load32(Access::hi_rsqrt_read, sp + 0x38u);
                    abi.set_xmm0(inv_r);
                    const std::uint32_t nvx = memory.load32(Access::hi_norm_vx_read, vel + 0x0u);
                    memory.store32(Access::hi_norm_vx_write, vel + 0x0u, abi.mul_xmm2_xmm0(nvx));
                    const std::uint32_t nvy = memory.load32(Access::hi_norm_vy_read, vel + 0x4u);
                    memory.store32(Access::hi_norm_vy_write, vel + 0x4u, abi.mul_xmm2_xmm0(nvy));
                    const std::uint32_t nvz = memory.load32(Access::hi_norm_vz_read, vel + 0x8u);
                    memory.store32(Access::hi_norm_vz_write, vel + 0x8u, abi.mul_xmm2_xmm0(nvz));
                }
                const std::uint32_t svx = memory.load32(Access::hi_scale_vx_read, vel + 0x0u);
                memory.store32(Access::hi_scale_vx_write, vel + 0x0u, abi.mul_xmm0_xmm1(svx));
                const std::uint32_t svy2 = memory.load32(Access::hi_scale_vy_read, vel + 0x4u);
                memory.store32(Access::hi_scale_vy_write, vel + 0x4u, abi.mul_xmm0_xmm1(svy2));
                const std::uint32_t svz2 = memory.load32(Access::hi_scale_vz_read, vel + 0x8u);
                memory.store32(Access::final_vel_z_write, vel + 0x8u, abi.mul_xmm0_xmm1(svz2));
            } else {
                const std::uint32_t min_sp = memory.load32(Access::local_min_speed_read, sp + 0x40u);
                if (abi.speed_below_min(min_sp)) {
                    clamped_min = true;
                    const std::uint32_t lvy = memory.load32(Access::lo_vy_read, vel + 0x4u);
                    const std::uint32_t lvz = memory.load32(Access::lo_vz_read, vel + 0x8u);
                    const std::uint32_t lvx = memory.load32(Access::lo_vx_read, vel + 0x0u);
                    if (abi.recompute_len_sq_lo_and_test(lvx, lvy, lvz)) {
                        memory.store32(Access::lo_lsq_write, sp + 0x48u, abi.xmm0_bits());
                        const std::uint32_t llsq = memory.load32(Access::lo_lsq_read, sp + 0x48u);
                        const std::uint32_t inv = abi.compute_rsqrt_into_xmm0(llsq);
                        memory.store32(Access::lo_rsqrt_write, sp + 0x50u, inv);
                        const std::uint32_t inv_r = memory.load32(Access::lo_rsqrt_read, sp + 0x50u);
                        abi.set_xmm0(inv_r);
                        const std::uint32_t nvx = memory.load32(Access::lo_norm_vx_read, vel + 0x0u);
                        memory.store32(Access::lo_norm_vx_write, vel + 0x0u, abi.mul_xmm1_xmm0(nvx));
                        const std::uint32_t nvy = memory.load32(Access::lo_norm_vy_read, vel + 0x4u);
                        const std::uint32_t nvz = memory.load32(Access::lo_norm_vz_read, vel + 0x8u);
                        abi.mul_lo_yz(nvy, nvz);
                        memory.store32(Access::lo_norm_vy_write, vel + 0x4u, abi.xmm1_bits());
                        memory.store32(Access::lo_norm_vz_write, vel + 0x8u, abi.xmm0_bits());
                    }
                    const std::uint32_t svx = memory.load32(Access::lo_scale_vx_read, vel + 0x0u);
                    memory.store32(Access::lo_scale_vx_write, vel + 0x0u, abi.mul_xmm0_xmm3(svx));
                    const std::uint32_t svy2 = memory.load32(Access::lo_scale_vy_read, vel + 0x4u);
                    memory.store32(Access::lo_scale_vy_write, vel + 0x4u, abi.mul_xmm0_xmm3(svy2));
                    const std::uint32_t svz2 = memory.load32(Access::lo_scale_vz_read, vel + 0x8u);
                    memory.store32(Access::final_vel_z_write, vel + 0x8u, abi.mul_xmm0_xmm3(svz2));
                }
            }

            const std::uint32_t check_next = memory.load32(Access::loop_check_next_read, sp + 0x20u);
            if (abi.is_equal32(check_next, kInvalidHandle)) break;
        }

        abi.finish(kStackFrameSize, kStackPopBytes);
        if (clamped_max) return Outcome::stepped_clamped_max_speed;
        if (clamped_min) return Outcome::stepped_clamped_min_speed;
        return Outcome::stepped_in_range;
    }
};

} // namespace halo2::native_particle_swarm_step_flocking
