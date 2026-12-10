#pragma once
// Native TU1.5 D3D render-target and depth-stencil surface binder (1CD10).
// Compares requested (color=ESI, depth=EAX) against cached globals
// [0x52DFC4]/[0x52DFC8]; skips if unchanged, uses fast color-only rebind
// 0x401C10 if both old and new color surfaces are non-null with matching
// format/dimension fields (+0, +0xC, +0x10), otherwise calls full rebind
// 0x401950 and updates cached state. Returns AL = 1.
#include <cstddef>
#include <cstdint>

namespace halo2::native_render_target_bind {

inline constexpr std::uint32_t cached_color_global = 0x52dfc4u;
inline constexpr std::uint32_t cached_depth_global = 0x52dfc8u;
inline constexpr std::uint32_t cached_flag_global = 0x52dfccu;
inline constexpr std::uint32_t fast_rebind_target = 0x401c10u;
inline constexpr std::uint32_t full_rebind_target = 0x401950u;
inline constexpr std::uint32_t stack_cleanup_bytes = 4u;

struct D3DSurfaceDescLayout {
    std::uint32_t common;    // +0x00
    std::uint32_t data_04;   // +0x04
    std::uint32_t data_08;   // +0x08
    std::uint32_t format;    // +0x0C
    std::uint32_t size_info; // +0x10
};
static_assert(offsetof(D3DSurfaceDescLayout, common) == 0x00u);
static_assert(offsetof(D3DSurfaceDescLayout, format) == 0x0cu);
static_assert(offsetof(D3DSurfaceDescLayout, size_info) == 0x10u);

inline std::uint32_t at(std::uint32_t base, std::uint32_t offset) { return base + offset; }

struct render_target_bind {
    enum class Access : unsigned {
        cached_color_read,
        cached_depth_read,
        new_common_read,
        old_common_read,
        new_format_read,
        old_format_read,
        new_size_read,
        old_size_read,
        flag_arg_read,
        cached_color_write,
        cached_depth_write,
        cached_flag_write,
    };

    enum class Outcome : unsigned {
        already_bound,
        fast_rebind_compatible,
        full_rebind_null_surface,
        full_rebind_mismatch,
    };

    template<class Memory, class Frame>
    static Outcome run(Memory &memory, Frame &frame, std::uint32_t depth_surface, std::uint32_t color_surface) {
        using enum Access;

        frame.prologue(depth_surface);
        const std::uint32_t old_color = memory.load32(cached_color_read, cached_color_global);
        if (frame.cmp_equal(old_color, color_surface)) {
            const std::uint32_t old_depth = memory.load32(cached_depth_read, cached_depth_global);
            if (frame.cmp_equal(old_depth, depth_surface)) {
                frame.finish();
                return Outcome::already_bound;
            }
        }

        bool compatible = false;
        bool null_surface = false;
        if (!frame.test_nonzero(old_color) || !frame.test_nonzero(color_surface)) {
            null_surface = true;
        } else {
            const std::uint32_t nc = memory.load32(
                new_common_read, at(color_surface, offsetof(D3DSurfaceDescLayout, common)));
            const std::uint32_t oc = memory.load32(
                old_common_read, at(old_color, offsetof(D3DSurfaceDescLayout, common)));
            if (frame.cmp_equal(nc, oc)) {
                const std::uint32_t nf = memory.load32(
                    new_format_read, at(color_surface, offsetof(D3DSurfaceDescLayout, format)));
                const std::uint32_t of = memory.load32(
                    old_format_read, at(old_color, offsetof(D3DSurfaceDescLayout, format)));
                if (frame.cmp_equal(nf, of)) {
                    const std::uint32_t ns = memory.load32(
                        new_size_read, at(color_surface, offsetof(D3DSurfaceDescLayout, size_info)));
                    const std::uint32_t os = memory.load32(
                        old_size_read, at(old_color, offsetof(D3DSurfaceDescLayout, size_info)));
                    if (frame.cmp_equal(ns, os)) {
                        compatible = true;
                    }
                }
            }
        }

        if (compatible) {
            frame.call_fast_rebind(color_surface);
        } else {
            frame.call_full_rebind(depth_surface, color_surface);
        }

        const std::uint32_t flag_byte = memory.load8(flag_arg_read, frame.flag_arg_addr());
        memory.store32(cached_color_write, cached_color_global, color_surface);
        memory.store32(cached_depth_write, cached_depth_global, depth_surface);
        memory.store8(cached_flag_write, cached_flag_global, flag_byte & 0xffu);

        frame.finish();
        if (compatible) return Outcome::fast_rebind_compatible;
        return null_surface ? Outcome::full_rebind_null_surface : Outcome::full_rebind_mismatch;
    }
};

} // namespace halo2::native_render_target_bind
