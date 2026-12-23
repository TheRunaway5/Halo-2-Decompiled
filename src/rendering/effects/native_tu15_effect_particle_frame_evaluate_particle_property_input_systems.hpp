#pragma once
// Pure native domain logic for evaluating a particle property curve input channel (252100).
#include <cstddef>
#include <cstdint>
#include <stdexcept>

namespace halo2::native_effect_particle_frame_evaluate_particle_property_input {

inline constexpr std::uint32_t kFrameSize = 0x1cu;
inline constexpr std::uint32_t kMaxChannelIndex = 0x10u;
inline constexpr std::uint32_t kJumpTableAddr = 0x252430u;
inline constexpr std::uint32_t kRecip65535Addr = 0x46a160u;
inline constexpr std::uint32_t kRecip255Addr = 0x46a0c4u;
inline constexpr std::uint32_t kOneFloatAddr = 0x46a0d0u;
inline constexpr std::uint32_t kGameTimeGlobalsPtrAddr = 0x51df54u;
inline constexpr std::uint32_t kEffectsTablePtrAddr = 0x4f720cu;
inline constexpr std::uint32_t kEffectDatumStride = 0x190u;
inline constexpr std::uint32_t kInvalidHandle = 0xffffffffu;
inline constexpr std::uint32_t kCameraPosXAddr = 0x491e38u;
inline constexpr std::uint32_t kCameraPosYAddr = 0x491e3cu;
inline constexpr std::uint32_t kCameraPosZAddr = 0x491e40u;
inline constexpr std::uint32_t kCameraFwdXAddr = 0x491e44u;
inline constexpr std::uint32_t kCameraFwdYAddr = 0x491e48u;
inline constexpr std::uint32_t kCameraFwdZAddr = 0x491e4cu;
inline constexpr std::uint32_t kCameraUpXAddr = 0x491e50u;
inline constexpr std::uint32_t kCameraUpYAddr = 0x491e54u;
inline constexpr std::uint32_t kCameraUpZAddr = 0x491e58u;
inline constexpr std::uint32_t kNormalizeVec3Target = 0x4efa0u;

struct ParticleDatum {
    std::uint8_t pad_00[0x8u];
    std::uint32_t age;
    std::uint32_t pad_0c;
    std::uint32_t random_0;
    std::uint8_t pad_14[0x8u];
    std::uint32_t pos_x;
    std::uint32_t pos_y;
    std::uint32_t pos_z;
    std::uint8_t pad_28[0x10u];
    std::uint32_t spin_or_freq;
};
static_assert(offsetof(ParticleDatum, age) == 0x8u);
static_assert(offsetof(ParticleDatum, random_0) == 0x10u);
static_assert(offsetof(ParticleDatum, pos_x) == 0x1cu);
static_assert(offsetof(ParticleDatum, spin_or_freq) == 0x38u);

struct EmitterDatum {
    std::uint32_t pad_00;
    std::uint32_t age;
    std::uint8_t pad_08[0x10u];
    std::uint32_t effect_handle;
};
static_assert(offsetof(EmitterDatum, age) == 0x4u);
static_assert(offsetof(EmitterDatum, effect_handle) == 0x18u);

struct ParticleSystemDatum {
    std::uint8_t pad_00[0x3u];
    std::uint8_t scale_byte;
    std::uint8_t pad_04[0x18u];
    std::uint32_t age;
};
static_assert(offsetof(ParticleSystemDatum, scale_byte) == 0x3u);
static_assert(offsetof(ParticleSystemDatum, age) == 0x1cu);

namespace effect_particle_frame_evaluate_particle_property_input {

enum class Access : unsigned {
    jump_table_r,
    p_age_r,
    p_rand0_r,
    p_u16_a_r,
    recip65535_a_r,
    p_u16_b_r,
    recip65535_b_r,
    e_age_r,
    e_chan_r,
    s_age_r,
    gt_ptr_r,
    gt_ticks_r,
    gt_dt_r,
    eff_h_a_r,
    eff_tbl_a_r,
    eff_data_a_r,
    eff_scale_a_r,
    eff_h_b_r,
    eff_tbl_b_r,
    eff_data_b_r,
    eff_scale_b_r,
    spin_f0_r,
    spin_spill_w,
    spin_reload_r,
    spin_f1_r,
    cf_px_r,
    cf_cx_r,
    cf_dx_w,
    cf_py_r,
    cf_cy_r,
    cf_dy_w,
    cf_pz_r,
    cf_cz_r,
    cf_dz_w,
    cf_ndz_r,
    cf_fz_r,
    cf_ndy_r,
    cf_fy_r,
    cf_fx_r,
    cf_ndx_r,
    cf_freq_r,
    cf_spill_w,
    cf_reload_r,
    cf_one_r,
    cr_px_r,
    cr_cx_r,
    cr_uy_r,
    cr_fz_r,
    cr_fy_r,
    cr_dx_w,
    cr_py_r,
    cr_cy_r,
    cr_dy_w,
    cr_pz_r,
    cr_cz_r,
    cr_dz_w,
    cr_uz_r,
    cr_ux_r,
    cr_rx_w,
    cr_fx_r,
    cr_ry_w,
    cr_rz_w,
    cr_rz_r,
    cr_ndz_r,
    cr_ry_r,
    cr_ndy_r,
    cr_rx_r,
    cr_ndx_r,
    cr_freq_r,
    cr_spill_w,
    cr_reload_r,
    wrap_one_r,
    sys_byte_r,
    recip255_r,
};

enum class Outcome : unsigned {
    out_of_range,
    particle_age,
    particle_random_0,
    particle_u16_a,
    particle_u16_b,
    emitter_age,
    emitter_channel,
    system_age,
    game_time,
    effect_scale_a,
    effect_scale_b,
    spin_frac,
    cam_fwd_dot_frac,
    cam_right_dot_frac,
    system_byte,
};

template<class Memory, class Adapter>
Outcome run(Memory &memory, Adapter &adapter) {
    const std::uint32_t chan = adapter.enter();
    if (adapter.is_out_of_range(chan)) {
        adapter.finish_252429();
        return Outcome::out_of_range;
    }
    const std::uint32_t raw_target = memory.load32(Access::jump_table_r, kJumpTableAddr + chan * 4u);
    const std::uint32_t target = adapter.canonicalize_target(raw_target);
    switch (target) {
    case 0x252119u: {
        const std::uint32_t p = adapter.particle_ptr();
        if (!adapter.test_reg(p)) { adapter.finish_252429(); return Outcome::particle_age; }
        const std::uint32_t v = memory.load32(Access::p_age_r, p + offsetof(ParticleDatum, age));
        adapter.set_xmm0(v);
        adapter.finish_at(0x252129u);
        return Outcome::particle_age;
    }
    case 0x25212au: {
        const std::uint32_t p = adapter.particle_ptr();
        if (!adapter.test_reg(p)) { adapter.finish_252429(); return Outcome::particle_random_0; }
        const std::uint32_t v = memory.load32(Access::p_rand0_r, p + offsetof(ParticleDatum, random_0));
        adapter.set_xmm0(v);
        adapter.finish_at(0x25213au);
        return Outcome::particle_random_0;
    }
    case 0x25213bu: {
        const std::uint32_t p = adapter.particle_ptr();
        if (!adapter.test_reg(p)) { adapter.finish_252429(); return Outcome::particle_u16_a; }
        const std::uint16_t raw = memory.load16(Access::p_u16_a_r, p + chan * 2u + 0x10u);
        const std::uint32_t scale = memory.load32(Access::recip65535_a_r, kRecip65535Addr);
        adapter.sse_u16_scaled(raw, scale);
        adapter.finish_at(0x252157u);
        return Outcome::particle_u16_a;
    }
    case 0x252158u: {
        const std::uint32_t p = adapter.particle_ptr();
        if (!adapter.test_reg(p)) { adapter.finish_252429(); return Outcome::particle_u16_b; }
        const std::uint16_t raw = memory.load16(Access::p_u16_b_r, p + chan * 2u + 0xfffffffcu);
        const std::uint32_t scale = memory.load32(Access::recip65535_b_r, kRecip65535Addr);
        adapter.sse_u16_scaled(raw, scale);
        adapter.finish_at(0x252174u);
        return Outcome::particle_u16_b;
    }
    case 0x252175u: {
        const std::uint32_t e = adapter.emitter_ptr();
        if (!adapter.test_reg(e)) { adapter.finish_252429(); return Outcome::emitter_age; }
        const std::uint32_t v = memory.load32(Access::e_age_r, e + offsetof(EmitterDatum, age));
        adapter.set_xmm0(v);
        adapter.finish_at(0x252185u);
        return Outcome::emitter_age;
    }
    case 0x252186u: {
        const std::uint32_t e = adapter.emitter_ptr();
        if (!adapter.test_reg(e)) { adapter.finish_252429(); return Outcome::emitter_channel; }
        const std::uint32_t v = memory.load32(Access::e_chan_r, e + chan * 4u + 0x14u);
        adapter.set_xmm0(v);
        adapter.finish_at(0x252197u);
        return Outcome::emitter_channel;
    }
    case 0x252198u: {
        const std::uint32_t s = adapter.system_ptr();
        if (!adapter.test_reg(s)) { adapter.finish_252429(); return Outcome::system_age; }
        const std::uint32_t v = memory.load32(Access::s_age_r, s + offsetof(ParticleSystemDatum, age));
        adapter.set_xmm0(v);
        adapter.finish_at(0x2521a8u);
        return Outcome::system_age;
    }
    case 0x2521a9u: {
        const std::uint32_t gt = memory.load32(Access::gt_ptr_r, kGameTimeGlobalsPtrAddr);
        const std::uint32_t ticks = memory.load32(Access::gt_ticks_r, gt + 0x8u);
        const std::uint32_t dt = memory.load32(Access::gt_dt_r, gt + 0x4u);
        adapter.sse_game_time(ticks, dt);
        adapter.finish_at(0x2521bbu);
        return Outcome::game_time;
    }
    case 0x2521bcu: {
        const std::uint32_t e = adapter.emitter_ptr();
        const std::uint32_t eh = memory.load32(Access::eff_h_a_r, e + offsetof(EmitterDatum, effect_handle));
        if (adapter.is_invalid_handle(eh)) {
            adapter.copy_xmm0_from_xmm1();
            adapter.finish_at(0x25220eu);
            return Outcome::effect_scale_a;
        }
        const std::uint32_t tbl = memory.load32(Access::eff_tbl_a_r, kEffectsTablePtrAddr);
        const std::uint32_t data = memory.load32(Access::eff_data_a_r, tbl + 0x44u);
        const std::uint32_t off = adapter.scale_effect_handle(eh);
        const std::uint32_t v = memory.load32(Access::eff_scale_a_r, data + off + 0x6cu);
        adapter.set_xmm0(v);
        adapter.finish_at(0x2521e1u);
        return Outcome::effect_scale_a;
    }
    case 0x2521e2u: {
        const std::uint32_t e = adapter.emitter_ptr();
        const std::uint32_t eh = memory.load32(Access::eff_h_b_r, e + offsetof(EmitterDatum, effect_handle));
        if (adapter.is_invalid_handle(eh)) {
            adapter.copy_xmm0_from_xmm1();
            adapter.finish_at(0x25220eu);
            return Outcome::effect_scale_b;
        }
        const std::uint32_t tbl = memory.load32(Access::eff_tbl_b_r, kEffectsTablePtrAddr);
        const std::uint32_t data = memory.load32(Access::eff_data_b_r, tbl + 0x44u);
        const std::uint32_t off = adapter.scale_effect_handle(eh);
        const std::uint32_t v = memory.load32(Access::eff_scale_b_r, data + off + 0x70u);
        adapter.set_xmm0(v);
        adapter.finish_at(0x252207u);
        return Outcome::effect_scale_b;
    }
    case 0x25220fu: {
        const std::uint32_t p = adapter.particle_ptr();
        if (!adapter.test_reg(p)) { adapter.finish_252429(); return Outcome::spin_frac; }
        const std::uint32_t sp = adapter.current_esp();
        const std::uint32_t f0 = memory.load32(Access::spin_f0_r, p + offsetof(ParticleDatum, spin_or_freq));
        adapter.set_xmm0(f0);
        memory.store32(Access::spin_spill_w, sp + 0x0u, f0);
        const std::uint32_t rel = memory.load32(Access::spin_reload_r, sp + 0x0u);
        adapter.sse_trunc_to_eax(rel);
        const std::uint32_t f1 = memory.load32(Access::spin_f1_r, p + offsetof(ParticleDatum, spin_or_freq));
        adapter.sse_frac_from_xmm2(f1);
        if (adapter.sse_is_negative_xmm0()) {
            const std::uint32_t one = memory.load32(Access::wrap_one_r, kOneFloatAddr);
            adapter.sse_add_xmm0(one);
            adapter.finish_at(0x252414u);
            return Outcome::spin_frac;
        }
        adapter.finish_252429();
        return Outcome::spin_frac;
    }
    case 0x25223cu: {
        const std::uint32_t p = adapter.particle_ptr();
        if (!adapter.test_reg(p)) { adapter.finish_252429(); return Outcome::cam_fwd_dot_frac; }
        if (!adapter.test_reg(adapter.system_ptr())) { adapter.finish_252429(); return Outcome::cam_fwd_dot_frac; }
        const std::uint32_t sp = adapter.current_esp();
        const std::uint32_t px = memory.load32(Access::cf_px_r, p + offsetof(ParticleDatum, pos_x));
        const std::uint32_t cx = memory.load32(Access::cf_cx_r, kCameraPosXAddr);
        memory.store32(Access::cf_dx_w, sp + 0x4u, adapter.sse_sub_to_xmm0(px, cx));
        const std::uint32_t py = memory.load32(Access::cf_py_r, p + offsetof(ParticleDatum, pos_y));
        const std::uint32_t cy = memory.load32(Access::cf_cy_r, kCameraPosYAddr);
        memory.store32(Access::cf_dy_w, sp + 0x8u, adapter.sse_sub_to_xmm0(py, cy));
        const std::uint32_t pz = memory.load32(Access::cf_pz_r, p + offsetof(ParticleDatum, pos_z));
        const std::uint32_t cz = memory.load32(Access::cf_cz_r, kCameraPosZAddr);
        const std::uint32_t dz = adapter.sse_sub_to_xmm0(pz, cz);
        adapter.set_ecx_delta(sp + 0x4u);
        memory.store32(Access::cf_dz_w, sp + 0xcu, dz);
        adapter.call_normalize(0x252289u, 0x25228eu);

        const std::uint32_t sp2 = adapter.current_esp();
        const std::uint32_t ndz = memory.load32(Access::cf_ndz_r, sp2 + 0xcu);
        const std::uint32_t fz = memory.load32(Access::cf_fz_r, kCameraFwdZAddr);
        const std::uint32_t ndy = memory.load32(Access::cf_ndy_r, sp2 + 0x8u);
        const std::uint32_t fy = memory.load32(Access::cf_fy_r, kCameraFwdYAddr);
        const std::uint32_t fx = memory.load32(Access::cf_fx_r, kCameraFwdXAddr);
        const std::uint32_t ndx = memory.load32(Access::cf_ndx_r, sp2 + 0x4u);
        const std::uint32_t freq = memory.load32(Access::cf_freq_r, adapter.particle_ptr() + offsetof(ParticleDatum, spin_or_freq));
        const std::uint32_t prod = adapter.sse_cam_fwd_dot(ndz, fz, ndy, fy, fx, ndx, freq);
        memory.store32(Access::cf_spill_w, sp2 + 0x0u, prod);
        const std::uint32_t rel = memory.load32(Access::cf_reload_r, sp2 + 0x0u);
        if (adapter.sse_frac_xmm1_and_is_neg(rel)) {
            const std::uint32_t one = memory.load32(Access::cf_one_r, kOneFloatAddr);
            adapter.sse_add_xmm0(one);
            adapter.finish_at(0x2522f5u);
            return Outcome::cam_fwd_dot_frac;
        }
        adapter.finish_252429();
        return Outcome::cam_fwd_dot_frac;
    }
    case 0x2522f6u: {
        const std::uint32_t p = adapter.particle_ptr();
        if (!adapter.test_reg(p)) { adapter.finish_252429(); return Outcome::cam_right_dot_frac; }
        if (!adapter.test_reg(adapter.system_ptr())) { adapter.finish_252429(); return Outcome::cam_right_dot_frac; }
        const std::uint32_t sp = adapter.current_esp();
        const std::uint32_t px = memory.load32(Access::cr_px_r, p + offsetof(ParticleDatum, pos_x));
        const std::uint32_t cx = memory.load32(Access::cr_cx_r, kCameraPosXAddr);
        const std::uint32_t dx = adapter.sse_sub_to_xmm0(px, cx);
        const std::uint32_t uy = memory.load32(Access::cr_uy_r, kCameraUpYAddr);
        const std::uint32_t fz = memory.load32(Access::cr_fz_r, kCameraFwdZAddr);
        const std::uint32_t fy = memory.load32(Access::cr_fy_r, kCameraFwdYAddr);
        adapter.sse_load_cross_setup(uy, fz, fy);
        memory.store32(Access::cr_dx_w, sp + 0x4u, dx);
        const std::uint32_t py = memory.load32(Access::cr_py_r, p + offsetof(ParticleDatum, pos_y));
        const std::uint32_t cy = memory.load32(Access::cr_cy_r, kCameraPosYAddr);
        memory.store32(Access::cr_dy_w, sp + 0x8u, adapter.sse_sub_to_xmm0(py, cy));
        const std::uint32_t pz = memory.load32(Access::cr_pz_r, p + offsetof(ParticleDatum, pos_z));
        const std::uint32_t cz = memory.load32(Access::cr_cz_r, kCameraPosZAddr);
        memory.store32(Access::cr_dz_w, sp + 0xcu, adapter.sse_sub_to_xmm0(pz, cz));
        const std::uint32_t uz = memory.load32(Access::cr_uz_r, kCameraUpZAddr);
        const std::uint32_t rx = adapter.sse_cross_x(uz);
        const std::uint32_t ux = memory.load32(Access::cr_ux_r, kCameraUpXAddr);
        adapter.sse_load_xmm5(ux);
        memory.store32(Access::cr_rx_w, sp + 0x10u, rx);
        const std::uint32_t fx = memory.load32(Access::cr_fx_r, kCameraFwdXAddr);
        const auto [ry, rz] = adapter.sse_cross_yz(fx);
        adapter.set_ecx_delta(sp + 0x4u);
        memory.store32(Access::cr_ry_w, sp + 0x14u, ry);
        memory.store32(Access::cr_rz_w, sp + 0x18u, rz);
        adapter.call_normalize(0x2523afu, 0x2523b4u);

        const std::uint32_t sp2 = adapter.current_esp();
        const std::uint32_t rz2 = memory.load32(Access::cr_rz_r, sp2 + 0x18u);
        const std::uint32_t ndz = memory.load32(Access::cr_ndz_r, sp2 + 0xcu);
        const std::uint32_t ry2 = memory.load32(Access::cr_ry_r, sp2 + 0x14u);
        const std::uint32_t ndy = memory.load32(Access::cr_ndy_r, sp2 + 0x8u);
        const std::uint32_t rx2 = memory.load32(Access::cr_rx_r, sp2 + 0x10u);
        const std::uint32_t ndx = memory.load32(Access::cr_ndx_r, sp2 + 0x4u);
        const std::uint32_t freq = memory.load32(Access::cr_freq_r, adapter.particle_ptr() + offsetof(ParticleDatum, spin_or_freq));
        const std::uint32_t prod = adapter.sse_cam_right_dot(rz2, ndz, ry2, ndy, rx2, ndx, freq);
        memory.store32(Access::cr_spill_w, sp2 + 0x0u, prod);
        const std::uint32_t rel = memory.load32(Access::cr_reload_r, sp2 + 0x0u);
        if (adapter.sse_frac_xmm1_and_is_neg(rel)) {
            const std::uint32_t one = memory.load32(Access::wrap_one_r, kOneFloatAddr);
            adapter.sse_add_xmm0(one);
            adapter.finish_at(0x252414u);
            return Outcome::cam_right_dot_frac;
        }
        adapter.finish_252429();
        return Outcome::cam_right_dot_frac;
    }
    case 0x252415u: {
        const std::uint32_t s = adapter.system_ptr();
        if (!adapter.test_reg(s)) { adapter.finish_252429(); return Outcome::system_byte; }
        const std::uint8_t b = memory.load8(Access::sys_byte_r, s + offsetof(ParticleSystemDatum, scale_byte));
        const std::uint32_t scale = memory.load32(Access::recip255_r, kRecip255Addr);
        adapter.sse_u8_scaled(b, scale);
        adapter.finish_252429();
        return Outcome::system_byte;
    }
    default:
        throw std::runtime_error("Required original solver dispatch target unavailable");
    }
}

} // namespace effect_particle_frame_evaluate_particle_property_input
} // namespace halo2::native_effect_particle_frame_evaluate_particle_property_input
