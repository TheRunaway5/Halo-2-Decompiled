#pragma once
// Native TU1.5 model region index lookup by string ID (170030).
// Pure logic: resolves the model tag definition and linearly searches its
// region array (stride 0x10) for matching string ID, returning index or -1.
#include <cstddef>
#include <cstdint>

namespace halo2::native_model_find_region_index {

inline constexpr std::uint32_t tag_instances_global = 0x4f0414u;
inline constexpr std::uint32_t invalid_datum = 0xffffffffu;
inline constexpr std::uint32_t datum_index_mask = 0xffffu;
inline constexpr std::uint32_t tag_entry_shift = 4u;
inline constexpr std::uint32_t region_stride = 0x10u;

struct TagInstance {
    std::uint8_t reserved[0x8];
    std::uint32_t definition_ptr;
};
static_assert(offsetof(TagInstance, definition_ptr) == 0x8u);

struct ModelDefinition {
    std::uint8_t reserved[0x70];
    std::uint32_t region_count;
    std::uint32_t regions_ptr;
};
static_assert(offsetof(ModelDefinition, region_count) == 0x70u);
static_assert(offsetof(ModelDefinition, regions_ptr) == 0x74u);

namespace model_find_region_index {

enum class Access : unsigned {
    tag_instances_read,
    model_def_ptr_read,
    region_count_read,
    regions_ptr_read,
    region_name_read,
};

enum class Outcome : unsigned {
    invalid_model_tag,
    zero_region_name,
    empty_regions,
    found_region,
    not_found,
};

template<class Memory, class Frame>
Outcome run(Memory &memory, Frame &frame) {
    using enum Access;
    frame.init_not_found();
    const std::uint32_t model_datum = frame.model_datum();
    if (frame.is_invalid_datum(model_datum)) {
        frame.finish(false);
        return Outcome::invalid_model_tag;
    }
    const std::uint32_t region_name = frame.region_name();
    if (frame.is_zero_name(region_name)) {
        frame.finish(false);
        return Outcome::zero_region_name;
    }

    const std::uint32_t tag_base = memory.load32(tag_instances_read, tag_instances_global);
    const std::uint32_t tag_off = frame.tag_entry_offset(model_datum);
    const std::uint32_t model_def = memory.load32(model_def_ptr_read, tag_base + tag_off + offsetof(TagInstance, definition_ptr));
    frame.push_esi();
    const std::uint32_t count = memory.load32(region_count_read, model_def + offsetof(ModelDefinition, region_count));
    if (frame.init_and_check_empty(count)) {
        frame.finish(true);
        return Outcome::empty_regions;
    }

    std::uint32_t cur_ptr = memory.load32(regions_ptr_read, model_def + offsetof(ModelDefinition, regions_ptr));
    std::uint32_t idx = 0u;
    while (true) {
        const std::uint32_t entry_name = memory.load32(region_name_read, cur_ptr);
        if (frame.name_matches(entry_name, region_name)) {
            frame.set_found_index(idx);
            frame.finish(true);
            return Outcome::found_region;
        }
        if (!frame.advance(idx, cur_ptr, count)) break;
    }

    frame.finish_not_found();
    return Outcome::not_found;
}

} // namespace model_find_region_index
} // namespace halo2::native_model_find_region_index
