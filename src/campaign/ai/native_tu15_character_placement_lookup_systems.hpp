#pragma once
// Native TU1.5 character placement settings block lookup, entered at 1ECC80
// (source_campaign_ai_placement_settings_tu15_generated.cpp): walks the
// character tag inheritance chain starting from datum ECX via [0x4F0414]
// (parent datum at +0x08) until a character definition has a positive block
// count at +0x44, returning its block pointer at +0x48 in EAX (or 0 if none).
//
//   character_placement_lookup::find   1ECC80(ECX = character_datum) -> EAX (block_ptr or 0)
#include "physics/runtime/native_tu15_object_tick_systems.hpp"
#include <cstddef>
#include <cstdint>

namespace halo2::native_character_placement_lookup {
using native_object_update::at;

inline constexpr std::uint32_t tag_instances_global = 0x4f0414u;
inline constexpr std::uint32_t tag_instance_def_offset = 0x8u;
inline constexpr std::uint32_t invalid_datum = 0xffffffffu;

struct CharacterTagLayout {
    std::uint8_t pad0[0x8u];
    std::uint32_t parent_character_datum;
    std::uint8_t pad1[0x38u];
    std::uint32_t placement_settings_count;
    std::uint32_t placement_settings_ptr;
};
static_assert(offsetof(CharacterTagLayout, parent_character_datum) == 0x8u);
static_assert(offsetof(CharacterTagLayout, placement_settings_count) == 0x44u);
static_assert(offsetof(CharacterTagLayout, placement_settings_ptr) == 0x48u);

namespace character_placement_lookup {
enum class Access {
    tag_instances_ptr,
    character_def_ptr,
    settings_count,
    parent_datum,
    settings_ptr,
};

enum class Outcome {
    invalid_entry,
    found_direct,
    found_parent,
    exhausted_none,
};

template<class Memory, class Frame>
Outcome find(Memory &memory, Frame &frame, std::uint32_t char_datum) {
    using enum Access;
    frame.zero_eax();
    if (frame.is_invalid_datum(char_datum)) {
        return Outcome::invalid_entry;
    }
    const std::uint32_t instances = memory.load32(tag_instances_ptr, tag_instances_global);
    frame.push_esi();
    std::uint32_t cur = char_datum;
    bool walked = false;
    for (;;) {
        const std::uint32_t tag_off = frame.tag_offset(cur);
        const std::uint32_t def = memory.load32(character_def_ptr, tag_off + instances + tag_instance_def_offset);
        const std::uint32_t count = memory.load32(settings_count, at(def, offsetof(CharacterTagLayout, placement_settings_count)));
        if (frame.is_positive(count)) {
            (void)memory.load32(settings_ptr, at(def, offsetof(CharacterTagLayout, placement_settings_ptr)));
            frame.pop_esi_found();
            return walked ? Outcome::found_parent : Outcome::found_direct;
        }
        cur = memory.load32(parent_datum, at(def, offsetof(CharacterTagLayout, parent_character_datum)));
        if (frame.is_invalid_datum(cur)) {
            frame.pop_esi_exhausted();
            return Outcome::exhausted_none;
        }
        walked = true;
    }
}
} // namespace character_placement_lookup
} // namespace halo2::native_character_placement_lookup
