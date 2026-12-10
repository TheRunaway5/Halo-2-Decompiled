#pragma once
// Pure TU1.5 AI firing/sector trig lookup table generator (29BE40).
#include <cstddef>
#include <cstdint>

namespace halo2::native_final_startup_init_ai_direction_tables {

struct SectorDirectionEntryLayout {
    float scaled_cos_x;
    float scaled_sin_y;
    float cos_pitch;
    float sin_pitch_cos_yaw;
    float sin_pitch_sin_yaw;
    float unit_flag;
    float zero_pad;
};
static_assert(sizeof(SectorDirectionEntryLayout) == 0x1cu);

struct RingDirectionEntryLayout {
    float dir_a_x;
    float dir_a_y;
    float dir_a_z;
    float dir_b_x;
    float dir_b_y;
    float dir_b_z;
    float weight;
    float pad_1c[7];
};
static_assert(sizeof(RingDirectionEntryLayout) == 0x38u);

inline constexpr std::uint32_t const_one_addr = 0x46a0d0u;
inline constexpr std::uint32_t const_scale_addr = 0x46a22cu;
inline constexpr std::uint32_t pitch_base_addr = 0x56e080u;
inline constexpr std::uint32_t ring_pitch_table_addr = 0x56e084u;
inline constexpr std::uint32_t sector_yaw_table_addr = 0x456a0cu;
inline constexpr std::uint32_t sector_pitch_scale_addr = 0x4569e4u;
inline constexpr std::uint32_t sector_radius_table_addr = 0x4569c0u;
inline constexpr std::uint32_t sector_out_base_addr = 0x5111dcu;
inline constexpr std::uint32_t ring_radius_table_addr = 0x456a54u;
inline constexpr std::uint32_t ring_yaw_table_addr = 0x456a34u;
inline constexpr std::uint32_t ring_unit_out_base_addr = 0x511180u;
inline constexpr std::uint32_t ring_dir_out_base_addr = 0x510fc4u;
inline constexpr std::uint32_t frame_bytes = 8u;
inline constexpr std::uint32_t sector_count = 9u;
inline constexpr std::uint32_t ring_count = 2u;
inline constexpr std::uint32_t ring_steps = 8u;

enum class Access : unsigned {
    one_const_read,
    sec_yaw_sin_read,
    sec_one_write,
    sec_zero_write,
    sec_yaw_cos_read,
    sec_pitch_base_read,
    sec_pitch_mul_read,
    sec_sin_pitch_spill_write,
    sec_rad1_read,
    sec_scale1_read,
    sec_x_write,
    sec_rad2_read,
    sec_scale2_read,
    sec_y_write,
    sec_z_write,
    sec_sin_pitch_reload1,
    sec_w3_write,
    sec_sin_pitch_reload2,
    sec_w4_write,
    ring_scale_read,
    ring_pitch_sin_read,
    ring_radius_read,
    ring_sin_spill_write,
    ring_pitch_cos_read,
    ring_sin_xmm0_read,
    ring_cos_spill_write,
    ring_cos_xmm3_read,
    step_yaw_cos_read,
    step_scale_write,
    step_unit_z_write,
    step_dir_z_write,
    step_unit_x_write,
    step_yaw_sin_read,
    step_unit_y_write,
    step_unit_x_xmm5_read,
    step_dir_ax_write,
    step_unit_y_xmm5_read,
    step_dir_ay_write,
    step_dir_az_write,
    step_unit_x_xmm5_read2,
    step_dir_bx_write,
    step_unit_y_xmm5_read2,
    step_dir_by_write,
    step_dir_az_overwrite,
};

struct Runtime {
    template<class Mem>
    static void run(Mem &mem) {
        const auto one_bits = mem.template read<4>(Access::one_const_read, const_one_addr);
        mem.init_sector_loop(one_bits);
        do {
            const auto off_before = mem.current_ecx();
            const auto out_before = mem.current_eax();
            const auto yaw_s = mem.template read<4>(Access::sec_yaw_sin_read, sector_yaw_table_addr + off_before);
            mem.fp_push_f32(yaw_s);
            mem.template write<4>(Access::sec_one_write, out_before - 4u, mem.xmm_bits(0));
            mem.fp_sin_st0();
            mem.template write<4>(Access::sec_zero_write, out_before, mem.xmm_bits(2));
            const auto off_after = mem.advance_sector_regs();
            const auto out_after = mem.current_eax();
            const auto yaw_c = mem.template read<4>(Access::sec_yaw_cos_read, 0x456a08u + off_after);
            mem.fp_push_f32(yaw_c);
            mem.fp_cos_st0();
            const auto pbase = mem.template read<4>(Access::sec_pitch_base_read, pitch_base_addr);
            mem.fp_push_f32(pbase);
            const auto pmul = mem.template read<4>(Access::sec_pitch_mul_read, sector_pitch_scale_addr + off_after);
            mem.fp_mul_st0_f32(pmul);
            mem.fp_dup_st0_and_sin();
            const auto sp_bits = mem.fp_spill_pop();
            mem.template write<4>(Access::sec_sin_pitch_spill_write, mem.esp_off(0u), sp_bits);
            mem.fp_push_st(1);
            const auto rad1 = mem.template read<4>(Access::sec_rad1_read, sector_radius_table_addr + off_after);
            mem.fp_mul_st0_f32(rad1);
            const auto sc1 = mem.template read<4>(Access::sec_scale1_read, const_scale_addr);
            mem.fp_mul_st0_f32(sc1);
            mem.template write<4>(Access::sec_x_write, out_after - 0x18u, mem.fp_spill_pop());
            mem.fp_push_st(2);
            const auto rad2 = mem.template read<4>(Access::sec_rad2_read, sector_radius_table_addr + off_after);
            mem.fp_mul_st0_f32(rad2);
            const auto sc2 = mem.template read<4>(Access::sec_scale2_read, const_scale_addr);
            mem.fp_mul_st0_f32(sc2);
            mem.template write<4>(Access::sec_y_write, out_after - 0x14u, mem.fp_spill_pop());
            mem.fp_cos_st0();
            mem.template write<4>(Access::sec_z_write, out_after - 0x10u, mem.fp_spill_pop());
            const auto sp1 = mem.template read<4>(Access::sec_sin_pitch_reload1, mem.esp_off(0u));
            mem.fp_push_f32_mul_st1(sp1);
            mem.template write<4>(Access::sec_w3_write, out_after - 0xcu, mem.fp_spill_pop());
            mem.fp_drop();
            const auto sp2 = mem.template read<4>(Access::sec_sin_pitch_reload2, mem.esp_off(0u));
            mem.fp_push_f32_mul_st1(sp2);
            mem.template write<4>(Access::sec_w4_write, out_after - 8u, mem.fp_spill_pop());
            mem.fp_drop();
        } while (mem.loop_not_done());

        const auto scale_bits = mem.template read<4>(Access::ring_scale_read, const_scale_addr);
        mem.init_ring_outer_loop(scale_bits);
        do {
            const auto ring_off = mem.current_esi();
            const auto rp_s = mem.template read<4>(Access::ring_pitch_sin_read, ring_pitch_table_addr + ring_off);
            mem.fp_push_f32(rp_s);
            const auto rad = mem.template read<4>(Access::ring_radius_read, ring_radius_table_addr + ring_off);
            mem.set_xmm1(rad);
            mem.fp_sin_st0();
            mem.init_ring_inner_regs();
            mem.template write<4>(Access::ring_sin_spill_write, mem.esp_off(0x10u), mem.fp_spill_pop());
            const auto rp_c = mem.template read<4>(Access::ring_pitch_cos_read, ring_pitch_table_addr + ring_off);
            mem.fp_push_f32(rp_c);
            const auto rsin = mem.template read<4>(Access::ring_sin_xmm0_read, mem.esp_off(0x10u));
            mem.set_xmm0(rsin);
            mem.fp_cos_st0();
            mem.template write<4>(Access::ring_cos_spill_write, mem.esp_off(0x14u), mem.fp_spill_pop());
            const auto rcos = mem.template read<4>(Access::ring_cos_xmm3_read, mem.esp_off(0x14u));
            mem.set_xmm3(rcos);
            do {
                const auto yaw_ptr = mem.current_edx();
                const auto u_ptr = mem.current_eax();
                const auto d_ptr = mem.current_ecx();
                const auto y_c = mem.template read<4>(Access::step_yaw_cos_read, yaw_ptr);
                mem.fp_push_f32(y_c);
                mem.template write<4>(Access::step_scale_write, d_ptr - 0xcu, mem.xmm_bits(4));
                mem.fp_cos_st0();
                mem.template write<4>(Access::step_unit_z_write, u_ptr - 8u, mem.xmm_bits(2));
                const auto w_z = mem.mul_xmm2_xmm1();
                mem.template write<4>(Access::step_dir_z_write, d_ptr - 8u, w_z);
                mem.advance_ring_inner_regs();
                const auto u_after = mem.current_eax();
                const auto d_after = mem.current_ecx();
                const auto y_after = mem.current_edx();
                mem.template write<4>(Access::step_unit_x_write, u_after - 0x10u, mem.fp_spill_pop());
                const auto y_s = mem.template read<4>(Access::step_yaw_sin_read, y_after - 4u);
                mem.fp_push_f32(y_s);
                mem.fp_sin_st0();
                mem.template write<4>(Access::step_unit_y_write, u_after - 0xcu, mem.fp_spill_pop());
                const auto ux1 = mem.template read<4>(Access::step_unit_x_xmm5_read, u_after - 0x10u);
                mem.template write<4>(Access::step_dir_ax_write, d_after - 0x3cu, mem.mul_f32_xmm1(ux1));
                const auto uy1 = mem.template read<4>(Access::step_unit_y_xmm5_read, u_after - 0xcu);
                mem.template write<4>(Access::step_dir_ay_write, d_after - 0x38u, mem.mul_f32_xmm1(uy1));
                mem.template write<4>(Access::step_dir_az_write, d_after - 0x34u, mem.mul_xmm2_xmm0());
                const auto ux2 = mem.template read<4>(Access::step_unit_x_xmm5_read2, u_after - 0x10u);
                mem.template write<4>(Access::step_dir_bx_write, d_after - 0x30u, mem.mul_f32_xmm0(ux2));
                const auto uy2 = mem.template read<4>(Access::step_unit_y_xmm5_read2, u_after - 0xcu);
                mem.template write<4>(Access::step_dir_by_write, d_after - 0x2cu, mem.mul_f32_xmm0(uy2));
                mem.template write<4>(Access::step_dir_az_overwrite, d_after - 0x34u, mem.xmm_bits(3));
            } while (mem.loop_not_done());
        } while (mem.advance_ring_outer_regs());
        mem.epilogue_and_return();
    }
};

} // namespace halo2::native_final_startup_init_ai_direction_tables
