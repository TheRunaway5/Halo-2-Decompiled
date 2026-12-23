#pragma once
// Pure native domain logic for evaluating turbulence curves and applying velocity/spin forces to particles (2C3E30).
#include <cstddef>
#include <cstdint>

namespace halo2::native_effect_particle_frame_apply_particle_turbulence_forces {

inline constexpr std::uint32_t kFrameSize = 0x78u;
inline constexpr std::uint32_t kParticlesTablePtrAddr = 0x52d714u;
inline constexpr std::uint32_t kOneFloatAddr = 0x46a0d0u;
inline constexpr std::uint32_t kHalfFloatAddr = 0x46a0ccu;
inline constexpr std::uint32_t kPlayersTablePtrAddr = 0x4ecc18u;
inline constexpr std::uint32_t kGameTimeGlobalsPtrAddr = 0x51df54u;
inline constexpr std::uint32_t kInvalidHandle = 0xffffffffu;
inline constexpr std::uint32_t kCurveCount = 3u;
inline constexpr std::uint32_t kCurveDefStride = 0x14u;
inline constexpr std::uint32_t kConstantInputMask = 0x107f0u;
inline constexpr std::uint32_t kParticleInputMask = 0xf80fu;
inline constexpr std::uint32_t kCacheResetMask = 0xffff07f0u;
inline constexpr std::uint32_t kParticleInactiveFlags = 0x9u;
inline constexpr std::uint32_t kSeedEntryStride = 0xb0u;
inline constexpr std::uint32_t kEvalInputsTarget = 0x176a40u;
inline constexpr std::uint32_t kEvalCurveTarget = 0x24ffe0u;
inline constexpr std::uint32_t kNoiseVecTarget = 0x219e40u;
inline constexpr std::uint32_t kNoiseScalarTarget = 0x17f790u;

struct EvalContext {
    std::uint8_t pad_00[0x8u];
    std::uint32_t force_def_ptr;
    std::uint32_t constant_curve_mask;
    std::uint32_t input_mask;
};
static_assert(offsetof(EvalContext, force_def_ptr) == 0x8u);
static_assert(offsetof(EvalContext, constant_curve_mask) == 0xcu);
static_assert(offsetof(EvalContext, input_mask) == 0x10u);

struct ParticleTable {
    std::uint8_t pad_00[0x44u];
    std::uint32_t data_ptr;
};
static_assert(offsetof(ParticleTable, data_ptr) == 0x44u);

struct ParticleDatum {
    std::uint16_t salt;
    std::uint8_t flags;
    std::uint8_t pad_03;
    std::uint32_t next_handle;
    std::uint32_t age;
    std::uint8_t pad_0c[0x10u];
    std::uint32_t pos_x;
    std::uint32_t pos_y;
    std::uint32_t pos_z;
    std::uint32_t vel_x;
    std::uint32_t vel_y;
    std::uint32_t vel_z;
    std::uint32_t spin;
};
static_assert(offsetof(ParticleDatum, flags) == 0x2u);
static_assert(offsetof(ParticleDatum, next_handle) == 0x4u);
static_assert(offsetof(ParticleDatum, age) == 0x8u);
static_assert(offsetof(ParticleDatum, pos_x) == 0x1cu);
static_assert(offsetof(ParticleDatum, vel_x) == 0x28u);
static_assert(offsetof(ParticleDatum, spin) == 0x34u);

struct ParticleSystemDatum {
    std::uint8_t pad_00[0x20u];
    std::int16_t seed_index;
};
static_assert(offsetof(ParticleSystemDatum, seed_index) == 0x20u);

struct SeedTableHolder {
    std::uint8_t pad_00[0xa0u];
    std::uint32_t entries_ptr;
};
static_assert(offsetof(SeedTableHolder, entries_ptr) == 0xa0u);

struct GameTimeGlobals {
    std::uint32_t pad_00;
    std::uint32_t tick_dt;
    std::uint32_t tick_count;
};
static_assert(offsetof(GameTimeGlobals, tick_dt) == 0x4u);
static_assert(offsetof(GameTimeGlobals, tick_count) == 0x8u);

namespace effect_particle_frame_apply_particle_turbulence_forces {

enum class Access : unsigned {
    arg2_r,
    arg0_r,
    arg1_r,
    ctx_mask_r,
    ctx_force_def_r,
    cur_handle_w,
    cache_mask_init_w,
    cache_sys_init_w,
    cache_slot2_init_w,
    cache_part_init_w,
    curve0_init_w,
    curve1_init_w,
    curve2_init_w,
    pending_mask_init_w,
    cache_sys_set_w,
    cache_mask_zero_w,
    ctx_input_mask_r,
    cache_mask_or_r,
    cache_mask_or_w,
    curves_base_w,
    pending_mask_r,
    const_curve_val_w,
    pending_mask_w,
    arg2_empty_check_r,
    cur_handle_r,
    particles_table_r,
    particles_data_r,
    particle_next_r,
    cur_handle_next_w,
    particle_flags_r,
    one_const_r,
    particle_age_r,
    cache_part_r,
    cache_mask_reset_r,
    cache_part_set_w,
    cache_mask_reset_w,
    arg0_loop_r,
    ctx_input_mask_loop_r,
    cache_sys_loop_r,
    cache_mask_loop_r,
    cache_slot2_loop_r,
    cache_mask_post_r,
    curves_base_r,
    cache_mask_post_w,
    arg0_inner_r,
    ctx_mask_inner_r,
    var_curve_val_w,
    arg1_seed_r,
    sys_seed_index_r,
    players_table_r,
    seed_entries_ptr_r,
    seed_entry_val_r,
    game_time_ptr_r,
    game_time_ticks_r,
    game_time_dt_r,
    curve1_r,
    dt_arg_a_r,
    noise_phase_w,
    half_const_r,
    dt_arg_b_r,
    noise_y_r,
    noise_z_r,
    curve0_r,
    curve2_r,
    particle_spin_r,
    particle_spin_w,
    noise_x_r,
    particle_vel_x_r,
    particle_vel_x_w,
    particle_vel_y_r,
    particle_vel_y_w,
    particle_vel_z_r,
    particle_vel_z_w,
    cur_handle_loop_check_r,
};

enum class Outcome : unsigned {
    empty_list,
    all_skipped,
    applied_forces,
};

template<class Memory, class Adapter>
Outcome run(Memory &memory, Adapter &adapter) {
    adapter.alloc_frame();
    const std::uint32_t first_handle = memory.load32(Access::arg2_r, adapter.sp_off(0x84u));
    const std::uint32_t ctx = memory.load32(Access::arg0_r, adapter.sp_off(0x7cu));
    adapter.zero_xmm0();
    const std::uint32_t sys_ptr = memory.load32(Access::arg1_r, adapter.sp_off(0x80u));
    adapter.push_ebx();
    const std::uint32_t mask0 = memory.load32(Access::ctx_mask_r, ctx + offsetof(EvalContext, constant_curve_mask));
    adapter.push_ebp();
    const std::uint32_t force_def = memory.load32(Access::ctx_force_def_r, ctx + offsetof(EvalContext, force_def_ptr));
    adapter.push_esi_edi_and_clear();
    memory.store32(Access::cur_handle_w, adapter.sp_off(0x14u), first_handle);
    const bool has_sys = adapter.clear_eax_and_test_sys(sys_ptr);
    memory.store32(Access::cache_mask_init_w, adapter.sp_off(0x78u), 0u);
    memory.store32(Access::cache_sys_init_w, adapter.sp_off(0x7cu), 0u);
    memory.store32(Access::cache_slot2_init_w, adapter.sp_off(0x80u), 0u);
    memory.store32(Access::cache_part_init_w, adapter.sp_off(0x84u), 0u);
    memory.store32(Access::curve0_init_w, adapter.sp_off(0x1cu), adapter.xmm0_bits());
    memory.store32(Access::curve1_init_w, adapter.sp_off(0x20u), adapter.xmm0_bits());
    memory.store32(Access::curve2_init_w, adapter.sp_off(0x24u), adapter.xmm0_bits());
    memory.store32(Access::pending_mask_init_w, adapter.sp_off(0x10u), mask0);
    if (has_sys) {
        adapter.set_eax_from_ecx();
        memory.store32(Access::cache_sys_set_w, adapter.sp_off(0x7cu), sys_ptr);
        memory.store32(Access::cache_mask_zero_w, adapter.sp_off(0x78u), 0u);
    }

    const std::uint32_t input_mask = memory.load32(Access::ctx_input_mask_r, ctx + offsetof(EvalContext, input_mask));
    adapter.call_eval_const_inputs(input_mask);
    const std::uint32_t prev_cmask = memory.load32(Access::cache_mask_or_r, adapter.sp_off(0x78u));
    const std::uint32_t merged_cmask = adapter.or_const_mask(prev_cmask);
    memory.store32(Access::cache_mask_or_w, adapter.sp_off(0x78u), merged_cmask);
    const std::uint32_t curves_base = adapter.init_curves_base(force_def);
    memory.store32(Access::curves_base_w, adapter.sp_off(0x18u), curves_base);
    adapter.set_esi_curves_base(curves_base);

    for (;;) {
        if (!adapter.const_loop_has_pending()) break;
        if (adapter.const_loop_bit_matches()) {
            const std::uint32_t val_bits = adapter.call_eval_curve_const();
            const std::uint32_t pend = memory.load32(Access::pending_mask_r, adapter.sp_off(0x10u));
            const std::uint32_t rem = adapter.clear_pending_bit(pend);
            memory.store32(Access::const_curve_val_w, adapter.const_curve_slot_addr(), val_bits);
            memory.store32(Access::pending_mask_w, adapter.sp_off(0x10u), rem);
            adapter.set_ebx_pending(rem);
        }
        if (!adapter.const_loop_advance()) break;
    }

    const std::uint32_t check_h = memory.load32(Access::arg2_empty_check_r, adapter.sp_off(0x94u));
    if (adapter.is_invalid_handle(check_h)) {
        adapter.finish();
        return Outcome::empty_list;
    }

    bool any_applied = false;
    for (;;) {
        const std::uint32_t cur_h = memory.load32(Access::cur_handle_r, adapter.sp_off(0x14u));
        const std::uint32_t ptbl = memory.load32(Access::particles_table_r, kParticlesTablePtrAddr);
        const std::uint32_t pdata = memory.load32(Access::particles_data_r, ptbl + offsetof(ParticleTable, data_ptr));
        const std::uint32_t poff = adapter.scale_particle_handle(cur_h);
        const std::uint32_t next_h = memory.load32(Access::particle_next_r, pdata + poff + offsetof(ParticleDatum, next_handle));
        const std::uint32_t part = adapter.add_particle_base(poff, pdata);
        memory.store32(Access::cur_handle_next_w, adapter.sp_off(0x14u), next_h);

        const std::uint8_t pflags = memory.load8(Access::particle_flags_r, part + offsetof(ParticleDatum, flags));
        bool skip = adapter.is_particle_inactive(pflags);
        if (!skip) {
            const std::uint32_t one = memory.load32(Access::one_const_r, kOneFloatAddr);
            const std::uint32_t age = memory.load32(Access::particle_age_r, part + offsetof(ParticleDatum, age));
            skip = adapter.is_age_above_one(one, age);
        }
        if (!skip) {
            any_applied = true;
            const std::uint32_t cached_p = memory.load32(Access::cache_part_r, adapter.sp_off(0x84u));
            if (adapter.particle_cache_miss(part, cached_p)) {
                const std::uint32_t cm = memory.load32(Access::cache_mask_reset_r, adapter.sp_off(0x78u));
                const std::uint32_t masked = adapter.reset_particle_cache(part, cm);
                memory.store32(Access::cache_part_set_w, adapter.sp_off(0x84u), part);
                memory.store32(Access::cache_mask_reset_w, adapter.sp_off(0x78u), masked);
            }
            const std::uint32_t ctx2 = memory.load32(Access::arg0_loop_r, adapter.sp_off(0x8cu));
            const std::uint32_t imask2 = memory.load32(Access::ctx_input_mask_loop_r, ctx2 + offsetof(EvalContext, input_mask));
            const std::uint32_t csys = memory.load32(Access::cache_sys_loop_r, adapter.sp_off(0x7cu));
            adapter.push_cache_ptr();
            const std::uint32_t cmask_now = memory.load32(Access::cache_mask_loop_r, adapter.sp_off(0x7cu));
            adapter.push_cached_part();
            const std::uint32_t cslot2 = memory.load32(Access::cache_slot2_loop_r, adapter.sp_off(0x88u));
            adapter.call_eval_part_inputs(cmask_now, cslot2, csys, imask2);

            const std::uint32_t cm_post = memory.load32(Access::cache_mask_post_r, adapter.sp_off(0x78u));
            const std::uint32_t cm_merged = adapter.or_part_mask(cm_post);
            memory.load32(Access::curves_base_r, adapter.sp_off(0x18u));
            memory.store32(Access::cache_mask_post_w, adapter.sp_off(0x78u), cm_merged);
            adapter.init_var_curve_loop();

            for (;;) {
                const std::uint32_t bit = adapter.var_curve_bit();
                const std::uint32_t ctx3 = memory.load32(Access::arg0_inner_r, adapter.sp_off(0x8cu));
                const std::uint32_t cmask3 = memory.load32(Access::ctx_mask_inner_r, ctx3 + offsetof(EvalContext, constant_curve_mask));
                if (adapter.is_var_curve(cmask3, bit)) {
                    const std::uint32_t val = adapter.call_eval_curve_var();
                    memory.store32(Access::var_curve_val_w, adapter.var_curve_slot_addr(), val);
                }
                if (!adapter.var_curve_advance()) break;
            }

            const std::uint32_t sys2 = memory.load32(Access::arg1_seed_r, adapter.sp_off(0x90u));
            const std::uint16_t seed_idx = memory.load16(Access::sys_seed_index_r, sys2 + offsetof(ParticleSystemDatum, seed_index));
            if (adapter.has_seed_index(seed_idx)) {
                const std::uint32_t seed_off = adapter.sx16_seed_index(seed_idx);
                const std::uint32_t pt = memory.load32(Access::players_table_r, kPlayersTablePtrAddr);
                const std::uint32_t scaled = adapter.scale_seed_index(seed_off);
                const std::uint32_t entries = memory.load32(Access::seed_entries_ptr_r, pt + offsetof(SeedTableHolder, entries_ptr));
                memory.load16(Access::seed_entry_val_r, entries + scaled + 0x76u);
            }
            adapter.call_noise_vec(part);

            const std::uint32_t gt = memory.load32(Access::game_time_ptr_r, kGameTimeGlobalsPtrAddr);
            const std::uint32_t ticks = memory.load32(Access::game_time_ticks_r, gt + offsetof(GameTimeGlobals, tick_count));
            const std::uint32_t tick_dt = memory.load32(Access::game_time_dt_r, gt + offsetof(GameTimeGlobals, tick_dt));
            adapter.sse_time_base(ticks, tick_dt);
            const std::uint32_t c1 = memory.load32(Access::curve1_r, adapter.sp_off(0x20u));
            const std::uint32_t dt_a = memory.load32(Access::dt_arg_a_r, adapter.sp_off(0x98u));
            const std::uint32_t phase_bits = adapter.sse_phase_and_push(c1, dt_a);
            memory.store32(Access::noise_phase_w, adapter.sp_off(0x0u), phase_bits);
            adapter.call_noise_scalar();

            const std::uint32_t half = memory.load32(Access::half_const_r, kHalfFloatAddr);
            const std::uint32_t dt_b = memory.load32(Access::dt_arg_b_r, adapter.sp_off(0x98u));
            const std::uint32_t ny = memory.load32(Access::noise_y_r, adapter.sp_off(0x2cu));
            const std::uint32_t nz = memory.load32(Access::noise_z_r, adapter.sp_off(0x30u));
            const std::uint32_t c0 = memory.load32(Access::curve0_r, adapter.sp_off(0x1cu));
            const std::uint32_t c2 = memory.load32(Access::curve2_r, adapter.sp_off(0x24u));
            adapter.sse_scale_noise_and_curves(half, dt_b, ny, nz, c0, c2);

            const std::uint32_t p_now = adapter.particle_ptr();
            const std::uint32_t spin = memory.load32(Access::particle_spin_r, p_now + offsetof(ParticleDatum, spin));
            memory.store32(Access::particle_spin_w, p_now + offsetof(ParticleDatum, spin), adapter.sse_add_spin(spin));

            const std::uint32_t nx = memory.load32(Access::noise_x_r, adapter.sp_off(0x28u));
            adapter.sse_scale_vel_delta(nx);

            const std::uint32_t vx = memory.load32(Access::particle_vel_x_r, p_now + offsetof(ParticleDatum, vel_x));
            memory.store32(Access::particle_vel_x_w, p_now + offsetof(ParticleDatum, vel_x), adapter.sse_add_vel(vx, 1));
            const std::uint32_t vy = memory.load32(Access::particle_vel_y_r, p_now + offsetof(ParticleDatum, vel_y));
            memory.store32(Access::particle_vel_y_w, p_now + offsetof(ParticleDatum, vel_y), adapter.sse_add_vel(vy, 2));
            const std::uint32_t vz = memory.load32(Access::particle_vel_z_r, p_now + offsetof(ParticleDatum, vel_z));
            memory.store32(Access::particle_vel_z_w, p_now + offsetof(ParticleDatum, vel_z), adapter.sse_add_vel(vz, 3));
        }

        const std::uint32_t next_check = memory.load32(Access::cur_handle_loop_check_r, adapter.sp_off(0x14u));
        if (adapter.is_invalid_handle(next_check)) break;
    }

    adapter.finish();
    return any_applied ? Outcome::applied_forces : Outcome::all_skipped;
}

} // namespace effect_particle_frame_apply_particle_turbulence_forces
} // namespace halo2::native_effect_particle_frame_apply_particle_turbulence_forces
