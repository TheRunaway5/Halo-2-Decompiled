#pragma once
// Native TU1.5 input controller profile builder (193A4C).
// Pure logic: initializes a 0x1C-byte controller control profile via 21EE30,
// fills clamped pitch/yaw look sensitivities from lookup tables, clamps button
// layout, applies stick layout remaps (cases 1..3), copies look-invert and
// flight flags, and copies the 7-dword profile to global slot 0x52D4A8+idx*0x1C.
#include <cstddef>
#include <cstdint>

namespace halo2::native_input_controller_profile_build {

inline constexpr std::uint32_t profile_src_array_base = 0x55d884u;
inline constexpr std::uint32_t profile_src_stride = 0xc74u;
inline constexpr std::uint32_t profile_dst_array_base = 0x52d4a8u;
inline constexpr std::uint32_t profile_dst_stride = 0x1cu;
inline constexpr std::uint32_t profile_init_target = 0x21ee30u;
inline constexpr std::uint32_t yaw_sens_table_global = 0x44ecd4u;
inline constexpr std::uint32_t pitch_sens_table_global = 0x44ecfcu;
inline constexpr std::uint32_t frame_bytes = 0x1cu;
inline constexpr std::uint32_t max_sensitivity = 0xau;
inline constexpr std::uint8_t max_button_preset = 3u;
inline constexpr std::uint32_t profile_dwords = 7u;

struct ControllerSavedProfile {
    std::uint32_t flags;
    std::uint8_t stick_layout;
    std::uint8_t button_preset;
    std::uint8_t look_sensitivity;
};
static_assert(offsetof(ControllerSavedProfile, flags) == 0x0u);
static_assert(offsetof(ControllerSavedProfile, stick_layout) == 0x4u);
static_assert(offsetof(ControllerSavedProfile, button_preset) == 0x5u);
static_assert(offsetof(ControllerSavedProfile, look_sensitivity) == 0x6u);

namespace input_controller_profile_build {

enum class Access : unsigned {
    look_sens_read,
    yaw_sens_table_read,
    local_yaw_sens_write,
    pitch_sens_table_read,
    button_preset_read,
    local_pitch_sens_write,
    local_preset_clamped_write,
    local_preset_raw_write,
    stick_layout_read,
    layout3_a_write,
    layout3_b_write,
    layout2_a_write,
    layout2_b_write,
    layout1_a_write,
    layout1_b_write,
    flags_low_read,
    local_invert_write,
    flags_full_read,
    local_flight_write,
};

enum class Outcome : unsigned {
    layout_default,
    layout_case_1,
    layout_case_2,
    layout_case_3,
};

template<class Memory, class Frame>
Outcome run(Memory &memory, Frame &frame) {
    using enum Access;
    const std::uint32_t src = frame.prologue_and_call_init(frame_bytes, profile_src_stride, profile_src_array_base, profile_init_target);

    const std::uint8_t sens_raw = memory.load8(look_sens_read, src + offsetof(ControllerSavedProfile, look_sensitivity));
    const auto [yaw_idx, pitch_idx] = frame.clamp_sensitivities(sens_raw, max_sensitivity);
    const std::uint32_t yaw_bits = memory.load32(yaw_sens_table_read, yaw_sens_table_global + yaw_idx * 4u);
    frame.set_xmm0_and_sext_eax(yaw_bits);
    memory.store32(local_yaw_sens_write, frame.ebp_off(-0x18), frame.xmm0_bits());
    const std::uint32_t pitch_bits = memory.load32(pitch_sens_table_read, pitch_sens_table_global + pitch_idx * 4u);
    frame.set_xmm0(pitch_bits);
    const std::uint8_t preset_raw = memory.load8(button_preset_read, src + offsetof(ControllerSavedProfile, button_preset));
    const bool clamp_preset = frame.cmp_preset_gt(preset_raw, max_button_preset);
    memory.store32(local_pitch_sens_write, frame.ebp_off(-0x1c), frame.xmm0_bits());
    frame.at(0x193ac3u);
    if (clamp_preset) {
        memory.store16(local_preset_clamped_write, frame.ebp_off(-0x4), max_button_preset);
        frame.at(0x193acbu);
    } else {
        const std::uint16_t p16 = frame.zero_extend_al_to_ax();
        memory.store16(local_preset_raw_write, frame.ebp_off(-0x4), p16);
    }

    const std::uint8_t layout_raw = memory.load8(stick_layout_read, src + offsetof(ControllerSavedProfile, stick_layout));
    const unsigned layout_case = frame.classify_stick_layout(layout_raw, profile_dwords);
    Outcome out = Outcome::layout_default;
    if (layout_case == 1u) {
        memory.store8(layout1_a_write, frame.ebp_off(-0xe), frame.cl_val());
        memory.store8(layout1_b_write, frame.ebp_off(-0xd), 6u);
        out = Outcome::layout_case_1;
    } else if (layout_case == 2u) {
        memory.store8(layout2_a_write, frame.ebp_off(-0x10), 6u);
        memory.store8(layout2_b_write, frame.ebp_off(-0xe), frame.bl_val());
        frame.at(0x193af5u);
        out = Outcome::layout_case_2;
    } else if (layout_case == 3u) {
        memory.store8(layout3_a_write, frame.ebp_off(-0x10), 0xfu);
        memory.store8(layout3_b_write, frame.ebp_off(-0x9), frame.bl_val());
        frame.at(0x193aecu);
        out = Outcome::layout_case_3;
    }

    const std::uint8_t fl8 = memory.load8(flags_low_read, src + offsetof(ControllerSavedProfile, flags));
    const std::uint8_t inv_b = frame.mul_dst_and_mask_invert(fl8, profile_dst_stride);
    memory.store8(local_invert_write, frame.ebp_off(-0x2), inv_b);
    const std::uint32_t fl32 = memory.load32(flags_full_read, src + offsetof(ControllerSavedProfile, flags));
    const std::uint8_t flt_b = frame.extract_flight_and_prep_copy(fl32, profile_dst_array_base);
    memory.store8(local_flight_write, frame.ebp_off(-0x1), flt_b);

    frame.rep_movsd_and_finish();
    return out;
}

} // namespace input_controller_profile_build
} // namespace halo2::native_input_controller_profile_build
