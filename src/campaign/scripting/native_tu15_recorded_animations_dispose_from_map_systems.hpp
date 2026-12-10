#pragma once
// Native TU1.5 recorded animations map-dispose helper (203610).
// Marks the recorded animations data_array header (0x5021FC) invalid (+0x29 = 0).
#include <cstddef>
#include <cstdint>

namespace halo2::native_recorded_animations_dispose_from_map {

inline constexpr std::uint32_t recorded_animations_global = 0x5021fcu;

struct DataArrayHeaderLayout {
    std::byte pad_00[0x29u];
    std::uint8_t valid; // +0x29
};
static_assert(offsetof(DataArrayHeaderLayout, valid) == 0x29u);

inline std::uint32_t at(std::uint32_t base, std::uint32_t offset) { return base + offset; }

struct recorded_animations_dispose_from_map {
    enum class Access : unsigned {
        header_ptr_read,
        valid_flag_write,
    };

    enum class Outcome : unsigned {
        disposed,
    };

    template<class Memory, class Frame>
    static Outcome run(Memory &memory, Frame &frame) {
        using enum Access;
        const std::uint32_t header = memory.load32(header_ptr_read, recorded_animations_global);
        memory.store8(valid_flag_write, at(header, offsetof(DataArrayHeaderLayout, valid)), 0u);
        frame.finish();
        return Outcome::disposed;
    }
};

} // namespace halo2::native_recorded_animations_dispose_from_map
