#pragma once
// Pure TU1.5 render camera stack pop and clear (13C00).
#include <cstddef>
#include <cstdint>

namespace halo2::native_texture_camera_pop_frame {

struct RenderCameraStackSlotLayout {
    std::int16_t view_type;
    std::uint8_t pad_02[0x16];
    std::uint32_t camera_block[0x1d];
    std::uint8_t pad_8c[0xc0];
    std::uint32_t render_state_block[0x48];
    std::uint8_t pad_26c[0x2c];
};
static_assert(offsetof(RenderCameraStackSlotLayout, view_type) == 0x0u);
static_assert(offsetof(RenderCameraStackSlotLayout, camera_block) == 0x18u);
static_assert(offsetof(RenderCameraStackSlotLayout, render_state_block) == 0x14cu);
static_assert(sizeof(RenderCameraStackSlotLayout) == 0x298u);

inline constexpr std::uint32_t render_stage_depth_addr = 0x4c686cu;
inline constexpr std::uint32_t camera_stack_top_addr = 0x47357cu;
inline constexpr std::uint32_t camera_stack_base_addr = 0x4918f0u;
inline constexpr std::uint32_t active_view_type_addr = 0x4c66f4u;
inline constexpr std::uint32_t active_render_state_addr = 0x4c6710u;
inline constexpr std::uint32_t active_camera_addr = 0x4c65c0u;
inline constexpr std::uint32_t active_frustum_addr = 0x4c6634u;
inline constexpr std::uint32_t slot_stride = sizeof(RenderCameraStackSlotLayout);
inline constexpr std::uint32_t frame_bytes = 0x10u;
inline constexpr std::uint32_t render_state_dwords = 0x48u;
inline constexpr std::uint32_t camera_dwords = 0x1du;
inline constexpr std::uint32_t clear_surface_target = 0x4040a0u;
inline constexpr std::uint32_t pop_camera_hook_target = 0x132b0u;
inline constexpr std::uint32_t compute_frustum_target = 0x2f950u;
inline constexpr std::uint32_t build_projection_target = 0x2fd70u;

enum class Access : unsigned {
    stage_depth_read,
    stack_top_read,
    stack_top_write,
    stack_top_reload,
    view_type_read,
    view_type_write,
};

struct Runtime {
    template<class Mem>
    static void run(Mem &mem) {
        const auto depth = mem.template read<4>(Access::stage_depth_read, render_stage_depth_addr);
        mem.alloc_frame(frame_bytes);
        if (mem.stage_exceeds_one(depth)) {
            mem.mark_stage_cleared();
            mem.clear_stage_surface();
        } else {
            mem.mark_stage_kept();
        }
        const auto raw_top = mem.template read<4>(Access::stack_top_read, camera_stack_top_addr);
        const auto next_top = mem.decrement_top(raw_top);
        mem.template write<4>(Access::stack_top_write, camera_stack_top_addr, next_top);
        if (mem.top_negative()) {
            mem.mark_stack_underflow();
        } else {
            mem.mark_stack_restored();
            const auto slot_addr = mem.prepare_pop_hook(next_top);
            mem.call_pop_hook(slot_addr);
            const auto cur_top = mem.template read<4>(Access::stack_top_reload, camera_stack_top_addr);
            const auto slot_off = mem.multiply_slot_offset(cur_top);
            const auto view_word = mem.template read<2>(Access::view_type_read, camera_stack_base_addr + slot_off);
            const auto view_type = mem.sign_extend_view(view_word);
            mem.template write<4>(Access::view_type_write, active_view_type_addr, view_type);
            mem.copy_render_state(camera_stack_base_addr + offsetof(RenderCameraStackSlotLayout, render_state_block) + slot_off);
            mem.copy_camera_block(camera_stack_base_addr + offsetof(RenderCameraStackSlotLayout, camera_block) + slot_off);
            mem.call_rebuild_frustum_and_projection();
            mem.restore_saved_regs();
        }
        mem.free_frame_and_return();
    }
};

} // namespace halo2::native_texture_camera_pop_frame
