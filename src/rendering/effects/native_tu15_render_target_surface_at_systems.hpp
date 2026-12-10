#pragma once
// Native TU1.5 render-target indexed surface descriptor getter (1DD00).
// Looks up entry EAX in the 0x98-byte render-target table at 0x4C1378 and
// surface EDX; if allocated, enabled, and 0 <= EDX < surface_count, returns
// entry + 0x18 + EDX * 0x18; otherwise returns 0.
#include <cstddef>
#include <cstdint>

namespace halo2::native_render_target_surface_at {

inline constexpr std::uint32_t target_table_base = 0x4c1378u;
inline constexpr std::uint32_t target_entry_stride = 0x98u;
inline constexpr std::uint32_t surface_stride = 0x18u;

struct RenderTargetEntryLayout {
    std::uint8_t pad_00[0x18];
    std::uint8_t surfaces[0x60]; // +0x18 (4 * 0x18)
    std::int32_t surface_count;  // +0x78
    std::uint8_t pad_7c[0x0c];
    std::uint32_t handle;        // +0x88
    std::uint8_t pad_8c[0x09];
    std::uint8_t disabled;       // +0x95
    std::uint8_t pad_96[0x02];
};
static_assert(sizeof(RenderTargetEntryLayout) == target_entry_stride);
static_assert(offsetof(RenderTargetEntryLayout, surfaces) == 0x18u);
static_assert(offsetof(RenderTargetEntryLayout, surface_count) == 0x78u);
static_assert(offsetof(RenderTargetEntryLayout, handle) == 0x88u);
static_assert(offsetof(RenderTargetEntryLayout, disabled) == 0x95u);

inline std::uint32_t at(std::uint32_t base, std::uint32_t offset) { return base + offset; }

struct render_target_surface_at {
    enum class Access : unsigned {
        handle_read,
        disabled_read,
        surface_count_read,
    };

    enum class Outcome : unsigned {
        null_handle,
        disabled,
        negative_index,
        index_out_of_range,
        surface_found,
    };

    template<class Memory, class Frame>
    static Outcome run(Memory &memory, Frame &frame, std::uint32_t target_index, std::uint32_t surface_index) {
        using enum Access;

        const std::uint32_t entry = frame.compute_entry_and_push_esi(target_index);
        const std::uint32_t handle = memory.load32(handle_read, at(entry, offsetof(RenderTargetEntryLayout, handle)));
        frame.zero_eax();
        if (!frame.test_handle_nonzero(handle)) {
            frame.finish_null();
            return Outcome::null_handle;
        }

        frame.push_ebx();
        const std::uint32_t dis = memory.load8(disabled_read, at(entry, offsetof(RenderTargetEntryLayout, disabled)));
        if (!frame.test_disabled_zero_and_pop_ebx(dis)) {
            frame.finish_null();
            return Outcome::disabled;
        }

        if (frame.is_negative_index(surface_index)) {
            frame.finish_null();
            return Outcome::negative_index;
        }

        const std::uint32_t cnt = memory.load32(
            surface_count_read, at(entry, offsetof(RenderTargetEntryLayout, surface_count)));
        if (!frame.index_below_count(surface_index, cnt)) {
            frame.finish_null();
            return Outcome::index_out_of_range;
        }

        frame.finish_found(entry, surface_index);
        return Outcome::surface_found;
    }
};

} // namespace halo2::native_render_target_surface_at
