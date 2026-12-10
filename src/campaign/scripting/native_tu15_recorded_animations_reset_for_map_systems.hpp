#pragma once
// Native TU1.5 recorded animations map-reset helper (2035F0).
// Marks the recorded animations data_array header (0x5021FC) valid (+0x29 = 1)
// and clears its entries via run_16e600.
#include <cstddef>
#include <cstdint>

namespace halo2::native_recorded_animations_reset_for_map {

inline constexpr std::uint32_t recorded_animations_global = 0x5021fcu;
inline constexpr std::uint32_t data_array_clear_target = 0x16e600u;

struct DataArrayHeaderLayout {
    std::byte pad_00[0x29u];
    std::uint8_t valid; // +0x29
};
static_assert(offsetof(DataArrayHeaderLayout, valid) == 0x29u);

inline std::uint32_t at(std::uint32_t base, std::uint32_t offset) { return base + offset; }

struct recorded_animations_reset_for_map {
    enum class Access : unsigned {
        header_ptr_read,
        valid_flag_write,
    };

    enum class Outcome : unsigned {
        reset_complete,
    };

    template<class Memory, class Frame>
    static Outcome run(Memory &memory, Frame &frame) {
        using enum Access;
        frame.push_esi();
        const std::uint32_t header = memory.load32(header_ptr_read, recorded_animations_global);
        memory.store8(valid_flag_write, at(header, offsetof(DataArrayHeaderLayout, valid)), 1u);
        frame.call_clear();
        frame.finish();
        return Outcome::reset_complete;
    }
};

} // namespace halo2::native_recorded_animations_reset_for_map
