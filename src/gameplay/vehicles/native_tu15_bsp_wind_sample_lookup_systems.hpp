#pragma once
// Pure game logic for BSP wind sample vector lookup, 83050.
// Loads the default vec3 from [0x474C94], checks the active BSP tag at
// [[0x4ECC1C]+0x16C], validates the signed 16-bit cluster index against the
// tag block count, and stores the resolved (or default) vec3 to [EAX].
#include <cstddef>
#include <cstdint>

namespace halo2::native_bsp_wind_sample_lookup {

inline constexpr std::uint32_t bsp_globals_ptr_global = 0x4ecc1cu;
inline constexpr std::uint32_t default_vec3_ptr_global = 0x474c94u;
inline constexpr std::uint32_t tag_instances_global = 0x4f0414u;
inline constexpr std::uint32_t invalid_datum = 0xffffffffu;
inline constexpr std::uint32_t handle_index_mask = 0xffffu;
inline constexpr std::uint32_t ret_pop_bytes = 4u;

struct BspGlobals {
    std::uint8_t reserved_00[0x16c];
    std::uint32_t wind_tag_datum;
};
static_assert(offsetof(BspGlobals, wind_tag_datum) == 0x16cu);

struct TagInstanceEntry {
    std::uint32_t reserved_00;
    std::uint32_t reserved_04;
    std::uint32_t data_ptr;
    std::uint32_t reserved_0c;
};
static_assert(offsetof(TagInstanceEntry, data_ptr) == 0x8u);

struct WindTagHeader {
    std::uint32_t reserved_00;
    std::uint32_t block_holder_ptr;
};
static_assert(offsetof(WindTagHeader, block_holder_ptr) == 0x4u);

struct WindBlockHolder {
    std::uint8_t reserved_00[0x10];
    std::uint32_t count;
    std::uint32_t elements_ptr;
};
static_assert(offsetof(WindBlockHolder, count) == 0x10u);
static_assert(offsetof(WindBlockHolder, elements_ptr) == 0x14u);

namespace bsp_wind_sample_lookup {

enum class Access : unsigned {
    bsp_globals_ptr_read,
    wind_tag_datum_read,
    arg_index_read,
    default_vec3_ptr_read,
    default_x_read,
    default_y_read,
    default_z_read,
    tag_table_ptr_read,
    tag_data_ptr_read,
    block_holder_ptr_read,
    block_count_read,
    block_elements_ptr_read,
    sample_x_read,
    sample_y_read,
    sample_z_read,
    out_x_write,
    out_y_write,
    out_z_write,
};

enum class Outcome : unsigned {
    no_bsp_tag,
    negative_index,
    index_oob,
    resolved_vec3,
};

template<class Memory, class Frame>
Outcome run(Memory &memory, Frame &frame) {
    using enum Access;
    const std::uint32_t bsp_ptr = memory.load32(bsp_globals_ptr_read, bsp_globals_ptr_global);
    const std::uint32_t tag_datum = memory.load32(
        wind_tag_datum_read, bsp_ptr + offsetof(BspGlobals, wind_tag_datum));
    const bool tag_missing = frame.check_tag_invalid(tag_datum);

    frame.push_ebp();
    const std::uint16_t raw_idx = memory.load16(arg_index_read, frame.esp_off(8u));
    frame.push_esi_edi();

    const std::uint32_t def_ptr = memory.load32(default_vec3_ptr_read, default_vec3_ptr_global);
    std::uint32_t vx = memory.load32(default_x_read, def_ptr + 0x0u);
    std::uint32_t vy = memory.load32(default_y_read, def_ptr + 0x4u);
    std::uint32_t vz = memory.load32(default_z_read, def_ptr + 0x8u);

    Outcome outcome = Outcome::no_bsp_tag;
    if (!tag_missing) {
        const std::uint32_t tag_idx = frame.mask_tag_index(tag_datum);
        frame.push_ebx();
        const std::uint32_t tag_table = memory.load32(tag_table_ptr_read, tag_instances_global);
        const std::uint32_t tag_off = frame.shift_tag_index(tag_idx);
        const bool idx_negative = frame.test_index_negative(raw_idx);
        const std::uint32_t tag_data = memory.load32(
            tag_data_ptr_read, tag_table + tag_off + offsetof(TagInstanceEntry, data_ptr));
        const std::uint32_t holder = memory.load32(
            block_holder_ptr_read, tag_data + offsetof(WindTagHeader, block_holder_ptr));

        if (idx_negative) {
            outcome = Outcome::negative_index;
        } else {
            const std::uint32_t idx32 = frame.sext_index_to_ecx(raw_idx);
            const std::uint32_t count = memory.load32(
                block_count_read, holder + offsetof(WindBlockHolder, count));
            if (!frame.is_index_in_bounds(idx32, count)) {
                outcome = Outcome::index_oob;
            } else {
                const std::uint32_t idx_x3 = frame.index_times_3(idx32);
                const std::uint32_t elems = memory.load32(
                    block_elements_ptr_read, holder + offsetof(WindBlockHolder, elements_ptr));
                const std::uint32_t elem_ptr = frame.compute_elem_ptr(elems, idx_x3);
                vx = memory.load32(sample_x_read, elem_ptr + 0x0u);
                vy = memory.load32(sample_y_read, elem_ptr + 0x4u);
                vz = memory.load32(sample_z_read, elem_ptr + 0x8u);
                outcome = Outcome::resolved_vec3;
            }
        }
        frame.pop_ebx();
    }

    const std::uint32_t out_ptr = frame.set_out_ptr();
    memory.store32(out_x_write, out_ptr + 0x0u, vx);
    memory.store32(out_y_write, out_ptr + 0x4u, vy);
    memory.store32(out_z_write, out_ptr + 0x8u, vz);
    frame.finish();
    return outcome;
}

} // namespace bsp_wind_sample_lookup
} // namespace halo2::native_bsp_wind_sample_lookup
