#pragma once
// Native TU1.5 rasterizer occlusion query parent linker (20B20).
// Pure logic: validates occlusion table readiness and child/parent slot indices
// against active count (0x531FBC), then encodes parent_slot (or 0xFF80 for -1)
// into bits 7..15 of entry[child_slot].flags (+0x4 at base 0x52DFDC, stride 0x20).
#include <cstdint>

namespace halo2::native_rasterizer_occlusion_link_parent {

inline constexpr std::uint32_t occlusion_enabled_global = 0x52dfd8u;
inline constexpr std::uint32_t occlusion_view_global = 0x532094u;
inline constexpr std::uint32_t occlusion_count_global = 0x531fbcu;
inline constexpr std::uint32_t occlusion_slots_base = 0x52dfdcu;
inline constexpr std::uint32_t slot_shift = 5u;
inline constexpr std::uint32_t slot_flags_offset = 0x4u;
inline constexpr std::uint32_t parent_field_shift = 7u;
inline constexpr std::uint32_t parent_field_mask = 0xff80u;
inline constexpr std::uint32_t invalid_index = 0xffffffffu;

namespace rasterizer_occlusion_link_parent {

enum class Access : unsigned {
    occlusion_enabled_read,
    occlusion_view_read,
    occlusion_count_read,
    slot_flags_set_read,
    slot_flags_set_write,
    slot_flags_clear_read,
    slot_flags_clear_write,
};

enum class Outcome : unsigned {
    disabled,
    no_active_view,
    child_out_of_range,
    parent_out_of_range,
    linked_parent_slot,
    cleared_parent_slot,
};

template<class Memory, class Frame>
Outcome run(Memory &memory, Frame &frame) {
    using enum Access;
    const std::uint8_t enabled = memory.load8(occlusion_enabled_read, occlusion_enabled_global);
    if (!frame.is_enabled(enabled)) {
        frame.finish(false);
        return Outcome::disabled;
    }
    const std::uint32_t view = memory.load32(occlusion_view_read, occlusion_view_global);
    if (frame.is_invalid(view)) {
        frame.finish(false);
        return Outcome::no_active_view;
    }

    const std::uint32_t child = frame.child_slot();
    const std::uint32_t parent = frame.parent_slot();
    const bool child_neg = frame.begin_check_child_push_esi(child);
    const std::uint32_t count = memory.load32(occlusion_count_read, occlusion_count_global);
    if (!frame.validate_child_slot(child, child_neg, count)) {
        frame.finish(true);
        return Outcome::child_out_of_range;
    }
    if (!frame.validate_parent_slot(parent, count)) {
        frame.finish(true);
        return Outcome::parent_out_of_range;
    }

    const std::uint32_t slot_ptr = frame.compute_slot_ptr(child);
    if (frame.is_invalid(parent)) {
        const std::uint32_t cur = memory.load32(slot_flags_clear_read, slot_ptr + slot_flags_offset);
        const std::uint32_t updated = frame.set_parent_bits_all_ones(cur);
        memory.store32(slot_flags_clear_write, slot_ptr + slot_flags_offset, updated);
        frame.finish(true);
        return Outcome::cleared_parent_slot;
    }

    const std::uint32_t cur = memory.load32(slot_flags_set_read, slot_ptr + slot_flags_offset);
    const std::uint32_t updated = frame.pack_parent_bits(cur, parent);
    memory.store32(slot_flags_set_write, slot_ptr + slot_flags_offset, updated);
    frame.finish_linked();
    return Outcome::linked_parent_slot;
}

} // namespace rasterizer_occlusion_link_parent
} // namespace halo2::native_rasterizer_occlusion_link_parent
