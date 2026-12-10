#pragma once
// Native TU1.5 CTF flag position query, entered at FCE50
// (source_ctf_flag_position_tu15_generated.cpp): looks up a flag object in the
// object header table (0x4ECBD0 -> +0x44, stride 0x0C, object ptr +0x08).
// When object byte +0x12C bit 0 is set (carried/attached), queries marker
// 0x4000095 on the carrier object (+0x154) via BAD60 into a 0x70-byte stack
// buffer and copies the resulting 3D point into [ESI+0..8]; otherwise queries
// world position via BBE00.
//
//   ctf_flag_position::query   FCE50(EAX = object_handle, ECX = out_pos)
#include "physics/runtime/native_tu15_object_tick_systems.hpp"
#include <cstddef>
#include <cstdint>

namespace halo2::native_ctf_flag_position {
using native_object_update::at;

inline constexpr std::uint32_t object_headers_global = 0x4ecbd0u;
inline constexpr std::uint32_t object_headers_data_offset = 0x44u;
inline constexpr std::uint32_t object_header_stride = 0xcu;
inline constexpr std::uint32_t object_header_ptr_offset = 0x8u;
inline constexpr std::uint32_t stack_frame_bytes = 0x70u;

inline constexpr std::uint32_t marker_query_target = 0xbad60u;
inline constexpr std::uint32_t world_pos_target = 0xbbe00u;
inline constexpr std::uint32_t flag_marker_string_id = 0x4000095u;
inline constexpr std::uint8_t flag_attached_bit = 0x1u;

struct ObjectRecordLayout {
    std::uint8_t pad0[0x12cu];
    std::uint8_t attach_flags;
    std::uint8_t pad1[0x27u];
    std::uint32_t carrier_handle;
};
static_assert(offsetof(ObjectRecordLayout, attach_flags) == 0x12cu);
static_assert(offsetof(ObjectRecordLayout, carrier_handle) == 0x154u);

struct Vec3Layout {
    std::uint32_t x;
    std::uint32_t y;
    std::uint32_t z;
};
static_assert(sizeof(Vec3Layout) == 0xcu);

namespace ctf_flag_position {
enum class Access {
    headers_ptr,
    headers_data,
    object_ptr,
    attach_flags,
    carrier_handle,
    marker_x_load,
    marker_y_load,
    marker_z_load,
    out_x_store,
    out_y_store,
    out_z_store,
};

enum class Outcome {
    attached_marker_pos,
    unattached_world_pos,
};

template<class Memory, class Frame>
Outcome query(Memory &memory, Frame &frame, std::uint32_t object_handle, std::uint32_t out_pos) {
    using enum Access;
    const std::uint32_t headers = memory.load32(headers_ptr, object_headers_global);
    const std::uint32_t data = memory.load32(headers_data, at(headers, object_headers_data_offset));
    const std::uint32_t entry_offset = frame.enter_and_index(object_handle, out_pos);
    const std::uint32_t obj = memory.load32(object_ptr, data + entry_offset + object_header_ptr_offset);
    const std::uint32_t flags = memory.load8(attach_flags, at(obj, offsetof(ObjectRecordLayout, attach_flags)));
    if ((flags & flag_attached_bit) == 0u) {
        frame.query_world_pos();
        return Outcome::unattached_world_pos;
    }
    const std::uint32_t carrier = memory.load32(carrier_handle, at(obj, offsetof(ObjectRecordLayout, carrier_handle)));
    frame.query_marker_pos(carrier);
    const std::uint32_t x = memory.load32(marker_x_load, frame.marker_result_addr(0x68u));
    const std::uint32_t y = memory.load32(marker_y_load, frame.marker_result_addr(0x6cu));
    const std::uint32_t z = memory.load32(marker_z_load, frame.marker_result_addr(0x70u));
    const std::uint32_t dst = frame.out_pos_reg();
    memory.store32(out_x_store, at(dst, offsetof(Vec3Layout, x)), x);
    memory.store32(out_y_store, at(dst, offsetof(Vec3Layout, y)), y);
    frame.pop_ebx();
    memory.store32(out_z_store, at(dst, offsetof(Vec3Layout, z)), z);
    return Outcome::attached_marker_pos;
}
} // namespace ctf_flag_position
} // namespace halo2::native_ctf_flag_position
