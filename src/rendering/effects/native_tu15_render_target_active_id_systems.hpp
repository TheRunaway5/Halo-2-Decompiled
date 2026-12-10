#pragma once
// Native TU1.5 active primary render-target selector (25940).
// Returns 0x14 if render-target slot 20 is allocated and enabled, else 0x12 if
// slot 18 is allocated and enabled, else 0xFFFFFFFF (-1).
#include <cstdint>

namespace halo2::native_render_target_active_id {

inline constexpr std::uint32_t target_table_base = 0x4c1378u;
inline constexpr std::uint32_t target_entry_stride = 0x98u;
inline constexpr std::uint32_t target_20_index = 0x14u;
inline constexpr std::uint32_t target_18_index = 0x12u;
inline constexpr std::uint32_t target_20_handle_global = 0x4c1fe0u;
inline constexpr std::uint32_t target_20_disabled_global = 0x4c1fedu;
inline constexpr std::uint32_t target_18_handle_global = 0x4c1eb0u;
inline constexpr std::uint32_t target_18_disabled_global = 0x4c1ebdu;
inline constexpr std::uint32_t invalid_target_id = 0xffffffffu;

static_assert(target_20_handle_global == target_table_base + target_20_index * target_entry_stride + 0x88u);
static_assert(target_20_disabled_global == target_table_base + target_20_index * target_entry_stride + 0x95u);
static_assert(target_18_handle_global == target_table_base + target_18_index * target_entry_stride + 0x88u);
static_assert(target_18_disabled_global == target_table_base + target_18_index * target_entry_stride + 0x95u);

struct render_target_active_id {
    enum class Access : unsigned {
        target20_handle_read,
        target20_disabled_read,
        target18_handle_read,
        target18_disabled_read,
    };

    enum class Outcome : unsigned {
        selected_20,
        selected_18,
        none_active,
    };

    template<class Memory, class Frame>
    static Outcome run(Memory &memory, Frame &frame) {
        using enum Access;

        const std::uint32_t h20 = memory.load32(target20_handle_read, target_20_handle_global);
        frame.init_default_invalid();
        if (frame.test_dword_nonzero(h20)) {
            const std::uint32_t dis20 = memory.load8(target20_disabled_read, target_20_disabled_global);
            if (frame.test_byte_zero(dis20)) {
                frame.finish_selected_20();
                return Outcome::selected_20;
            }
        }

        const std::uint32_t h18 = memory.load32(target18_handle_read, target_18_handle_global);
        if (frame.test_dword_nonzero(h18)) {
            const std::uint32_t dis18 = memory.load8(target18_disabled_read, target_18_disabled_global);
            if (frame.test_byte_zero(dis18)) {
                frame.finish_selected_18();
                return Outcome::selected_18;
            }
        }

        frame.finish_none();
        return Outcome::none_active;
    }
};

} // namespace halo2::native_render_target_active_id
