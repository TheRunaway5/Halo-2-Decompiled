#pragma once
// Native TU1.5 teleporter blocked object notify (B2CD0).
// Pure logic: resolves the unit object handle from the object table, verifies
// it belongs to an active player, and dispatches a sound/feedback notification
// packet to 0xB8180.
#include <cstddef>
#include <cstdint>

namespace halo2::native_teleporter_blocked_notify {

inline constexpr std::uint32_t object_header_table_global = 0x4ecbd0u;
inline constexpr std::uint32_t notify_channel_global = 0x4db6b0u;
inline constexpr std::uint32_t notify_dispatch_target = 0xb8180u;
inline constexpr std::uint32_t invalid_handle = 0xffffffffu;
inline constexpr std::uint32_t handle_index_mask = 0xffffu;
inline constexpr std::uint32_t frame_bytes = 0x10u;
inline constexpr std::uint32_t packet_size_arg = 0xcu;
inline constexpr std::uint32_t packet_flag_arg = 1u;
inline constexpr std::uint32_t packet_kind_arg = 9u;
inline constexpr std::uint16_t packet_subtype = 4u;

struct ObjectHeaderTable {
    std::uint8_t reserved[0x44];
    std::uint32_t data_ptr;
};
static_assert(offsetof(ObjectHeaderTable, data_ptr) == 0x44u);

struct ObjectHeaderEntry {
    std::uint8_t reserved[0x8];
    std::uint32_t object_ptr;
};
static_assert(sizeof(ObjectHeaderEntry) == 0xcu);
static_assert(offsetof(ObjectHeaderEntry, object_ptr) == 0x8u);

struct UnitObject {
    std::uint8_t reserved[0x13c];
    std::uint32_t player_handle;
};
static_assert(offsetof(UnitObject, player_handle) == 0x13cu);

namespace teleporter_blocked_notify {

enum class Access : unsigned {
    object_table_read,
    object_data_read,
    object_ptr_read,
    player_handle_read,
    channel_global_read,
    local_handle_write,
    local_zero0_write,
    local_zero1_write,
    local_invalid_write,
    local_subtype_write,
};

enum class Outcome : unsigned {
    invalid_unit_handle,
    no_player_handle,
    dispatched,
};

template<class Memory, class Frame>
Outcome run(Memory &memory, Frame &frame) {
    using enum Access;
    frame.alloc_frame(frame_bytes);
    if (frame.is_handle_invalid(invalid_handle)) {
        frame.finish(frame_bytes);
        return Outcome::invalid_unit_handle;
    }

    const std::uint32_t tbl = memory.load32(object_table_read, object_header_table_global);
    const std::uint32_t data = memory.load32(object_data_read, tbl + offsetof(ObjectHeaderTable, data_ptr));
    const std::uint32_t entry_off = frame.compute_object_entry_offset(handle_index_mask);
    const std::uint32_t obj = memory.load32(object_ptr_read, data + entry_off + offsetof(ObjectHeaderEntry, object_ptr));
    const std::uint32_t player_h = memory.load32(player_handle_read, obj + offsetof(UnitObject, player_handle));
    if (frame.is_value_invalid(player_h, invalid_handle)) {
        frame.finish(frame_bytes);
        return Outcome::no_player_handle;
    }

    const std::uint32_t channel = memory.load32(channel_global_read, notify_channel_global);
    memory.store32(local_handle_write, frame.esp_off(0u), frame.ecx_val());
    frame.zero_ecx();
    memory.store32(local_zero0_write, frame.esp_off(8u), 0u);
    frame.push_channel(channel);
    memory.store32(local_zero1_write, frame.esp_off(0x10u), 0u);
    frame.push_notify_args(packet_size_arg, packet_flag_arg, packet_kind_arg);
    memory.store32(local_invalid_write, frame.esp_off(0x20u), invalid_handle);
    memory.store16(local_subtype_write, frame.esp_off(0x1cu), packet_subtype);
    frame.call_notify(notify_dispatch_target);
    frame.finish(frame_bytes);
    return Outcome::dispatched;
}

} // namespace teleporter_blocked_notify
} // namespace halo2::native_teleporter_blocked_notify
