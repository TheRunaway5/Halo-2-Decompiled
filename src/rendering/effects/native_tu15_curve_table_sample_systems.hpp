#pragma once
// Native TU1.5 curve lookup-table sampler (17F8A0).
// Pure systems logic: clamps input t (xmm0) to [0, 1], returns immediately for
// curve 0, otherwise scales by 1023.0, computes fractional remainder via 37DC0A
// (__CIfmod) and integer index via FISTP, linearly interpolates adjacent bytes
// in the 1024-byte curve table at 0x4782A8 + (curve_id << 10), and clamps the
// resulting sample to [0, 1].
#include <cstddef>
#include <cstdint>

namespace halo2::native_curve_table_sample {

inline constexpr std::uint32_t one_const_addr = 0x46a0d0u;
inline constexpr std::uint32_t lut_max_index_f32_addr = 0x46a43cu;
inline constexpr std::uint32_t lut_table_base = 0x4782a8u;
inline constexpr std::uint32_t fmod_divisor_f64_addr = 0x46a1d0u;
inline constexpr std::uint32_t half_const_addr = 0x46a178u;
inline constexpr std::uint32_t inv_255_const_addr = 0x46a0c4u;

inline constexpr std::uint32_t frame_size = 0x0cu;
inline constexpr std::uint32_t lut_shift = 0x0au;
inline constexpr std::uint32_t lut_last_index = 0x3ffu;

enum class Access : unsigned {
    clamp_one_load,
    lut_scale_load,
    scaled_spill_store,
    scaled_fld_load,
    scaled_reload_sub,
    half_const_load,
    frac_spill_store,
    floored_spill_store,
    floored_fld_load,
    idx_spill_store,
    idx_load,
    one_const_load,
    last_byte_load,
    last_inv255_load,
    interp_inv255_load,
    frac_reload,
    interp_byte0_load,
    interp_byte1_load,
    count,
};

template<class Memory, class Frame>
void sample_curve_table(Memory &memory, Frame &frame) {
    using enum Access;
    frame.open_frame_and_compare_zero();
    if (frame.input_below_zero()) {
        frame.clamp_input_to_xmm1();
    } else {
        (void)memory.load32(clamp_one_load, one_const_addr);
        if (frame.input_above_one()) {
            frame.clamp_input_to_xmm1();
        }
    }

    if (frame.is_identity_curve()) {
        frame.finish_early();
        return;
    }

    const std::uint32_t scaled_bits = frame.scale_input(memory.load32(lut_scale_load, lut_max_index_f32_addr));
    const std::uint32_t table_shift = frame.save_esi_and_sextend_curve();
    memory.store32(scaled_spill_store, frame.local(0x04u), scaled_bits);
    frame.shift_table_offset(table_shift);
    frame.x87_push_f32(memory.load32(scaled_fld_load, frame.local(0x04u)));
    const std::uint32_t table_base = frame.add_table_base();
    frame.x87_push_f64_and_call_fmod(fmod_divisor_f64_addr);

    (void)memory.load32(scaled_reload_sub, frame.local(0x04u));
    const std::uint32_t floored_bits = frame.sub_half(memory.load32(half_const_load, half_const_addr));
    memory.store32(frac_spill_store, frame.local(0x0cu), frame.x87_spill_f32_pop());
    memory.store32(floored_spill_store, frame.local(0x04u), floored_bits);
    frame.x87_push_f32(memory.load32(floored_fld_load, frame.local(0x04u)));
    memory.store32(idx_spill_store, frame.local(0x08u), frame.x87_spill_i32_pop());

    const std::uint32_t idx_val = memory.load32(idx_load, frame.local(0x08u));
    frame.compare_last_index(idx_val);
    (void)memory.load32(one_const_load, one_const_addr);
    if (frame.is_last_index()) {
        const std::uint32_t byte_val = memory.load8(last_byte_load, table_base + lut_last_index);
        frame.convert_and_scale_last(byte_val, memory.load32(last_inv255_load, inv_255_const_addr));
    } else {
        (void)memory.load32(interp_inv255_load, inv_255_const_addr);
        (void)memory.load32(frac_reload, frame.local(0x0cu));
        const std::uint32_t idx_sext = frame.sextend_index_ecx(idx_val);
        const std::uint32_t b0 = memory.load8(interp_byte0_load, idx_sext + table_base);
        const std::uint32_t entry_ptr = frame.set_entry_ptr(idx_sext + table_base);
        const std::uint32_t b1 = memory.load8(interp_byte1_load, entry_ptr + 1u);
        frame.blend_adjacent_samples(b0, b1);
    }

    frame.clamp_and_finish();
}

} // namespace halo2::native_curve_table_sample
