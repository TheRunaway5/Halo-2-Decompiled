#pragma once
// Native TU1.5 sound definition extra-info pointer lookup (21FEB0).
// Reads sound_def->extra_info_index (+0x0D). Returns 0 when 0xFF, otherwise
// returns sound_gestalt (0x52D664)->extra_infos (+0x34) + int8(idx) * 0x34.
#include <cstddef>
#include <cstdint>

namespace halo2::native_sound_def_extra_info {

inline constexpr std::uint32_t sound_gestalt_global = 0x52d664u;
inline constexpr std::uint32_t invalid_extra_index = 0xffu;
inline constexpr std::uint32_t extra_info_stride = 0x34u;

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
inline std::uint32_t at(std::uint32_t base, std::uint32_t offset) { return base + offset; }

struct sound_def_extra_info {
    enum class Access : unsigned {
        extra_index_read,
        gestalt_ptr_read,
        extra_infos_data_read,
    };

    enum class Outcome : unsigned {
        no_extra_info,
        extra_info_found,
    };

    template<class Memory, class Frame>
    static Outcome run(Memory &memory, Frame &frame, std::uint32_t sound_def) {
        using enum Access;

        const std::uint32_t idx_byte = memory.load8(
            extra_index_read, at(sound_def, offsetof(SoundDefinitionLayout, extra_info_index)));
        if (frame.is_invalid_index(idx_byte)) {
            frame.finish_null();
            return Outcome::no_extra_info;
        }

        const std::uint32_t gestalt = memory.load32(gestalt_ptr_read, sound_gestalt_global);
        const std::uint32_t data = memory.load32(
            extra_infos_data_read, at(gestalt, offsetof(SoundGestaltLayout, extra_infos_data)));
        frame.finish_entry(idx_byte, data);
        return Outcome::extra_info_found;
    }
};

} // namespace halo2::native_sound_def_extra_info
