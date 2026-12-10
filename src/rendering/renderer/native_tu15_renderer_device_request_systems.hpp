#pragma once
// Native TU1.5 renderer D3D device create/reset request (128A0).
// Copies the 3-dword DisplayModeRequest into globals 0x4922E8..0x4922F0, builds
// a 0x44-byte D3DPRESENT_PARAMETERS struct on the stack from display bounds
// (0x4922AA..0x4922B0), present interval mode (0/1/2/default), and refresh rate
// (0x4922E0), calls Direct3D_CreateDevice (0x3FF320) or D3DDevice_Reset
// (0x4018A0) on 0x515E90, and on success copies 0x35 dwords from 0x48C7F8 to
// 0x491508, clamps 0x4922EC to [0..5] (else 3), resets 0x473568/0x47356C to -1,
// and publishes device-ready flag 0x515E9C = 1.
#include <cstddef>
#include <cstdint>

namespace halo2::native_renderer_device_request {

inline constexpr std::uint32_t display_top_global = 0x4922aau;
inline constexpr std::uint32_t display_left_global = 0x4922acu;
inline constexpr std::uint32_t display_bottom_global = 0x4922aeu;
inline constexpr std::uint32_t display_right_global = 0x4922b0u;
inline constexpr std::uint32_t refresh_rate_global = 0x4922e0u;
inline constexpr std::uint32_t request_flags_global = 0x4922e8u;
inline constexpr std::uint32_t request_vsync_flag_global = 0x4922e9u;
inline constexpr std::uint32_t request_interval_word_global = 0x4922eau;
inline constexpr std::uint32_t request_param_global = 0x4922ecu;
inline constexpr std::uint32_t request_extra_global = 0x4922f0u;
inline constexpr std::uint32_t d3d_device_ptr_global = 0x515e90u;
inline constexpr std::uint32_t d3d_device_ready_global = 0x515e9cu;
inline constexpr std::uint32_t default_state_src_global = 0x48c7f8u;
inline constexpr std::uint32_t default_state_dst_global = 0x491508u;
inline constexpr std::uint32_t invalid_cache_a_global = 0x473568u;
inline constexpr std::uint32_t invalid_cache_b_global = 0x47356cu;

inline constexpr std::uint32_t create_device_target = 0x3ff320u;
inline constexpr std::uint32_t reset_device_target = 0x4018a0u;

inline constexpr std::uint32_t stack_frame_bytes = 0x48u;
inline constexpr std::uint32_t present_params_dwords = 0x11u;
inline constexpr std::uint32_t default_state_dwords = 0x35u;
inline constexpr std::uint32_t depth_format_base = 0x2au;
inline constexpr std::uint32_t backbuffer_format = 6u;
inline constexpr std::uint32_t immediate_interval_bit = 0x80000000u;
inline constexpr std::uint32_t create_device_flags = 0x40u;
inline constexpr std::uint32_t max_valid_param = 5u;
inline constexpr std::uint32_t fallback_param = 3u;
inline constexpr std::uint32_t invalid_cache_value = 0xffffffffu;

struct DisplayModeRequestLayout {
    std::uint32_t packed_flags; // +0x00 (byte0=zfmt, byte1=vsync, hi16=interval_mode)
    std::uint32_t param_04;     // +0x04
    std::uint32_t param_08;     // +0x08
};
static_assert(offsetof(DisplayModeRequestLayout, packed_flags) == 0x00u);
static_assert(offsetof(DisplayModeRequestLayout, param_04) == 0x04u);
static_assert(offsetof(DisplayModeRequestLayout, param_08) == 0x08u);
static_assert(sizeof(DisplayModeRequestLayout) == 0x0cu);

inline std::uint32_t at(std::uint32_t base, std::uint32_t offset) { return base + offset; }

struct renderer_device_request {
    enum class Access : unsigned {
        req_flags_read,
        global_flags_write,
        req_param_read,
        global_param_write,
        req_extra_read,
        global_flags_byte0_read,
        global_extra_write,
        present_params_zero_write,
        display_left_read,
        pp_multisample_write,
        display_right_read,
        display_bottom_read,
        pp_width_write,
        global_flags_reload,
        pp_depth_fmt_write,
        display_top_read,
        local_ok_write,
        pp_flags_write,
        pp_auto_depth_write,
        pp_bb_fmt_write,
        pp_height_write,
        pp_swap_mode0_write,
        pp_interval_mode0_write,
        pp_swap_other_write,
        vsync_mode1_read,
        pp_interval_mode1_write,
        vsync_mode2_read,
        pp_interval_mode2_write,
        interval_word_default_write,
        pp_interval_default_write,
        refresh_rate_read,
        device_ptr_check_read,
        pp_refresh_write,
        device_ptr_post_read,
        device_ptr_fail_clear_write,
        param_clamp_read,
        state_copy_read,
        state_copy_write,
        param_clamp_write,
        invalid_cache_a_write,
        invalid_cache_b_write,
        local_ok_read,
        device_ready_write,
    };

