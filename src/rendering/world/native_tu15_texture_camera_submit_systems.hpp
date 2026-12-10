#pragma once
// Native game logic for TU1.5 texture-camera render-window submission (2B9F0).
// Publishes the active texture camera and view globals, invokes scene frustum
// and first-person/camera setup, packs a 0x298-byte render-window packet onto
// the render-window stack (0x4918F0), and executes either the alternate
// deferred pass (when [0x4F5A64] != 0) or the full standard render pipeline.
#include <cstddef>
#include <cstdint>

namespace halo2::native_texture_camera_submit {

namespace globals {
inline constexpr std::uint32_t active_camera_copy = 0x4c65c0u;
inline constexpr std::uint32_t active_frustum = 0x4c6634u;
inline constexpr std::uint32_t window_index = 0x4c66f4u;
inline constexpr std::uint32_t render_mode = 0x4c66f8u;
inline constexpr std::uint32_t render_aux = 0x4c66fcu;
inline constexpr std::uint32_t window_flags = 0x4c6700u;
inline constexpr std::uint32_t viewport_target = 0x4c6704u;
inline constexpr std::uint32_t flag_4c6708 = 0x4c6708u;
inline constexpr std::uint32_t flag_4c6709 = 0x4c6709u;
inline constexpr std::uint32_t param_4c670c = 0x4c670cu;
inline constexpr std::uint32_t view_block = 0x4c6710u;
inline constexpr std::uint32_t view_dirty_flag = 0x4c6830u;
inline constexpr std::uint32_t submit_counter = 0x4c6858u;
inline constexpr std::uint32_t window_stack_depth = 0x47357cu;
inline constexpr std::uint32_t window_stack_base = 0x4918f0u;
inline constexpr std::uint32_t alternate_render_flag = 0x4f5a64u;
inline constexpr std::uint32_t render_clear_a = 0x4f2d78u;
inline constexpr std::uint32_t render_clear_b = 0x4f5bb0u;
inline constexpr std::uint32_t render_context_ptr = 0x4f5b38u;
inline constexpr std::uint32_t render_callback_slot = 0x4f5b3cu;
inline constexpr std::uint32_t render_callback_fn = 0x159660u;
} // namespace globals

inline constexpr std::uint32_t camera_dwords = 0x1du;
inline constexpr std::uint32_t view_dwords = 0x48u;
inline constexpr std::uint32_t window_packet_dwords = 0xa6u;
inline constexpr std::uint32_t window_packet_bytes = 0x298u;
inline constexpr std::uint32_t camera_tail_offset = 0x30u;
inline constexpr std::uint16_t packet_version = 2u;

// Stack argument offsets relative to the active frame base (ESP after saving
// EBX, EBP, ESI, EDI below the 0x298-byte local packet).
namespace arg_offset {
inline constexpr std::uint32_t window_index = 0x2acu;
inline constexpr std::uint32_t camera_override = 0x2b0u;
inline constexpr std::uint32_t window_flag_17 = 0x2b4u;
inline constexpr std::uint32_t window_flags = 0x2b8u;
inline constexpr std::uint32_t flag_4c6708 = 0x2bcu;
inline constexpr std::uint32_t frustum_param = 0x2c0u;
inline constexpr std::uint32_t field_12 = 0x2c4u;
inline constexpr std::uint32_t render_mode = 0x2c8u;
inline constexpr std::uint32_t render_aux = 0x2ccu;
inline constexpr std::uint32_t flag_4c6709 = 0x2d0u;
inline constexpr std::uint32_t param_4c670c = 0x2d4u;
inline constexpr std::uint32_t source_view = 0x2d8u;
inline constexpr std::uint32_t field_16 = 0x2dcu;
inline constexpr std::uint32_t field_14 = 0x2e0u;
inline constexpr std::uint32_t field_2a0 = 0x2e4u;
inline constexpr std::uint32_t field_2a4 = 0x2e8u;
} // namespace arg_offset

// Local packet offsets relative to the active frame base (packet starts at +0x10).
namespace packet_offset {
inline constexpr std::uint32_t base = 0x10u;
inline constexpr std::uint32_t window_index_16 = 0x10u;
inline constexpr std::uint32_t field_12 = 0x12u;
inline constexpr std::uint32_t field_14 = 0x14u;
inline constexpr std::uint32_t field_16 = 0x16u;
inline constexpr std::uint32_t field_17 = 0x17u;
inline constexpr std::uint32_t version = 0x18u;
inline constexpr std::uint32_t view_bounds_0 = 0x1cu;
inline constexpr std::uint32_t view_bounds_1 = 0x20u;
inline constexpr std::uint32_t view_bounds_2 = 0x24u;
inline constexpr std::uint32_t camera = 0x28u;
inline constexpr std::uint32_t frustum = 0x9cu;
inline constexpr std::uint32_t view_block = 0x15cu;
inline constexpr std::uint32_t active_flag = 0x27cu;
inline constexpr std::uint32_t extra_0 = 0x280u;
inline constexpr std::uint32_t extra_1 = 0x284u;
inline constexpr std::uint32_t extra_2 = 0x288u;
inline constexpr std::uint32_t extra_3 = 0x28cu;
inline constexpr std::uint32_t extra_4 = 0x290u;
inline constexpr std::uint32_t extra_5 = 0x294u;
inline constexpr std::uint32_t field_2a0 = 0x2a0u;
inline constexpr std::uint32_t field_2a4 = 0x2a4u;
} // namespace packet_offset

enum class Access : unsigned {
    arg_camera_override_entry,
    arg_extra_params_entry,
    camera_override_fallback_store,
    arg_window_index,
    submit_counter_load,
    arg_source_view,
    global_window_index_store,
    arg_window_flags,
    global_viewport_target_store,
    arg_flag_4c6708,
    global_window_flags_store,
    arg_render_mode,
    global_flag_4c6708_store,
    arg_render_aux,
    global_render_mode_store,
    arg_flag_4c6709,
    global_render_aux_store,
    arg_param_4c670c,
    submit_counter_store,
    global_flag_4c6709_store,
    global_param_4c670c_store,
    arg_frustum_param_0,
    view_dirty_clear,
    arg_camera_ptr_reload,
    arg_frustum_param_1,
    arg_field_16,
    arg_field_12,
    arg_window_index_16,
    arg_window_flag_17,
    packet_field_16_store,
    arg_source_view_reload,
    packet_field_12_store,
    arg_field_14,
    packet_window_index_store,
    view_bounds_0_load,
    packet_field_14_store,
    view_bounds_1_load,
    view_bounds_2_load,
    packet_view_bounds_2_store,
    packet_view_bounds_0_store,
    extra_0_load,
    packet_view_bounds_1_store,
    extra_1_load,
    packet_field_17_store,
    packet_version_store,
    extra_2_load,
    packet_extra_0_store,
    extra_3_load,
    packet_extra_1_store,
    extra_4_load,
    packet_extra_2_store,
    extra_5_load,
    packet_active_flag_store,
    packet_extra_3_store,
    packet_extra_4_store,
    arg_field_2a4,
    arg_field_2a0,
    packet_field_2a4_store,
    window_stack_depth_load,
    window_stack_depth_store,
    packet_extra_5_store,
    packet_field_2a0_store,
    alternate_render_flag_load,
    render_clear_a_store,
    render_clear_b_store,
    render_callback_store,
    arg_render_mode_reload,
    global_render_mode_check,
    arg_camera_ptr_final,
    arg_render_aux_final,
    count,
};

template<class Memory, class Frame>
void run(Memory &memory, Frame &frame) {
    using enum Access;

    const std::uint32_t entry_camera = frame.entry_camera();
    const std::uint32_t entry_viewport = frame.entry_viewport();
    const std::uint32_t camera_override = frame.open_frame();

    if (camera_override == 0u) {
        frame.note_use_entry_camera();
        memory.store32(camera_override_fallback_store, frame.slot(arg_offset::camera_override), entry_camera);
    } else {
        frame.note_keep_override_camera();
    }

    // Publish frame-global texture-camera view parameters.
    const std::uint32_t win_index = memory.load32(arg_window_index, frame.slot(arg_offset::window_index));
    const std::uint32_t prev_counter = memory.load32(submit_counter_load, globals::submit_counter);
    const std::uint32_t source_view = memory.load32(arg_source_view, frame.slot(arg_offset::source_view));
    memory.store32(global_window_index_store, globals::window_index, win_index);

    const std::uint32_t win_flags = memory.load32(arg_window_flags, frame.slot(arg_offset::window_flags));
    memory.store32(global_viewport_target_store, globals::viewport_target, entry_viewport);
    const std::uint32_t flag_08 = memory.load8(arg_flag_4c6708, frame.slot(arg_offset::flag_4c6708));
    memory.store32(global_window_flags_store, globals::window_flags, win_flags);

    const std::uint32_t mode = memory.load32(arg_render_mode, frame.slot(arg_offset::render_mode));
    memory.store8(global_flag_4c6708_store, globals::flag_4c6708, flag_08);
    const std::uint32_t aux = memory.load32(arg_render_aux, frame.slot(arg_offset::render_aux));
    memory.store32(global_render_mode_store, globals::render_mode, mode);

    const std::uint32_t flag_09 = memory.load8(arg_flag_4c6709, frame.slot(arg_offset::flag_4c6709));
    const std::uint32_t next_counter = frame.increment_counter(prev_counter);
    memory.store32(global_render_aux_store, globals::render_aux, aux);
    const std::uint32_t param_0c = memory.load32(arg_param_4c670c, frame.slot(arg_offset::param_4c670c));
    memory.store32(submit_counter_store, globals::submit_counter, next_counter);
    memory.store8(global_flag_4c6709_store, globals::flag_4c6709, flag_09);
    memory.store32(global_param_4c670c_store, globals::param_4c670c, param_0c);
    (void)memory.load32(arg_frustum_param_0, frame.slot(arg_offset::frustum_param));

    // Copy active view block and primary camera into globals, then compute frustum and scene prep.
    frame.copy_dwords(0x2ba96u, source_view, globals::view_block, view_dwords);
    frame.set_esi(entry_camera);
    memory.store8(view_dirty_clear, globals::view_dirty_flag, 0u);
    frame.copy_dwords(0x2baabu, entry_camera, globals::active_camera_copy, camera_dwords);
    frame.setup_global_frustum();
    frame.call_first_person_unit();
    frame.call_camera_setup();
    frame.call_scene_pre_render();

    // Build the 0x298-byte local render-window packet and compute its frustum.
    const std::uint32_t active_camera = memory.load32(arg_camera_ptr_reload, frame.slot(arg_offset::camera_override));
    (void)memory.load32(arg_frustum_param_1, frame.slot(arg_offset::frustum_param));
    frame.zero_packet();
    frame.copy_dwords(0x2baefu, active_camera, frame.slot(packet_offset::camera), camera_dwords);
    frame.setup_local_frustum();

    // Populate packet metadata, view bounds, view block copy, and extra light parameters.
    const std::uint32_t f16 = memory.load8(arg_field_16, frame.slot(arg_offset::field_16));
    const std::uint32_t f12 = memory.load16(arg_field_12, frame.slot(arg_offset::field_12));
    const std::uint32_t win_idx16 = memory.load16(arg_window_index_16, frame.slot(arg_offset::window_index));
    const std::uint32_t f17 = memory.load8(arg_window_flag_17, frame.slot(arg_offset::window_flag_17));
    memory.store8(packet_field_16_store, frame.slot(packet_offset::field_16), f16);

    const std::uint32_t view_ptr = memory.load32(arg_source_view_reload, frame.slot(arg_offset::source_view));
    const std::uint32_t bounds_ptr = frame.add_ecx(view_ptr, 4u);
    memory.store16(packet_field_12_store, frame.slot(packet_offset::field_12), f12);
    const std::uint32_t f14 = memory.load16(arg_field_14, frame.slot(arg_offset::field_14));
    memory.store16(packet_window_index_store, frame.slot(packet_offset::window_index_16), win_idx16);

    const std::uint32_t b0 = memory.load32(view_bounds_0_load, bounds_ptr + 0x00u);
    memory.store16(packet_field_14_store, frame.slot(packet_offset::field_14), f14);
    const std::uint32_t b1 = memory.load32(view_bounds_1_load, bounds_ptr + 0x04u);
    const std::uint32_t b2 = memory.load32(view_bounds_2_load, bounds_ptr + 0x08u);
    memory.store32(packet_view_bounds_2_store, frame.slot(packet_offset::view_bounds_2), b2);
    memory.store32(packet_view_bounds_0_store, frame.slot(packet_offset::view_bounds_0), b0);

    const std::uint32_t extra_params = frame.extra_params();
    const std::uint32_t e0 = memory.load32(extra_0_load, extra_params + 0x00u);
    memory.store32(packet_view_bounds_1_store, frame.slot(packet_offset::view_bounds_1), b1);
    const std::uint32_t e1 = memory.load32(extra_1_load, extra_params + 0x04u);

    frame.prepare_view_copy_regs();
    memory.store8(packet_field_17_store, frame.slot(packet_offset::field_17), f17);
    memory.store16(packet_version_store, frame.slot(packet_offset::version), packet_version);
    frame.copy_dwords_prepared(0x2bb7au);

    const std::uint32_t e2 = memory.load32(extra_2_load, extra_params + 0x08u);
    memory.store32(packet_extra_0_store, frame.slot(packet_offset::extra_0), e0);
    const std::uint32_t e3 = memory.load32(extra_3_load, extra_params + 0x0cu);
    memory.store32(packet_extra_1_store, frame.slot(packet_offset::extra_1), e1);
    const std::uint32_t e4 = memory.load32(extra_4_load, extra_params + 0x10u);
    memory.store32(packet_extra_2_store, frame.slot(packet_offset::extra_2), e2);
    const std::uint32_t e5 = memory.load32(extra_5_load, extra_params + 0x14u);
    memory.store8(packet_active_flag_store, frame.slot(packet_offset::active_flag), 1u);
    memory.store32(packet_extra_3_store, frame.slot(packet_offset::extra_3), e3);
    memory.store32(packet_extra_4_store, frame.slot(packet_offset::extra_4), e4);

    const std::uint32_t f2a4 = memory.load8(arg_field_2a4, frame.slot(arg_offset::field_2a4));
    const std::uint32_t f2a0 = memory.load32(arg_field_2a0, frame.slot(arg_offset::field_2a0));
    memory.store8(packet_field_2a4_store, frame.slot(packet_offset::field_2a4), f2a4);

    // Push the completed window packet onto the render-window stack and submit it.
    const std::uint32_t prev_depth = memory.load32(window_stack_depth_load, globals::window_stack_depth);
    const std::uint32_t next_depth = frame.increment_eax(prev_depth);
    memory.store32(window_stack_depth_store, globals::window_stack_depth, next_depth);
    const std::uint32_t slot_addr = frame.compute_window_slot(next_depth);
    memory.store32(packet_extra_5_store, frame.slot(packet_offset::extra_5), e5);
    frame.set_edi(slot_addr);
    memory.store32(packet_field_2a0_store, frame.slot(packet_offset::field_2a0), f2a0);
    frame.push_and_copy_window_packet(slot_addr);
    frame.call_submit_window();
    frame.call_prepare_window();

    // Dispatch alternate vs standard render pipeline.
    const std::uint32_t alt_flag = memory.load32(alternate_render_flag_load, globals::alternate_render_flag);
    if (frame.check_alternate_render(alt_flag)) {
        frame.call_alternate_render();
        frame.call_pop_window_alternate();
        frame.finish_alternate();
        return;
    }

    memory.store32(render_clear_a_store, globals::render_clear_a, 0u);
    memory.store32(render_clear_b_store, globals::render_clear_b, 0u);
    frame.call_render_begin();
    memory.store32(render_callback_store, globals::render_callback_slot, globals::render_callback_fn);
    frame.call_render_geometry_prep();
    (void)memory.load32(arg_render_mode_reload, frame.slot(arg_offset::render_mode));
    frame.call_render_mode_apply();
    frame.call_render_stage_a();
    frame.call_render_stage_b();
    frame.call_render_stage_c();

    const std::uint32_t live_mode = memory.load32(global_render_mode_check, globals::render_mode);
    if (frame.check_extra_pass(live_mode))
        frame.call_extra_pass();

    frame.call_render_stage_d();
    const std::uint32_t final_camera = memory.load32(arg_camera_ptr_final, frame.slot(arg_offset::camera_override));
    const std::uint32_t final_aux = memory.load32(arg_render_aux_final, frame.slot(arg_offset::render_aux));
    frame.call_render_finish(final_camera, final_aux);
    frame.call_pop_window_standard();
    frame.finish_standard();
}

} // namespace halo2::native_texture_camera_submit
