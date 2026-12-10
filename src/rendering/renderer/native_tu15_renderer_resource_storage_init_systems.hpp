#pragma once
// Native TU1.5 renderer resource storage tables initializer (1D640).
// Clears resource tracking headers at 0x494338, 0x4BB33C..0x4BB34C, 0x4BB370,
// zero-fills the 0x9C00-dword primary resource table at 0x49433C and the
// 0x1800-dword secondary table at 0x4BB374, and marks storage initialized at
// 0x494330 = 1.
#include <cstdint>

namespace halo2::native_renderer_resource_storage_init {

inline constexpr std::uint32_t storage_initialized_global = 0x494330u;
inline constexpr std::uint32_t primary_count_global = 0x494338u;
inline constexpr std::uint32_t primary_table_base = 0x49433cu;
inline constexpr std::uint32_t primary_table_dwords = 0x9c00u;

inline constexpr std::uint32_t secondary_count_global = 0x4bb33cu;
inline constexpr std::uint32_t secondary_flag_40_global = 0x4bb340u;
inline constexpr std::uint32_t secondary_word_44_global = 0x4bb344u;
inline constexpr std::uint32_t secondary_word_48_global = 0x4bb348u;
inline constexpr std::uint32_t secondary_word_4c_global = 0x4bb34cu;
inline constexpr std::uint32_t secondary_word_70_global = 0x4bb370u;
inline constexpr std::uint32_t secondary_table_base = 0x4bb374u;
inline constexpr std::uint32_t secondary_table_dwords = 0x1800u;

struct renderer_resource_storage_init {
    enum class Access : unsigned {
        primary_count_write,
        secondary_count_write,
        primary_table_zero_write,
        secondary_flag_40_write,
        secondary_word_44_write,
        secondary_word_48_write,
        secondary_word_4c_write,
        secondary_word_70_write,
        secondary_table_zero_write,
        storage_initialized_write,
    };

    enum class Outcome : unsigned {
        initialized_forward,
        initialized_backward,
    };

    template<class Memory, class Frame>
    static Outcome run(Memory &memory, Frame &frame) {
        using enum Access;

        frame.prologue();
        memory.store32(primary_count_write, primary_count_global, 0u);
        memory.store32(secondary_count_write, secondary_count_global, 0u);

        const bool backward = frame.direction_backward();
        const std::uint32_t step = backward ? 0xfffffffcu : 4u;

        std::uint32_t primary_dst = frame.begin_primary_zero();
        for (std::uint32_t left = primary_table_dwords; left > 0u; --left) {
            memory.store32(primary_table_zero_write, primary_dst, 0u);
            primary_dst += step;
            frame.step_primary_stosd(primary_dst, left - 1u);
        }

        std::uint32_t secondary_dst = frame.setup_secondary_zero();
        memory.store8(secondary_flag_40_write, secondary_flag_40_global, 0u);
        memory.store32(secondary_word_44_write, secondary_word_44_global, 0u);
        memory.store32(secondary_word_48_write, secondary_word_48_global, 0u);
        memory.store32(secondary_word_4c_write, secondary_word_4c_global, 0u);
        memory.store32(secondary_word_70_write, secondary_word_70_global, 0u);

        for (std::uint32_t left = secondary_table_dwords; left > 0u; --left) {
            memory.store32(secondary_table_zero_write, secondary_dst, 0u);
            secondary_dst += step;
            frame.step_secondary_stosd(secondary_dst, left - 1u);
        }

        memory.store8(storage_initialized_write, storage_initialized_global, 1u);
        frame.finish();
        return backward ? Outcome::initialized_backward : Outcome::initialized_forward;
    }
};

} // namespace halo2::native_renderer_resource_storage_init
