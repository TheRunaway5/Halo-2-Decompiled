#pragma once
// Native TU1.5 model permutation index lookup by string ID (170080).
// Pure logic: resolves the model tag's region entry and linearly searches its
// permutation array (stride 0x8) for matching string ID, returning index or -1.
#include <cstddef>
#include <cstdint>

namespace halo2::native_model_find_permutation_index {

inline constexpr std::uint32_t tag_instances_global = 0x4f0414u;
inline constexpr std::uint32_t invalid_datum = 0xffffffffu;
inline constexpr std::uint32_t datum_index_mask = 0xffffu;
inline constexpr std::uint32_t tag_entry_shift = 4u;
inline constexpr std::uint32_t region_entry_shift = 4u;
inline constexpr std::uint32_t permutation_stride = 0x8u;

struct TagInstance {
    std::uint8_t reserved[0x8];
    std::uint32_t definition_ptr;
};
static_assert(offsetof(TagInstance, definition_ptr) == 0x8u);

struct ModelDefinition {
    std::uint8_t reserved[0x74];
    std::uint32_t regions_ptr;
};
static_assert(offsetof(ModelDefinition, regions_ptr) == 0x74u);

struct ModelRegion {
    std::uint8_t reserved[0x8];
    std::uint32_t permutation_count;
    std::uint32_t permutations_ptr;
};
static_assert(offsetof(ModelRegion, permutation_count) == 0x8u);
static_assert(offsetof(ModelRegion, permutations_ptr) == 0xcu);

namespace model_find_permutation_index {

enum class Access : unsigned {
    tag_instances_read,
    model_def_ptr_read,
    regions_ptr_read,
    perm_count_read,
    perms_ptr_read,
    perm_name_read,
};

enum class Outcome : unsigned {
    invalid_model_tag,
    invalid_region_index,
    zero_perm_name,
    empty_permutations,
    found_permutation,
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
    const std::uint32_t region_idx = frame.region_index();
    if (frame.is_invalid_region(region_idx)) {
        frame.finish(false);
        return Outcome::invalid_region_index;
    }
    const std::uint32_t perm_name = frame.perm_name();
    if (frame.is_zero_name(perm_name)) {
        frame.finish(false);
        return Outcome::zero_perm_name;
    }

    const std::uint32_t model_slot = frame.mask_model_datum(model_datum);
    frame.push_esi();
    const std::uint32_t tag_base = memory.load32(tag_instances_read, tag_instances_global);
    const std::uint32_t tag_off = frame.shift_model_slot(model_slot);
    const std::uint32_t model_def = memory.load32(model_def_ptr_read, tag_base + tag_off + offsetof(TagInstance, definition_ptr));
    const std::uint32_t regions_ptr = memory.load32(regions_ptr_read, model_def + offsetof(ModelDefinition, regions_ptr));
    const std::uint32_t region_ptr = frame.resolve_region_ptr(region_idx, regions_ptr);
    const std::uint32_t count = memory.load32(perm_count_read, region_ptr + offsetof(ModelRegion, permutation_count));
    if (frame.init_and_check_empty(count)) {
        frame.finish(true);
        return Outcome::empty_permutations;
    }

    std::uint32_t cur_ptr = memory.load32(perms_ptr_read, region_ptr + offsetof(ModelRegion, permutations_ptr));
    std::uint32_t idx = 0u;
    while (true) {
        const std::uint32_t entry_name = memory.load32(perm_name_read, cur_ptr);
        if (frame.name_matches(entry_name, perm_name)) {
            frame.set_found_index(idx);
            frame.finish(true);
            return Outcome::found_permutation;
        }
        if (!frame.advance(idx, cur_ptr, count)) break;
    }

    frame.finish_not_found();
    return Outcome::not_found;
}

} // namespace model_find_permutation_index
} // namespace halo2::native_model_find_permutation_index
