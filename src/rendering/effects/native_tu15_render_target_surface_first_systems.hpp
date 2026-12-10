#pragma once
// Native TU1.5 render-target primary surface descriptor getter (1DCD0).
// Looks up entry EAX in the 0x98-byte render-target table at 0x4C1378; if
// allocated ([+0x88]!=0), enabled ([+0x95]==0), and surface_count ([+0x78])>0,
// returns entry + 0x18; otherwise returns 0.
#include <cstddef>
#include <cstdint>

namespace halo2::native_render_target_surface_first {

inline constexpr std::uint32_t target_table_base = 0x4c1378u;
inline constexpr std::uint32_t target_entry_stride = 0x98u;

struct RenderTargetEntryLayout {
    std::uint8_t pad_00[0x18];
    std::uint8_t first_surface[0x60]; // +0x18
    std::int32_t surface_count;       // +0x78
    std::uint8_t pad_7c[0x0c];
    std::uint32_t handle;             // +0x88
    std::uint8_t pad_8c[0x09];
    std::uint8_t disabled;            // +0x95
    std::uint8_t pad_96[0x02];
};
static_assert(sizeof(RenderTargetEntryLayout) == target_entry_stride);
static_assert(offsetof(RenderTargetEntryLayout, first_surface) == 0x18u);
static_assert(offsetof(RenderTargetEntryLayout, surface_count) == 0x78u);
static_assert(offsetof(RenderTargetEntryLayout, handle) == 0x88u);
static_assert(offsetof(RenderTargetEntryLayout, disabled) == 0x95u);

inline std::uint32_t at(std::uint32_t base, std::uint32_t offset) { return base + offset; }

struct render_target_surface_first {
    enum class Access : unsigned {
        handle_read,
        disabled_read,
        surface_count_read,
    };

    enum class Outcome : unsigned {
        null_handle,
        disabled,
        nonpositive_count,
        surface_found,
    };

    template<class Memory, class Frame>
    static Outcome run(Memory &memory, Frame &frame, std::uint32_t target_index) {
        using enum Access;

        const std::uint32_t entry = frame.compute_entry(target_index);
        const std::uint32_t handle = memory.load32(handle_read, at(entry, offsetof(RenderTargetEntryLayout, handle)));
        frame.zero_eax();
        if (!frame.test_handle_nonzero(handle)) {
            frame.finish_null();
            return Outcome::null_handle;
        }
        const std::uint32_t dis = memory.load8(disabled_read, at(entry, offsetof(RenderTargetEntryLayout, disabled)));
        if (!frame.test_disabled_zero(dis)) {
            frame.finish_null();
            return Outcome::disabled;
        }
        const std::uint32_t cnt = memory.load32(
            surface_count_read, at(entry, offsetof(RenderTargetEntryLayout, surface_count)));
        if (!frame.test_count_positive(cnt)) {
            frame.finish_null();
            return Outcome::nonpositive_count;
        }
        frame.finish_found(at(entry, offsetof(RenderTargetEntryLayout, first_surface)));
        return Outcome::surface_found;
    }
};

} // namespace halo2::native_render_target_surface_first
