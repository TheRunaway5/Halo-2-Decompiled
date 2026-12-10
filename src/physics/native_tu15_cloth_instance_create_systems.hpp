#pragma once
// Native TU1.5 cloth instance creator (119060).
// Pure logic: validates tag datum and parent object handle, allocates a cloth
// slot (0x16E6A0), initializes header fields (tag, object, zeroed timer), runs
// cloth initialization (119AC0), and frees the slot (0x16E8A0) on failure.
#include <cstddef>
#include <cstdint>

namespace halo2::native_cloth_instance_create {

inline constexpr std::uint32_t cloth_table_global = 0x4ecc08u;
inline constexpr std::uint32_t cloth_alloc_target = 0x16e6a0u;
inline constexpr std::uint32_t cloth_free_target = 0x16e8a0u;
inline constexpr std::uint32_t invalid_handle = 0xffffffffu;
inline constexpr std::uint32_t handle_index_mask = 0xffffu;
inline constexpr std::uint32_t cloth_stride = 0x1258u;
inline constexpr std::uint32_t ret_pop_bytes = 8u;

struct ClothTable {
    std::uint8_t reserved[0x44];
    std::uint32_t data_ptr;
};
static_assert(offsetof(ClothTable, data_ptr) == 0x44u);

struct ClothInstanceHeader {
    std::uint32_t header_word;
    std::uint32_t tag_datum;
    std::uint32_t object_handle;
    std::uint32_t speed_or_timer_bits;
};
static_assert(offsetof(ClothInstanceHeader, tag_datum) == 0x4u);
static_assert(offsetof(ClothInstanceHeader, object_handle) == 0x8u);
static_assert(offsetof(ClothInstanceHeader, speed_or_timer_bits) == 0xcu);

namespace cloth_instance_create {

enum class Access : unsigned {
    arg_tag_datum_read,
    arg_object_handle_read,
    cloth_table_alloc_read,
    cloth_data_read,
    cloth_tag_write,
    cloth_object_write,
    cloth_timer_write,
    cloth_table_free_read,
};

enum class Outcome : unsigned {
    invalid_tag_datum,
    invalid_object_handle,
    alloc_failed,
    init_failed_freed,
    created,
};

template<class Memory, class Frame>
Outcome run(Memory &memory, Frame &frame) {
    using enum Access;
    frame.push_ebx();
    const std::uint32_t tag_datum = memory.load32(arg_tag_datum_read, frame.esp_off(8u));
    if (frame.set_invalid_eax_and_check(tag_datum, invalid_handle)) {
        frame.finish_ebx(ret_pop_bytes);
        return Outcome::invalid_tag_datum;
    }

    frame.push_edi();
    const std::uint32_t obj_h = memory.load32(arg_object_handle_read, frame.esp_off(0x10u));
    if (frame.is_invalid(obj_h, invalid_handle)) {
        frame.finish_edi_ebx(ret_pop_bytes);
        return Outcome::invalid_object_handle;
    }

    (void)memory.load32(cloth_table_alloc_read, cloth_table_global);
    frame.push_esi();
    const std::uint32_t cloth_h = frame.call_alloc(cloth_alloc_target);
    if (frame.save_handle_and_is_invalid(cloth_h, invalid_handle)) {
        frame.finish_all(ret_pop_bytes);
        return Outcome::alloc_failed;
    }

    const std::uint32_t cdata = memory.load32(cloth_data_read, frame.edx_val() + offsetof(ClothTable, data_ptr));
    const std::uint32_t inst = frame.compute_instance_ptr(cdata, handle_index_mask, cloth_stride);
    memory.store32(cloth_tag_write, inst + offsetof(ClothInstanceHeader, tag_datum), tag_datum);
    memory.store32(cloth_object_write, inst + offsetof(ClothInstanceHeader, object_handle), obj_h);
    memory.store32(cloth_timer_write, inst + offsetof(ClothInstanceHeader, speed_or_timer_bits), frame.xmm0_bits());

    if (frame.call_init(cloth_h, obj_h)) {
        frame.finish_all(ret_pop_bytes);
        return Outcome::created;
    }

    (void)memory.load32(cloth_table_free_read, cloth_table_global);
    frame.call_free_and_set_invalid(cloth_free_target);
    frame.finish_all(ret_pop_bytes);
    return Outcome::init_failed_freed;
}

} // namespace cloth_instance_create
} // namespace halo2::native_cloth_instance_create