    enum class Outcome : unsigned {
        created_mode0_in_range,
        created_mode1_clamped_param,
        created_mode2,
        created_mode_default,
        reset_existing_device,
        device_failed_null,
        created_backward_direction,
    };

    template<class Memory, class Frame>
    static Outcome run(Memory &memory, Frame &frame, std::uint32_t req_ptr) {
        using enum Access;

        frame.sub_stack();
        const std::uint32_t packed = memory.load32(
            req_flags_read, at(req_ptr, offsetof(DisplayModeRequestLayout, packed_flags)));
        memory.store32(global_flags_write, request_flags_global, packed);
        const std::uint32_t param = memory.load32(
            req_param_read, at(req_ptr, offsetof(DisplayModeRequestLayout, param_04)));
        memory.store32(global_param_write, request_param_global, param);
        const std::uint32_t extra = memory.load32(
            req_extra_read, at(req_ptr, offsetof(DisplayModeRequestLayout, param_08)));
        const std::uint32_t flag_b0 = memory.load8(global_flags_byte0_read, request_flags_global);
        memory.store32(global_extra_write, request_extra_global, extra);

        const bool backward = frame.direction_backward();
        std::uint32_t pp_dst = frame.begin_present_params_zero();
        const std::uint32_t step = backward ? 0xfffffffcu : 4u;
        for (std::uint32_t left = present_params_dwords; left > 0u; --left) {
            memory.store32(present_params_zero_write, pp_dst, 0u);
            pp_dst += step;
            frame.step_stosd(pp_dst, left - 1u);
        }

        frame.test_zfmt_flag(flag_b0);
        const std::uint32_t left_val = memory.load16(display_left_read, display_left_global);
        frame.capture_zfmt_bool();
        memory.store32(pp_multisample_write, frame.esp_off(0x28u), 0u);

        const std::uint32_t right_val = memory.load16(display_right_read, display_right_global);
        const std::uint32_t width = frame.sub_width(right_val, left_val);
        const std::uint32_t bottom_val = memory.load16(display_bottom_read, display_bottom_global);
        const std::uint32_t depth_fmt = frame.compute_depth_fmt();
        memory.store32(pp_width_write, frame.esp_off(0x0cu), width);

        const std::uint32_t flags_dword = memory.load32(global_flags_reload, request_flags_global);
        memory.store32(pp_depth_fmt_write, frame.esp_off(0x30u), depth_fmt);
        const std::uint32_t top_val = memory.load16(display_top_read, display_top_global);
        const std::uint32_t height = frame.compute_height_and_mode(bottom_val, top_val, flags_dword);
        memory.store8(local_ok_write, frame.esp_off(0x0bu), 1u);
        memory.store32(pp_flags_write, frame.esp_off(0x34u), 1u);
        memory.store32(pp_auto_depth_write, frame.esp_off(0x2cu), 1u);
        memory.store32(pp_bb_fmt_write, frame.esp_off(0x14u), backbuffer_format);
        memory.store32(pp_height_write, frame.esp_off(0x10u), height);

        unsigned mode_tag = 0u;
        if (frame.mode_is_zero()) {
            memory.store32(pp_swap_mode0_write, frame.esp_off(0x20u), 2u);
            memory.store32(pp_interval_mode0_write, frame.esp_off(0x3cu), immediate_interval_bit);
            mode_tag = 0u;
        } else {
            const bool is_mode1 = frame.dec_mode_check_zero();
            memory.store32(pp_swap_other_write, frame.esp_off(0x20u), 1u);
            if (is_mode1) {
                const std::uint32_t vsync = memory.load8(vsync_mode1_read, request_vsync_flag_global);
                const std::uint32_t interval = frame.encode_mode1_interval(vsync);
                memory.store32(pp_interval_mode1_write, frame.esp_off(0x3cu), interval);
                mode_tag = 1u;
            } else if (frame.dec_mode_check_zero()) {
                const std::uint32_t vsync = memory.load8(vsync_mode2_read, request_vsync_flag_global);
                const std::uint32_t interval = frame.encode_mode2_interval(vsync);
                memory.store32(pp_interval_mode2_write, frame.esp_off(0x3cu), interval);
                mode_tag = 2u;
            } else {
                memory.store16(interval_word_default_write, request_interval_word_global, 1u);
                memory.store32(pp_interval_default_write, frame.esp_off(0x3cu), 0u);
                mode_tag = 3u;
            }
        }

        const std::uint32_t refresh = memory.load16(refresh_rate_read, display_refresh_addr());
        const std::uint32_t existing_dev = memory.load32(device_ptr_check_read, d3d_device_ptr_global);
        const bool had_device = frame.test_device_nonnull(existing_dev);
        memory.store32(pp_refresh_write, frame.esp_off(0x38u), widen16(refresh));
        if (!had_device) {
            frame.call_create_device();
        } else {
            frame.call_reset_device();
        }

        const std::uint32_t post_dev = memory.load32(device_ptr_post_read, d3d_device_ptr_global);
        if (!frame.test_device_nonnull(post_dev)) {
            frame.prepare_fail_clear();
            memory.store32(device_ptr_fail_clear_write, d3d_device_ptr_global, 0u);
            frame.finish_fail();
            return Outcome::device_failed_null;
        }

        const std::uint32_t cur_param = memory.load32(param_clamp_read, request_param_global);
        const bool param_negative = frame.test_param_negative(cur_param);
        const bool copy_backward = frame.direction_backward();
        std::uint32_t src_addr = default_state_src_global;
        std::uint32_t dst_addr = default_state_dst_global;
        frame.begin_state_copy(src_addr, dst_addr);
        const std::uint32_t copy_step = copy_backward ? 0xfffffffcu : 4u;
        for (std::uint32_t left = default_state_dwords; left > 0u; --left) {
            const std::uint32_t w = memory.load32(state_copy_read, src_addr);
            memory.store32(state_copy_write, dst_addr, w);
            src_addr += copy_step;
            dst_addr += copy_step;
            frame.step_movsd(src_addr, dst_addr, left - 1u);
        }
        frame.pop_esi();

        bool clamped = false;
        if (param_negative || frame.param_exceeds_max(cur_param)) {
            memory.store32(param_clamp_write, request_param_global, fallback_param);
            clamped = true;
        }

        frame.set_invalid_eax_pop_edi();
        memory.store32(invalid_cache_a_write, invalid_cache_a_global, invalid_cache_value);
        memory.store32(invalid_cache_b_write, invalid_cache_b_global, invalid_cache_value);
        (void)memory.load8(local_ok_read, frame.esp_off(0x07u));
        memory.store8(device_ready_write, d3d_device_ready_global, 1u);
        frame.finish_ok();

        if (backward || copy_backward) return Outcome::created_backward_direction;
        if (had_device) return Outcome::reset_existing_device;
        if (mode_tag == 1u && clamped) return Outcome::created_mode1_clamped_param;
        if (mode_tag == 2u) return Outcome::created_mode2;
        if (mode_tag == 3u) return Outcome::created_mode_default;
        return Outcome::created_mode0_in_range;
    }

private:
    static std::uint32_t display_refresh_addr() { return refresh_rate_global; }
    static std::uint32_t widen16(std::uint32_t raw) {
        return static_cast<std::uint32_t>(static_cast<std::int32_t>(static_cast<std::int16_t>(raw & 0xffffu)));
    }
};

} // namespace halo2::native_renderer_device_request
