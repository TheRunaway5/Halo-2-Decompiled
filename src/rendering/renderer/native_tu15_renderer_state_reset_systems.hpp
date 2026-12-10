#pragma once
// Native TU1.5 renderer state reset (16AF0).
// Releases any active shader object via 0x188E0, clears the seven state fields
// at +0x0C..+0x24, resets primary/secondary handles (+0x00, +0x40) to -1, and
// resets four texture/shader stage slots (+0x1320/+0x1330, +0x1360/+0x1370,
// +0x13A0/+0x13B0, +0x13E0/+0x13F0) to -1 and the global default float at
// 0x46A0E4.
#include <cstddef>
#include <cstdint>

namespace halo2::native_renderer_state_reset {

inline constexpr std::uint32_t shader_release_offset = 0x11cu;
inline constexpr std::uint32_t shader_release_target = 0x188e0u;
inline constexpr std::uint32_t stage_default_float_global = 0x46a0e4u;
inline constexpr std::uint32_t invalid_handle = 0xffffffffu;
inline constexpr std::uint32_t stage_count = 4u;
inline constexpr std::uint32_t stage_stride = 0x40u;

struct RendererStateLayout {
    std::uint32_t primary_handle;       // +0x00
    std::byte pad_04[0x8];
    std::uint32_t cleared_fields[7];    // +0x0c..+0x24 (slot 6 is active_shader)
    std::byte pad_28[0x18];
    std::uint32_t secondary_handle;     // +0x40
    std::byte pad_44[0x12dc];
    std::uint32_t stage0_handle;        // +0x1320
    std::byte pad_1324[0xc];
    std::uint32_t stage0_param_bits;    // +0x1330
};
static_assert(offsetof(RendererStateLayout, primary_handle) == 0x0u);
static_assert(offsetof(RendererStateLayout, cleared_fields) == 0xcu);
static_assert(offsetof(RendererStateLayout, cleared_fields) + 6u * 4u == 0x24u);
static_assert(offsetof(RendererStateLayout, secondary_handle) == 0x40u);
static_assert(offsetof(RendererStateLayout, stage0_handle) == 0x1320u);
static_assert(offsetof(RendererStateLayout, stage0_param_bits) == 0x1330u);

inline constexpr std::uint32_t active_shader_offset = 0x24u;

inline std::uint32_t at(std::uint32_t base, std::uint32_t offset) { return base + offset; }

struct renderer_state_reset {
    enum class Access : unsigned {
        active_shader_read,
        stage_default_float_read,
        clear_0c,
        clear_10,
        clear_14,
        clear_18,
        clear_1c,
        clear_20,
        clear_24,
        primary_handle_write,
        secondary_handle_write,
        stage0_handle_write,
        stage0_param_write,
        stage1_handle_write,
        stage1_param_write,
        stage2_handle_write,
        stage2_param_write,
        stage3_handle_write,
        stage3_param_write,
    };

    enum class Outcome : unsigned {
        no_active_shader,
        released_active_shader,
    };

    struct Kept {
        std::uint32_t state_ptr;
        std::uint32_t zero_val;
    };

    template<class Memory, class Frame>
    static Outcome reset(Memory &memory, Frame &frame, std::uint32_t state_ptr) {
        using enum Access;

        const std::uint32_t active_shader =
            memory.load32(active_shader_read, at(state_ptr, active_shader_offset));
        Kept kept{state_ptr, frame.save_and_zero_edi()};
        const bool has_shader = frame.cmp_shader_nonzero(active_shader, kept.zero_val);
        if (has_shader) {
            frame.call_shader_release(active_shader, kept);
        }

        const std::uint32_t stage_param = memory.load32(stage_default_float_read, stage_default_float_global);
        constexpr Access clear_sites[7]{
            clear_0c, clear_10, clear_14, clear_18, clear_1c, clear_20, clear_24,
        };
        for (std::uint32_t i = 0u; i < 7u; ++i) {
            memory.store32(clear_sites[i], at(kept.state_ptr, offsetof(RendererStateLayout, cleared_fields) + i * 4u),
                           kept.zero_val);
        }

        const std::uint32_t invalid = frame.set_eax_invalid();
        memory.store32(primary_handle_write, at(kept.state_ptr, offsetof(RendererStateLayout, primary_handle)), invalid);
        memory.store32(secondary_handle_write, at(kept.state_ptr, offsetof(RendererStateLayout, secondary_handle)), invalid);

        constexpr Access stage_handle_sites[stage_count]{
            stage0_handle_write, stage1_handle_write, stage2_handle_write, stage3_handle_write,
        };
        constexpr Access stage_param_sites[stage_count]{
            stage0_param_write, stage1_param_write, stage2_param_write, stage3_param_write,
        };
        for (std::uint32_t i = 0u; i < stage_count; ++i) {
            const std::uint32_t base_off = i * stage_stride;
            memory.store32(stage_handle_sites[i],
                           at(kept.state_ptr, offsetof(RendererStateLayout, stage0_handle) + base_off), invalid);
            memory.store32(stage_param_sites[i],
                           at(kept.state_ptr, offsetof(RendererStateLayout, stage0_param_bits) + base_off), stage_param);
        }

        frame.close_frame();
        return has_shader ? Outcome::released_active_shader : Outcome::no_active_shader;
    }
};

} // namespace halo2::native_renderer_state_reset
