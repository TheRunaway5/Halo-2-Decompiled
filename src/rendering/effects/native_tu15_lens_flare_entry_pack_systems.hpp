#pragma once
// Native TU1.5 lens flare render entry packer (2E210).
// Pure logic: writes the lens flare tag datum, world position, quantized
// direction bytes (via (d + 1) * 127.5 clamped to [0, 255] + 32CC0C), and
// either direct packed color + quantized alpha (when tag+0x28 bit 6 is set) or
// quantized intensity + 134A50-packed color.
#include <cstddef>
#include <cstdint>

namespace halo2::native_lens_flare_entry_pack {

inline constexpr std::uint32_t tag_instances_global = 0x4f0414u;
inline constexpr std::uint32_t float_one_global = 0x46a0d0u;
inline constexpr std::uint32_t float_127_5_global = 0x46a270u;
inline constexpr std::uint32_t float_255_global = 0x46a148u;
inline constexpr std::uint32_t float_255_scale_global = 0x46a26cu;
inline constexpr std::uint32_t datum_index_mask = 0xffffu;
inline constexpr std::uint32_t tag_entry_shift = 4u;
inline constexpr std::uint8_t prepacked_color_flag_mask = 0x40u;
inline constexpr std::uint32_t ret_pop_bytes = 16u;

struct TagInstance {
    std::uint8_t reserved[0x8];
    std::uint32_t definition_ptr;
};
static_assert(offsetof(TagInstance, definition_ptr) == 0x8u);

struct LensFlareTagDef {
    std::uint8_t reserved[0x28];
    std::uint8_t flags;
};
static_assert(offsetof(LensFlareTagDef, flags) == 0x28u);

struct LensFlareEntry {
    std::uint32_t tag_datum;
    std::uint32_t pos_x;
    std::uint32_t pos_y;
    std::uint32_t pos_z;
    std::uint8_t dir_x;
    std::uint8_t dir_y;
    std::uint8_t dir_z;
    std::uint8_t scale_byte;
    std::uint32_t packed_color;
};
static_assert(offsetof(LensFlareEntry, tag_datum) == 0x0u);
static_assert(offsetof(LensFlareEntry, pos_x) == 0x4u);
static_assert(offsetof(LensFlareEntry, dir_x) == 0x10u);
static_assert(offsetof(LensFlareEntry, scale_byte) == 0x13u);
static_assert(offsetof(LensFlareEntry, packed_color) == 0x14u);

namespace lens_flare_entry_pack {

enum class Access : unsigned {
    tag_instances_read,
    tag_def_ptr_read,
    out_tag_datum_write,
    pos_x_read,
    out_pos_x_write,
    pos_y_read,
    out_pos_y_write,
    pos_z_read,
    out_pos_z_write,
    dir_x_read,
    dx_one_read,
    dx_scale_read,
    dx_clamp_zero_write,
    dx_max_read,
    dx_clamp_max_write,
    dx_clamp_val_write,
    dx_x87_read,
    out_dir_x_write,
    dir_y_read,
    dy_one_read,
    dy_scale_read,
    dy_clamp_zero_write,
    dy_max_read,
    dy_clamp_max_write,
    dy_clamp_val_write,
    dy_x87_read,
    out_dir_y_write,
    dir_z_read,
    dz_one_read,
    dz_scale_read,
    dz_clamp_zero_write,
    dz_max_read,
    dz_clamp_max_write,
    dz_clamp_val_write,
    dz_x87_read,
    out_dir_z_write,
    tag_flags_read,
    prepack_alpha_read,
    prepack_scale_read,
    prepack_clamp_zero_write,
    prepack_max_read,
    prepack_clamp_max_write,
    prepack_clamp_val_write,
    prepack_x87_read,
    prepack_color_arg_read,
    out_prepack_scale_write,
    out_prepack_color_write,
    pack_intensity_read,
    pack_scale_read,
    pack_clamp_zero_write,
    pack_max_read,
    pack_clamp_max_write,
    pack_clamp_val_write,
    pack_x87_read,
    pack_rgb_ptr_read,
    out_pack_scale_write,
    pack_alpha_arg_read,
    out_pack_color_write,
};

enum class Outcome : unsigned {
    prepacked_color_path,
    packed_float_color_path,
};

template<class Memory, class Frame>
void quantize_dir_component(Memory &memory, Frame &frame, std::uint32_t dir_ptr, std::uint32_t comp_off,
                            Access a_dir, Access a_one, Access a_scale, Access a_cz, Access a_max,
                            Access a_cm, Access a_cv, Access a_x87, std::uint32_t ftol_site, std::uint32_t ftol_ret) {
    const std::uint32_t d_bits = memory.load32(a_dir, dir_ptr + comp_off);
    frame.set_xmm0(d_bits);
    const std::uint32_t one_bits = memory.load32(a_one, float_one_global);
    frame.add_xmm0(one_bits);
    const std::uint32_t scale_bits = memory.load32(a_scale, float_127_5_global);
    frame.mul_xmm0(scale_bits);
    if (frame.is_xmm0_lt_xmm1()) {
        memory.store32(a_cz, frame.esp_off(0x4u), frame.xmm1_bits());
    } else {
        const std::uint32_t max_bits = memory.load32(a_max, float_255_global);
        frame.set_xmm1_and_cmp_xmm0(max_bits);
        memory.store32(a_cm, frame.esp_off(0x4u), max_bits);
        if (frame.was_le_or_nan()) {
            memory.store32(a_cv, frame.esp_off(0x4u), frame.xmm0_bits());
        }
    }
    const std::uint32_t spill = memory.load32(a_x87, frame.esp_off(0x4u));
    frame.x87_push_and_ftol(spill, ftol_site, ftol_ret);
}

template<class Memory, class Frame>
Outcome run(Memory &memory, Frame &frame) {
    using enum Access;
    const std::uint32_t tag_datum = frame.tag_datum();
    const std::uint32_t pos_ptr = frame.pos_ptr();
    const std::uint32_t dir_ptr = frame.dir_ptr();
    const std::uint32_t out_ptr = frame.out_ptr();

    const std::uint32_t tag_off = frame.prologue_tag_offset(tag_datum);
    const std::uint32_t tag_base = memory.load32(tag_instances_read, tag_instances_global);
    const std::uint32_t tag_def = memory.load32(tag_def_ptr_read, tag_base + tag_off + offsetof(TagInstance, definition_ptr));
    memory.store32(out_tag_datum_write, out_ptr + offsetof(LensFlareEntry, tag_datum), tag_datum);

    const std::uint32_t px = memory.load32(pos_x_read, pos_ptr + 0x0u);
    frame.set_out_pos_ptr(out_ptr + offsetof(LensFlareEntry, pos_x));
    memory.store32(out_pos_x_write, out_ptr + offsetof(LensFlareEntry, pos_x), px);
    const std::uint32_t py = memory.load32(pos_y_read, pos_ptr + 0x4u);
    memory.store32(out_pos_y_write, out_ptr + offsetof(LensFlareEntry, pos_y), py);
    const std::uint32_t pz = memory.load32(pos_z_read, pos_ptr + 0x8u);
    memory.store32(out_pos_z_write, out_ptr + offsetof(LensFlareEntry, pos_z), pz);

    quantize_dir_component(memory, frame, dir_ptr, 0x0u, dir_x_read, dx_one_read, dx_scale_read,
                           dx_clamp_zero_write, dx_max_read, dx_clamp_max_write, dx_clamp_val_write,
                           dx_x87_read, 0x2e27du, 0x2e282u);
    memory.store8(out_dir_x_write, out_ptr + offsetof(LensFlareEntry, dir_x), frame.al_byte());

    quantize_dir_component(memory, frame, dir_ptr, 0x4u, dir_y_read, dy_one_read, dy_scale_read,
                           dy_clamp_zero_write, dy_max_read, dy_clamp_max_write, dy_clamp_val_write,
                           dy_x87_read, 0x2e2c7u, 0x2e2ccu);
    memory.store8(out_dir_y_write, out_ptr + offsetof(LensFlareEntry, dir_y), frame.al_byte());

    quantize_dir_component(memory, frame, dir_ptr, 0x8u, dir_z_read, dz_one_read, dz_scale_read,
                           dz_clamp_zero_write, dz_max_read, dz_clamp_max_write, dz_clamp_val_write,
                           dz_x87_read, 0x2e311u, 0x2e316u);
    memory.store8(out_dir_z_write, out_ptr + offsetof(LensFlareEntry, dir_z), frame.al_byte());

    const std::uint8_t flags_byte = memory.load8(tag_flags_read, tag_def + offsetof(LensFlareTagDef, flags));
    const bool prepacked = frame.test_prepacked_and_pop_ebx(flags_byte);
    if (prepacked) {
        const std::uint32_t a_bits = memory.load32(prepack_alpha_read, frame.esp_off(0xcu));
        frame.set_xmm0(a_bits);
        const std::uint32_t sc_bits = memory.load32(prepack_scale_read, float_255_scale_global);
        frame.mul_xmm0(sc_bits);
        if (frame.is_xmm0_lt_xmm1()) {
            memory.store32(prepack_clamp_zero_write, frame.esp_off(0xcu), frame.xmm1_bits());
        } else {
            const std::uint32_t max_bits = memory.load32(prepack_max_read, float_255_global);
            frame.set_xmm1_and_cmp_xmm0(max_bits);
            memory.store32(prepack_clamp_max_write, frame.esp_off(0xcu), max_bits);
            if (frame.was_le_or_nan()) {
                memory.store32(prepack_clamp_val_write, frame.esp_off(0xcu), frame.xmm0_bits());
            }
        }
        const std::uint32_t spill = memory.load32(prepack_x87_read, frame.esp_off(0xcu));
        frame.x87_push_and_ftol_no_zero(spill, 0x2e35bu, 0x2e360u);
        const std::uint32_t col = memory.load32(prepack_color_arg_read, frame.esp_off(0x14u));
        memory.store8(out_prepack_scale_write, out_ptr + offsetof(LensFlareEntry, scale_byte), frame.al_byte());
        memory.store32(out_prepack_color_write, out_ptr + offsetof(LensFlareEntry, packed_color), col);
        frame.finish(0x2e36au, 0x2e36bu);
        return Outcome::prepacked_color_path;
    }

    const std::uint32_t inten_bits = memory.load32(pack_intensity_read, frame.esp_off(0x10u));
    frame.set_xmm0(inten_bits);
    const std::uint32_t sc_bits = memory.load32(pack_scale_read, float_255_scale_global);
    frame.mul_xmm0(sc_bits);
    if (frame.is_xmm0_lt_xmm1()) {
        memory.store32(pack_clamp_zero_write, frame.esp_off(0x14u), frame.xmm1_bits());
    } else {
        const std::uint32_t max_bits = memory.load32(pack_max_read, float_255_global);
        frame.set_xmm1_and_cmp_xmm0(max_bits);
        memory.store32(pack_clamp_max_write, frame.esp_off(0x14u), max_bits);
        if (frame.was_le_or_nan()) {
            memory.store32(pack_clamp_val_write, frame.esp_off(0x14u), frame.xmm0_bits());
        }
    }
    const std::uint32_t spill = memory.load32(pack_x87_read, frame.esp_off(0x14u));
    frame.x87_push_and_ftol_no_zero(spill, 0x2e3a6u, 0x2e3abu);
    const std::uint32_t rgb_ptr = memory.load32(pack_rgb_ptr_read, frame.esp_off(0x8u));
    memory.store8(out_pack_scale_write, out_ptr + offsetof(LensFlareEntry, scale_byte), frame.al_byte());
    const std::uint32_t alpha_arg = memory.load32(pack_alpha_arg_read, frame.esp_off(0xcu));
    const std::uint32_t packed = frame.call_pack_argb(rgb_ptr, alpha_arg);
    memory.store32(out_pack_color_write, out_ptr + offsetof(LensFlareEntry, packed_color), packed);
    frame.finish(0x2e3c3u, 0x2e3c4u);
    return Outcome::packed_float_color_path;
}

} // namespace lens_flare_entry_pack
} // namespace halo2::native_lens_flare_entry_pack
