#pragma once
// Pure native domain logic for building a 3x3 rotation matrix from roll/pitch/yaw angles (1458A0).
#include <cstddef>
#include <cstdint>

namespace halo2::native_effect_particle_frame_euler_angles_to_rotation_matrix {

inline constexpr std::uint32_t kFrameSize = 0xcu;

struct RotationMatrix3x3 {
    std::uint32_t m00;
    std::uint32_t m01;
    std::uint32_t m02;
    std::uint32_t m10;
    std::uint32_t m11;
    std::uint32_t m12;
    std::uint32_t m20;
    std::uint32_t m21;
    std::uint32_t m22;
};
static_assert(offsetof(RotationMatrix3x3, m00) == 0x0u);
static_assert(offsetof(RotationMatrix3x3, m02) == 0x8u);
static_assert(offsetof(RotationMatrix3x3, m10) == 0xcu);
static_assert(offsetof(RotationMatrix3x3, m22) == 0x20u);
static_assert(sizeof(RotationMatrix3x3) == 0x24u);

namespace effect_particle_frame_euler_angles_to_rotation_matrix {

enum class Access : unsigned {
    yaw_for_cos_r,
    cos_yaw_w,
    yaw_for_sin_r,
    cos_yaw_sse_r,
    sin_yaw_w,
    pitch_for_cos_r,
    sin_yaw_sse_r,
    cos_pitch_w,
    pitch_for_sin_r,
    sin_pitch_w,
    roll_for_cos_r,
    cos_roll_w,
    roll_for_sin_r,
    cos_roll_sse_r,
    sin_roll_w,
    sin_roll_sse_r,
    cos_roll_fp_r,
    cos_pitch_fp_r,
    sin_pitch_sse_r,
    out_m00_w,
    sin_roll_fp_r,
    cos_pitch_fp2_r,
    crsy_spill_w,
    out_m01_w,
    out_m10_w,
    cos_pitch_sse_r,
    out_m11_w,
    cos_yaw_sse2_r,
    crsy_reload_r,
    out_m02_w,
    out_m12_w,
    out_m20_w,
    out_m21_w,
    out_m22_w,
};

enum class Outcome : unsigned {
    computed,
};

template<class Memory, class Adapter>
Outcome run(Memory &memory, Adapter &adapter) {
    const std::uint32_t sp = adapter.enter();
    const std::uint32_t out = adapter.out_matrix_ptr();

    const std::uint32_t yaw0 = memory.load32(Access::yaw_for_cos_r, sp + 0x18u);
    const std::uint32_t cy_bits = adapter.fp_cos(0x1458a3u, yaw0);
    memory.store32(Access::cos_yaw_w, sp + 0x0u, cy_bits);
    adapter.fp_pop();

    const std::uint32_t yaw1 = memory.load32(Access::yaw_for_sin_r, sp + 0x18u);
    adapter.fp_push(0x1458acu, yaw1);
    const std::uint32_t cy_sse = memory.load32(Access::cos_yaw_sse_r, sp + 0x0u);
    const std::uint32_t sy_bits = adapter.sse_load_xmm4_and_fp_sin(cy_sse);
    memory.store32(Access::sin_yaw_w, sp + 0x4u, sy_bits);
    adapter.fp_pop();

    const std::uint32_t pitch0 = memory.load32(Access::pitch_for_cos_r, sp + 0x14u);
    adapter.fp_push(0x1458bbu, pitch0);
    const std::uint32_t sy_sse = memory.load32(Access::sin_yaw_sse_r, sp + 0x4u);
    const std::uint32_t cp_bits = adapter.sse_load_xmm6_and_fp_cos(sy_sse);
    memory.store32(Access::cos_pitch_w, sp + 0x18u, cp_bits);
    adapter.fp_pop();

    const std::uint32_t pitch1 = memory.load32(Access::pitch_for_sin_r, sp + 0x14u);
    const std::uint32_t sp_bits = adapter.fp_sin(0x1458cbu, pitch1);
    memory.store32(Access::sin_pitch_w, sp + 0x8u, sp_bits);
    adapter.fp_pop();

    const std::uint32_t roll0 = memory.load32(Access::roll_for_cos_r, sp + 0x10u);
    const std::uint32_t cr_bits = adapter.fp_cos(0x1458d5u, roll0);
    memory.store32(Access::cos_roll_w, sp + 0x14u, cr_bits);
    adapter.fp_pop();

    const std::uint32_t roll1 = memory.load32(Access::roll_for_sin_r, sp + 0x10u);
    adapter.fp_push(0x1458dfu, roll1);
    const std::uint32_t cr_sse = memory.load32(Access::cos_roll_sse_r, sp + 0x14u);
    const std::uint32_t sr_bits = adapter.sse_load_xmm3_and_fp_sin_premul(cr_sse);
    memory.store32(Access::sin_roll_w, sp + 0x10u, sr_bits);
    adapter.fp_pop();

    const std::uint32_t sr_sse = memory.load32(Access::sin_roll_sse_r, sp + 0x10u);
    adapter.sse_load_xmm2(sr_sse);
    const std::uint32_t cr_fp = memory.load32(Access::cos_roll_fp_r, sp + 0x14u);
    adapter.fp_push(0x145900u, cr_fp);
    const std::uint32_t cp_fp = memory.load32(Access::cos_pitch_fp_r, sp + 0x18u);
    adapter.fp_mul_and_sse_step1(cp_fp);
    const std::uint32_t sp_sse = memory.load32(Access::sin_pitch_sse_r, sp + 0x8u);
    const std::uint32_t m00 = adapter.sse_load_xmm3_and_spill(sp_sse);
    memory.store32(Access::out_m00_w, out + offsetof(RotationMatrix3x3, m00), m00);
    adapter.fp_pop();

    const std::uint32_t sr_fp = memory.load32(Access::sin_roll_fp_r, sp + 0x10u);
    adapter.fp_push_and_copy_xmm5(sr_fp);
    const std::uint32_t cp_fp2 = memory.load32(Access::cos_pitch_fp2_r, sp + 0x18u);
    const std::uint32_t crsy_spill = adapter.fp_mul_and_get_xmm4(cp_fp2);
    memory.store32(Access::crsy_spill_w, sp + 0x4u, crsy_spill);
    const std::uint32_t m01 = adapter.sse_step2_and_spill();
    memory.store32(Access::out_m01_w, out + offsetof(RotationMatrix3x3, m01), m01);
    adapter.fp_pop();

    const std::uint32_t m10 = adapter.sse_compute_m10();
    memory.store32(Access::out_m10_w, out + offsetof(RotationMatrix3x3, m10), m10);
    const std::uint32_t m11 = adapter.sse_compute_m11_pre();
    const std::uint32_t cp_sse = memory.load32(Access::cos_pitch_sse_r, sp + 0x18u);
    adapter.sse_load_xmm5(cp_sse);
    memory.store32(Access::out_m11_w, out + offsetof(RotationMatrix3x3, m11), m11);
    adapter.sse_copy_xmm7_from_xmm5();
    const std::uint32_t cy_sse2 = memory.load32(Access::cos_yaw_sse2_r, sp + 0x0u);
    adapter.sse_step3(cy_sse2);
    const std::uint32_t crsy_reloaded = memory.load32(Access::crsy_reload_r, sp + 0x4u);
    adapter.sse_finish_rows(crsy_reloaded);

    memory.store32(Access::out_m02_w, out + offsetof(RotationMatrix3x3, m02), adapter.reg_xmm_bits(3));
    memory.store32(Access::out_m12_w, out + offsetof(RotationMatrix3x3, m12), adapter.reg_xmm_bits(7));
    memory.store32(Access::out_m20_w, out + offsetof(RotationMatrix3x3, m20), adapter.reg_xmm_bits(2));
    memory.store32(Access::out_m21_w, out + offsetof(RotationMatrix3x3, m21), adapter.reg_xmm_bits(4));
    memory.store32(Access::out_m22_w, out + offsetof(RotationMatrix3x3, m22), adapter.reg_xmm_bits(5));

    adapter.finish();
    return Outcome::computed;
}

} // namespace effect_particle_frame_euler_angles_to_rotation_matrix
} // namespace halo2::native_effect_particle_frame_euler_angles_to_rotation_matrix
