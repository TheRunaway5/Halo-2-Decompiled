#pragma once
// Native TU1.5 sound tag extra-info pointer lookup (18FF60).
// Validates that ECX is a non-sentinel 'snd!' tag datum in tag_instances
// (0x4F0414), reads sound_def->extra_info_index (+0x0D), and if != 0xFF
// returns sound_gestalt (0x52D664)->extra_infos (+0x34) + int8(idx) * 0x34.
#include <cstddef>
#include <cstdint>

namespace halo2::native_sound_tag_extra_info {

inline constexpr std::uint32_t tag_instances_global = 0x4f0414u;
inline constexpr std::uint32_t sound_gestalt_global = 0x52d664u;
inline constexpr std::uint32_t invalid_datum = 0xffffffffu;
inline constexpr std::uint32_t sound_group_tag = 0x736e6421u; // 'snd!'
inline constexpr std::uint32_t invalid_extra_index = 0xffu;
inline constexpr std::uint32_t extra_info_stride = 0x34u;

struct TagInstanceLayout {
    std::uint32_t group_tag;      // +0x00
    std::uint32_t datum_handle;   // +0x04
    std::uint32_t definition_ptr; // +0x08
    std::uint32_t pad_0c;
};
static_assert(offsetof(TagInstanceLayout, group_tag) == 0x00u);
static_assert(offsetof(TagInstanceLayout, definition_ptr) == 0x08u);
static_assert(sizeof(TagInstanceLayout) == 0x10u);

struct SoundDefinitionLayout {
    std::byte pad_00[0x0du];
    std::uint8_t extra_info_index; // +0x0D
};
static_assert(offsetof(SoundDefinitionLayout, extra_info_index) == 0x0du);

struct SoundGestaltLayout {
    std::byte pad_00[0x34u];
    std::uint32_t extra_infos_data; // +0x34
};
static_assert(offsetof(SoundGestaltLayout, extra_infos_data) == 0x34u);

inline std::uint32_t widen8(std::uint32_t raw) {
    return static_cast<std::uint32_t>(static_cast<std::int32_t>(static_cast<std::int8_t>(raw & 0xffu)));
}
inline std::uint32_t widen16(std::uint32_t raw) {
    return static_cast<std::uint32_t>(static_cast<std::int32_t>(static_cast<std::int16_t>(raw & 0xffffu)));
}
inline std::uint32_t at(std::uint32_t base, std::uint32_t offset) { return base + offset; }

struct sound_tag_extra_info {
    enum class Access : unsigned {
        tag_instances_ptr,
        group_tag_read,
        sound_def_ptr_read,
        extra_index_read,
        gestalt_ptr_read,
        extra_infos_data_read,
    };

    enum class Outcome : unsigned {
        invalid_datum_result,
        not_sound_tag,
        no_extra_info,
        extra_info_found,
    };

    template<class Memory, class Frame>
    static Outcome run(Memory &memory, Frame &frame, std::uint32_t tag_datum) {
        using enum Access;

        if (frame.zero_eax_and_is_invalid(tag_datum)) {
            frame.finish_common();
            return Outcome::invalid_datum_result;
        }

        const std::uint32_t tags = memory.load32(tag_instances_ptr, tag_instances_global);
        const std::uint32_t signed_off = frame.push_esi_and_signed_tag_off(tag_datum);
        const std::uint32_t group = memory.load32(group_tag_read, tags + signed_off);
        if (!frame.check_group_and_pop_esi(group)) {
            frame.finish_common();
            return Outcome::not_sound_tag;
        }

        const std::uint32_t tag_off = frame.unsigned_tag_off(tag_datum);
        const std::uint32_t def = memory.load32(
            sound_def_ptr_read, tags + tag_off + offsetof(TagInstanceLayout, definition_ptr));
        const std::uint32_t idx_byte = memory.load8(
            extra_index_read, at(def, offsetof(SoundDefinitionLayout, extra_info_index)));
        if (frame.is_invalid_extra_index(idx_byte)) {
            frame.finish_zero_early();
            return Outcome::no_extra_info;
        }

        const std::uint32_t gestalt = memory.load32(gestalt_ptr_read, sound_gestalt_global);
        const std::uint32_t data = memory.load32(
            extra_infos_data_read, at(gestalt, offsetof(SoundGestaltLayout, extra_infos_data)));
        frame.compute_entry_ptr(idx_byte, data);
        frame.finish_common();
        return Outcome::extra_info_found;
    }
};

} // namespace halo2::native_sound_tag_extra_info
