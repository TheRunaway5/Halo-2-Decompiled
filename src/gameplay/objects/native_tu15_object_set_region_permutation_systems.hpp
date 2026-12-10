#pragma once
// Native TU1.5 object region permutation setter (BC440).
// Pure logic: resolves an object's model tag, snapshots old region permutation
// bytes onto the stack, optionally resets scenery animation state, applies
// matching region permutation(s) via 170030/170080 and resets their damage
// state entries, then notifies 17E060 and 1CE0E0.
#include <cstddef>
#include <cstdint>

namespace halo2::native_object_set_region_permutation {

inline constexpr std::uint32_t object_header_table_global = 0x4ecbd0u;
inline constexpr std::uint32_t tag_instances_global = 0x4f0414u;
inline constexpr std::uint32_t stack_frame_bytes = 0x20u;
inline constexpr std::uint32_t handle_index_mask = 0xffffu;
inline constexpr std::uint32_t tag_entry_shift = 4u;
inline constexpr std::uint32_t invalid_datum = 0xffffffffu;
inline constexpr std::uint32_t div10_magic = 0x66666667u;
inline constexpr std::uint8_t scenery_object_type = 6u;
inline constexpr std::uint8_t anim_skip_flag_mask = 0x2u;
inline constexpr std::uint32_t region_damage_stride = 0x8u;
inline constexpr std::uint32_t scenery_reset_target = 0x1ce340u;
inline constexpr std::uint32_t object_update_target = 0x17e060u;
inline constexpr std::uint32_t perm_notify_target = 0x1ce0e0u;
inline constexpr std::uint32_t ret_pop_bytes = 12u;

struct ObjectTable {
    std::uint8_t reserved[0x44];
    std::uint32_t data;
};
static_assert(offsetof(ObjectTable, data) == 0x44u);

struct ObjectHeader {
    std::uint8_t reserved0[0x3];
    std::uint8_t object_type;
    std::uint32_t reserved1;
    std::uint32_t object_ptr;
};
static_assert(offsetof(ObjectHeader, object_type) == 0x3u);
static_assert(offsetof(ObjectHeader, object_ptr) == 0x8u);

struct TagInstance {
    std::uint8_t reserved[0x8];
    std::uint32_t definition_ptr;
};
static_assert(offsetof(TagInstance, definition_ptr) == 0x8u);

struct ObjectDefinition {
    std::uint8_t reserved[0x38];
    std::uint32_t model_tag_datum;
};
static_assert(offsetof(ObjectDefinition, model_tag_datum) == 0x38u);

struct ObjectBody {
    std::uint32_t definition_datum;
    std::uint8_t reserved0[0x16];
    std::uint16_t parent_index_low;
    std::uint8_t reserved1[0xfc];
    std::uint16_t region_block_size;
    std::uint16_t region_block_offset;
    std::uint8_t reserved2[0x10];
    std::uint8_t anim_flags;
};
static_assert(offsetof(ObjectBody, definition_datum) == 0x0u);
static_assert(offsetof(ObjectBody, parent_index_low) == 0x1au);
static_assert(offsetof(ObjectBody, region_block_size) == 0x118u);
static_assert(offsetof(ObjectBody, region_block_offset) == 0x11au);
static_assert(offsetof(ObjectBody, anim_flags) == 0x12cu);

namespace object_set_region_permutation {

enum class Access : unsigned {
    arg_object_handle_read,
    obj_table_ptr_read,
    obj_table_data_read,
    tag_instances_read,
    local_header_ptr_write,
    header_object_ptr_read,
    object_def_datum_read,
    object_def_ptr_read,
    model_tag_datum_read,
    local_object_def_write,
    arg_region_name_read,
    region_block_size_read,
    region_block_offset_read,
    local_target_region_write,
    local_header_ptr_read,
    local_perm_bytes_ptr_write,
    copy_old_perms_dword_read,
    copy_old_perms_dword_write,
    copy_old_perms_byte_read,
    copy_old_perms_byte_write,
    header_type_read,
    object_parent_check_read,
    object_anim_flags_read,
    arg_handle_anim_reset_read,
    loop_perm_bytes_init_read,
    local_target_region_read,
    arg_region_name_check_read,
    local_object_def_read,
    arg_perm_name_read,
    loop_model_tag_read,
    write_perm_bytes_ptr_read,
    region_perm_write,
    region_state_m2_write,
    region_state_m1_write,
    region_state_0_write,
    region_state_p2_write,
    arg_handle_finalize_read,
};

enum class Outcome : unsigned {
    no_model_tag,
    no_regions,
    updated_no_scenery_reset,
    updated_with_scenery_reset,
    skipped_regions_only,
};

template<class Memory, class Frame>
Outcome run(Memory &memory, Frame &frame) {
    using enum Access;
    frame.sub_esp();
    const std::uint32_t obj_handle = memory.load32(arg_object_handle_read, frame.esp_off(0x24u));
    const std::uint32_t obj_table = memory.load32(obj_table_ptr_read, object_header_table_global);
    const std::uint32_t obj_data = memory.load32(obj_table_data_read, obj_table + offsetof(ObjectTable, data));
    const std::uint32_t tag_base = memory.load32(tag_instances_read, tag_instances_global);

    const std::uint32_t header_ptr = frame.compute_header_ptr(obj_handle, obj_data);
    memory.store32(local_header_ptr_write, frame.esp_off(0x4u), header_ptr);
    frame.push_ebp();
    const std::uint32_t obj_ptr = memory.load32(header_object_ptr_read, header_ptr + offsetof(ObjectHeader, object_ptr));
    const std::uint32_t def_datum = memory.load32(object_def_datum_read, obj_ptr + offsetof(ObjectBody, definition_datum));
    const std::uint32_t def_off = frame.tag_entry_offset(def_datum);
    const std::uint32_t obj_def = memory.load32(object_def_ptr_read, tag_base + def_off + offsetof(TagInstance, definition_ptr));
    const std::uint32_t model_datum = memory.load32(model_tag_datum_read, obj_def + offsetof(ObjectDefinition, model_tag_datum));
    const bool no_model = frame.is_invalid_datum(model_datum);
    memory.store32(local_object_def_write, frame.esp_off(0x10u), obj_def);
    if (no_model) {
        frame.finish(false);
        return Outcome::no_model_tag;
    }

    frame.push_saved_regs();
    (void)memory.load32(arg_region_name_read, frame.esp_off(0x38u));
    frame.call_find_region();
    const std::uint32_t target_region = frame.eax_reg();

    const std::uint16_t raw_size = memory.load16(region_block_size_read, obj_ptr + offsetof(ObjectBody, region_block_size));
    const std::uint16_t raw_off = memory.load16(region_block_offset_read, obj_ptr + offsetof(ObjectBody, region_block_offset));
    memory.store32(local_target_region_write, frame.esp_off(0x18u), target_region);
    frame.mul_div10_magic(raw_size);
    const std::uint32_t hdr_ptr = memory.load32(local_header_ptr_read, frame.esp_off(0x14u));
    const std::uint32_t region_count = frame.finish_region_count_and_src(obj_ptr, raw_off);

    const std::uint32_t dword_count = frame.prepare_copy_dwords(region_count);
    memory.store32(local_perm_bytes_ptr_write, frame.esp_off(0x10u), frame.esi_reg());
    frame.init_copy_dst();
    for (std::uint32_t i = 0u; i < dword_count; ++i) {
        const std::uint32_t src = frame.esi_reg();
        const std::uint32_t dst = frame.edi_reg();
        const std::uint32_t val = memory.load32(copy_old_perms_dword_read, src);
        memory.store32(copy_old_perms_dword_write, dst, val);
        frame.step_copy_dword();
    }
    const std::uint32_t byte_count = frame.prepare_copy_bytes();
    for (std::uint32_t i = 0u; i < byte_count; ++i) {
        const std::uint32_t src = frame.esi_reg();
        const std::uint32_t dst = frame.edi_reg();
        const std::uint8_t val = memory.load8(copy_old_perms_byte_read, src);
        memory.store8(copy_old_perms_byte_write, dst, val);
        frame.step_copy_byte();
    }

    bool did_scenery_reset = false;
    const std::uint8_t obj_type = memory.load8(header_type_read, hdr_ptr + offsetof(ObjectHeader, object_type));
    if (frame.is_scenery_type(obj_type)) {
        const std::uint16_t parent_low = memory.load16(object_parent_check_read, obj_ptr + offsetof(ObjectBody, parent_index_low));
        if (!frame.is_invalid16(parent_low)) {
            const std::uint8_t aflags = memory.load8(object_anim_flags_read, obj_ptr + offsetof(ObjectBody, anim_flags));
            if (frame.needs_scenery_anim_reset(aflags)) {
                (void)memory.load32(arg_handle_anim_reset_read, frame.esp_off(0x34u));
                frame.call_scenery_anim_reset(scenery_reset_target);
                did_scenery_reset = true;
            }
        }
    }

    bool wrote_any = false;
    const bool has_regions = frame.begin_region_loop(region_count);
    if (has_regions) {
        const std::uint32_t perm_base = memory.load32(loop_perm_bytes_init_read, frame.esp_off(0x10u));
        std::uint32_t dmg_ptr = frame.init_damage_ptr(perm_base, region_count);
        std::uint32_t idx = 0u;
        while (true) {
            const std::uint32_t wanted_region = memory.load32(local_target_region_read, frame.esp_off(0x18u));
            bool should_update = frame.region_index_matches(idx, wanted_region);
            if (!should_update) {
                const std::uint32_t reg_name = memory.load32(arg_region_name_check_read, frame.esp_off(0x38u));
                should_update = frame.is_zero_dword(reg_name);
            }
            if (should_update) {
                const std::uint32_t cur_def = memory.load32(local_object_def_read, frame.esp_off(0x1cu));
                const std::uint32_t perm_name = memory.load32(arg_perm_name_read, frame.esp_off(0x3cu));
                (void)memory.load32(loop_model_tag_read, cur_def + offsetof(ObjectDefinition, model_tag_datum));
                frame.call_find_permutation(idx);
                const std::uint32_t perm_idx = frame.eax_reg();
                bool do_write = !frame.is_invalid_datum(perm_idx);
                if (!do_write) do_write = frame.is_zero_dword(perm_name);
                if (do_write) {
                    const std::uint32_t perms_out = memory.load32(write_perm_bytes_ptr_read, frame.esp_off(0x10u));
                    memory.store8(region_perm_write, perms_out + idx, std::uint8_t(perm_idx & 0xffu));
                    memory.store8(region_state_m2_write, dmg_ptr - 2u, 0xffu);
                    memory.store8(region_state_m1_write, dmg_ptr - 1u, 0x0u);
                    memory.store8(region_state_0_write, dmg_ptr, 0x0u);
                    memory.store32(region_state_p2_write, dmg_ptr + 2u, invalid_datum);
                    wrote_any = true;
                }
            }
            if (!frame.advance_region_loop(idx, dmg_ptr, region_count)) break;
        }
    }

    const std::uint32_t final_handle = memory.load32(arg_handle_finalize_read, frame.esp_off(0x34u));
    frame.call_finalize_notifications(final_handle, object_update_target, perm_notify_target);
    frame.finish(true);

    if (!has_regions) return Outcome::no_regions;
    if (!wrote_any) return Outcome::skipped_regions_only;
    return did_scenery_reset ? Outcome::updated_with_scenery_reset : Outcome::updated_no_scenery_reset;
}

} // namespace object_set_region_permutation
} // namespace halo2::native_object_set_region_permutation
