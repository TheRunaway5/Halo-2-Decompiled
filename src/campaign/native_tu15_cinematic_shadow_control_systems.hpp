#pragma once
// Native TU1.5 cinematic shadow control table update, entered at 30E10
// (source_cinematic_shadow_control_tu15_generated.cpp): inserts, updates, or
// swap-removes an object entry in the 16-slot cinematic shadow table at
// 0x4C6894 (stride 0x0C, count at 0x4C6954).
//
//   cinematic_shadow_control::update
//       30E10(ESI = object_handle, EDI = style, BL = enable, [ESP+4] = intensity)
//       RET 4
#include "physics/runtime/native_tu15_object_tick_systems.hpp"
#include <cstddef>
#include <cstdint>

namespace halo2::native_cinematic_shadow_control {
using native_object_update::at;

inline constexpr std::uint32_t invalid_handle = 0xffffffffu;
inline constexpr std::uint32_t table_base_addr = 0x4c6894u;
inline constexpr std::uint32_t table_count_addr = 0x4c6954u;
inline constexpr std::uint32_t table_capacity = 0x10u;

struct ShadowControlEntryLayout {
    std::uint32_t object_handle;
    std::uint32_t style;
    std::uint32_t intensity;
};
static_assert(offsetof(ShadowControlEntryLayout, object_handle) == 0x0u);
static_assert(offsetof(ShadowControlEntryLayout, style) == 0x4u);
static_assert(offsetof(ShadowControlEntryLayout, intensity) == 0x8u);
static_assert(sizeof(ShadowControlEntryLayout) == 0xcu);

namespace cinematic_shadow_control {
enum class Access {
    count_load,
    scan_handle,
    add_intensity_arg,
    add_count_store,
    add_handle_store,
    add_style_store,
    add_intensity_store,
    upd_intensity_arg,
    upd_style_store,
    upd_intensity_store,
    rem_count_store,
    swap_handle_load,
    swap_handle_store,
    swap_style_load,
    swap_style_store,
    swap_intensity_load,
    swap_intensity_store,
};

enum class Outcome {
    invalid_object,
    not_found_disable,
    not_found_table_full,
    not_found_added,
    found_updated,
    found_removed_last,
    found_removed_swapped,
};

template<class Memory, class Frame>
Outcome update(Memory &memory, Frame &frame, std::uint32_t object_handle, std::uint32_t style, std::uint8_t enable) {
    using enum Access;
    if (!frame.check_handle(object_handle)) {
        return Outcome::invalid_object;
    }
    const std::uint32_t count = memory.load32(count_load, table_count_addr);
    const std::int32_t signed_count = static_cast<std::int32_t>(count);

    std::uint32_t found_idx = 0u;
    bool found = false;
    if (frame.begin_scan(count)) {
        std::uint32_t cursor = table_base_addr;
        for (std::int32_t i = 0; i < signed_count; ++i) {
            const std::uint32_t entry_handle = memory.load32(scan_handle, cursor);
            if (entry_handle == object_handle) {
                found_idx = static_cast<std::uint32_t>(i);
                found = true;
                break;
            }
            cursor = frame.advance_scan(count);
        }
    }

    if (!found) {
        if (!frame.test_enable(enable)) {
            return Outcome::not_found_disable;
        }
        if (!frame.check_capacity(count)) {
            return Outcome::not_found_table_full;
        }
        const std::uint32_t intensity = memory.load32(add_intensity_arg, frame.arg_intensity_addr());
        const std::uint32_t slot = frame.prepare_append(count);
        memory.store32(add_count_store, table_count_addr, count + 1u);
        memory.store32(add_handle_store, at(slot, offsetof(ShadowControlEntryLayout, object_handle)), object_handle);
        memory.store32(add_style_store, at(slot, offsetof(ShadowControlEntryLayout, style)), style);
        memory.store32(add_intensity_store, at(slot, offsetof(ShadowControlEntryLayout, intensity)), intensity);
        return Outcome::not_found_added;
    }

    if (frame.test_enable(enable)) {
        const std::uint32_t intensity = memory.load32(upd_intensity_arg, frame.arg_intensity_addr());
        const std::uint32_t slot = frame.prepare_update(found_idx);
        memory.store32(upd_style_store, at(slot, offsetof(ShadowControlEntryLayout, style)), style);
        memory.store32(upd_intensity_store, at(slot, offsetof(ShadowControlEntryLayout, intensity)), intensity);
        return Outcome::found_updated;
    }

    const std::uint32_t new_count = frame.prepare_remove(count, found_idx);
    memory.store32(rem_count_store, table_count_addr, new_count);
    if (!frame.needs_swap_tail()) {
        return Outcome::found_removed_last;
    }
    const auto [last_slot, dst_slot] = frame.prepare_swap(new_count, found_idx);
    const std::uint32_t moved_handle = memory.load32(swap_handle_load, at(last_slot, offsetof(ShadowControlEntryLayout, object_handle)));
    memory.store32(swap_handle_store, at(dst_slot, offsetof(ShadowControlEntryLayout, object_handle)), moved_handle);
    const std::uint32_t moved_style = memory.load32(swap_style_load, at(last_slot, offsetof(ShadowControlEntryLayout, style)));
    memory.store32(swap_style_store, at(dst_slot, offsetof(ShadowControlEntryLayout, style)), moved_style);
    const std::uint32_t moved_intensity = memory.load32(swap_intensity_load, at(last_slot, offsetof(ShadowControlEntryLayout, intensity)));
    memory.store32(swap_intensity_store, at(dst_slot, offsetof(ShadowControlEntryLayout, intensity)), moved_intensity);
    return Outcome::found_removed_swapped;
}
} // namespace cinematic_shadow_control
} // namespace halo2::native_cinematic_shadow_control
