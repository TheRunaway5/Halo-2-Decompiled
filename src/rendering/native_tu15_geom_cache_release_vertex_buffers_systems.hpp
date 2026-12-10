#pragma once
// Native TU1.5 geometry cache vertex buffer release pass (22A810).
// Pure logic: walks resource descriptors at [ESI+0x14] (count [ESI+0x10]); for
// each active type-2 (vertex buffer) entry, locates its D3D buffer pointer
// directly or via sub-array and releases non-null objects via 0x404E30.
#include <cstddef>
#include <cstdint>

namespace halo2::native_geom_cache_release_vertex_buffers {

inline constexpr std::uint32_t release_buffer_target = 0x404e30u;
inline constexpr std::uint32_t block_payload_offset = 0x8u;
inline constexpr std::uint32_t resource_entry_stride = 0x10u;
inline constexpr std::uint32_t invalid_datum = 0xffffffffu;
inline constexpr std::uint8_t vertex_buffer_kind = 0x2u;
inline constexpr std::uint16_t direct_sub_index = 0xffffu;
inline constexpr std::uint32_t sub_buffer_stride_shift = 5u;

struct GeomResourceHeader {
    std::uint8_t reserved[0x10];
    std::uint32_t resource_count;
    std::uint32_t resources_ptr;
};
static_assert(offsetof(GeomResourceHeader, resource_count) == 0x10u);
static_assert(offsetof(GeomResourceHeader, resources_ptr) == 0x14u);

struct GeomResourceEntry {
    std::uint8_t kind;
    std::uint8_t reserved[3];
    std::uint16_t primary_offset;
    std::uint16_t sub_index;
    std::uint32_t reserved2;
    std::uint32_t status_word;
};
static_assert(sizeof(GeomResourceEntry) == resource_entry_stride);
static_assert(offsetof(GeomResourceEntry, kind) == 0x0u);
static_assert(offsetof(GeomResourceEntry, primary_offset) == 0x4u);
static_assert(offsetof(GeomResourceEntry, sub_index) == 0x6u);
static_assert(offsetof(GeomResourceEntry, status_word) == 0xcu);

namespace geom_cache_release_vertex_buffers {

enum class Access : unsigned {
    count_init_read,
    resources_ptr_read,
    entry_status_read,
    entry_kind_read,
    entry_sub_index_read,
    entry_direct_off_read,
    entry_indirect_off_read,
    sub_array_ptr_read,
    buffer_obj_ptr_read,
    count_loop_read,
};

enum class Outcome : unsigned {
    empty_resources,
    released_none,
    released_direct,
    released_indirect,
};

template<class Memory, class Frame>
Outcome run(Memory &memory, Frame &frame) {
    using enum Access;
    const std::uint32_t desc = frame.prologue();
    const std::uint32_t cnt = memory.load32(count_init_read, desc + offsetof(GeomResourceHeader, resource_count));
    const std::uint32_t payload = frame.init_loop_and_payload(block_payload_offset);
    if (!frame.has_resources(cnt)) {
        frame.finish_no_edi();
        return Outcome::empty_resources;
    }

    frame.push_edi_zero();
    bool did_direct = false;
    bool did_indirect = false;
    for (;;) {
        const std::uint32_t base = memory.load32(resources_ptr_read, desc + offsetof(GeomResourceHeader, resources_ptr));
        const std::uint32_t status = memory.load32(entry_status_read, base + frame.edi_val() + offsetof(GeomResourceEntry, status_word));
        const std::uint32_t entry = frame.add_entry_ptr(base);
        if (!frame.is_status_invalid(status, invalid_datum)) {
            const std::uint8_t kind = memory.load8(entry_kind_read, entry + offsetof(GeomResourceEntry, kind));
            if (frame.is_vertex_buffer_kind(kind, vertex_buffer_kind)) {
                const std::uint16_t sub = memory.load16(entry_sub_index_read, entry + offsetof(GeomResourceEntry, sub_index));
                std::uint32_t buf_struct = 0u;
                bool direct_path = frame.is_direct_sub_index(sub, direct_sub_index);
                if (direct_path) {
                    const std::uint16_t poff = memory.load16(entry_direct_off_read, entry + offsetof(GeomResourceEntry, primary_offset));
                    buf_struct = frame.add_direct_payload(poff, payload);
                } else {
                    const std::uint16_t poff = memory.load16(entry_indirect_off_read, entry + offsetof(GeomResourceEntry, primary_offset));
                    frame.load_indirect_indices(poff, sub);
                    const std::uint32_t arr = memory.load32(sub_array_ptr_read, payload + std::uint32_t(poff) + 4u);
                    buf_struct = frame.add_sub_element(arr, sub_buffer_stride_shift);
                }
                const std::uint32_t obj = memory.load32(buffer_obj_ptr_read, buf_struct + 0x10u);
                if (frame.is_obj_nonzero(obj)) {
                    frame.call_release_buffer(release_buffer_target);
                    if (direct_path) did_direct = true;
                    else did_indirect = true;
                }
            }
        }
        const std::uint32_t lim = memory.load32(count_loop_read, desc + offsetof(GeomResourceHeader, resource_count));
        if (!frame.advance_resource_loop(lim, resource_entry_stride)) break;
    }

    frame.finish_with_edi();
    if (did_indirect) return Outcome::released_indirect;
    if (did_direct) return Outcome::released_direct;
    return Outcome::released_none;
}

} // namespace geom_cache_release_vertex_buffers
} // namespace halo2::native_geom_cache_release_vertex_buffers
