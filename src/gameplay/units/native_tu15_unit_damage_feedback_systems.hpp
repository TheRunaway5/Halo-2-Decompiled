#pragma once
// Native TU1.5 unit damage feedback / knockback handler (E3E20).
// Clears bit 29 on object flags when set (releasing active lock via 0xC1A70,
// notifying 0xBC380 / 0x111B10), resets unit state bytes +0x34B/+0x349,
// notifies 0xBBBC0 and 0x1CC310, optionally evaluates knockback velocity
// (0xE1B40, 0xC7940, 0xBC200, 0x30BD0, 0xB95D0), and decrements the global
// counter at [0x4F3218]+0x1130 if initial +0x34B equaled 1.
#include <cstddef>
#include <cstdint>

namespace halo2::native_unit_damage_feedback {

inline constexpr std::uint32_t stack_frame_size = 0x1cu;
inline constexpr std::uint32_t object_headers_global = 0x4ecbd0u;
inline constexpr std::uint32_t knockback_scale_global = 0x46a11cu;
inline constexpr std::uint32_t speed_sq_threshold_global = 0x46a798u;
inline constexpr std::uint32_t zero_length_global = 0x46a0e8u;
inline constexpr std::uint32_t impulse_scale_global = 0x474d10u;
inline constexpr std::uint32_t feedback_globals_ptr = 0x4f3218u;

inline constexpr std::uint32_t release_flag29_target = 0xc1a70u;
inline constexpr std::uint32_t wake_decay_target = 0xbc380u;
inline constexpr std::uint32_t unit_action_target = 0x111b10u;
inline constexpr std::uint32_t clear_state_target = 0xbbbc0u;
inline constexpr std::uint32_t notify_damage_target = 0x1cc310u;
inline constexpr std::uint32_t query_knockback_target = 0xe1b40u;
inline constexpr std::uint32_t apply_damage_effect_target = 0xc7940u;
inline constexpr std::uint32_t query_velocity_target = 0xbc200u;
inline constexpr std::uint32_t normalize_vector_target = 0x30bd0u;
inline constexpr std::uint32_t apply_horizontal_impulse_target = 0xb95d0u;

inline constexpr std::uint32_t datum_index_mask = 0xffffu;
inline constexpr std::uint32_t invalid_datum = 0xffffffffu;
inline constexpr std::uint32_t flag_bit29_shift = 0x1du;
inline constexpr std::uint32_t flag_bit29_clear_mask = 0xdfffffffu;
inline constexpr std::uint32_t wake_decay_bits = 0x3e88b439u;
inline constexpr std::uint32_t unit_action_mode = 0x210u;
inline constexpr std::uint32_t unit_action_arg_d = 0x0d000042u;
inline constexpr std::uint32_t unit_action_arg_7 = 0x07000101u;
inline constexpr std::uint8_t state_flag_clear_mask = 0xf8u;
inline constexpr std::uint8_t lahf_zf_pf_mask = 0x44u;

struct DataArrayLayout {
    std::byte header[0x44u];
    std::uint32_t elements;
};
static_assert(offsetof(DataArrayLayout, elements) == 0x44u);

struct ObjectHeaderEntryLayout {
    std::byte header[0x08u];
    std::uint32_t object_ptr;
};
static_assert(offsetof(ObjectHeaderEntryLayout, object_ptr) == 0x08u);

struct UnitObjectLayout {
    std::byte pad_00[0x04u];
    std::uint32_t flags;
    std::byte pad_08[0x10au];
    std::uint16_t parent_slot;
    std::byte pad_114[0x235u];
    std::uint8_t state_bits;
    std::byte pad_34a;
    std::uint8_t active_state;
};
static_assert(offsetof(UnitObjectLayout, flags) == 0x04u);
static_assert(offsetof(UnitObjectLayout, parent_slot) == 0x112u);
static_assert(offsetof(UnitObjectLayout, state_bits) == 0x349u);
static_assert(offsetof(UnitObjectLayout, active_state) == 0x34bu);

struct FeedbackGlobalsLayout {
    std::byte pad_00[0x1130u];
    std::uint32_t active_count;
};
static_assert(offsetof(FeedbackGlobalsLayout, active_count) == 0x1130u);

struct FeedbackFrameLayout {
    std::byte saved_regs[0x10u];
    std::uint32_t vel[3];
    std::uint32_t horiz_dir[3];
    std::byte pad_28[0x04u];
    std::uint32_t arg0_slot;
};
static_assert(offsetof(FeedbackFrameLayout, vel) == 0x10u);
static_assert(offsetof(FeedbackFrameLayout, horiz_dir) == 0x1cu);
static_assert(offsetof(FeedbackFrameLayout, arg0_slot) == 0x2cu);

inline std::uint32_t at(std::uint32_t base, std::uint32_t offset) { return base + offset; }

struct unit_damage_feedback {
    enum class Access : unsigned {
        object_headers_ptr,
        object_headers_data,
        object_ptr_read,
        initial_active_read,
        initial_flags_read,
        parent_slot_read,
        recheck_flags_read,
        clear_flags_read,
        clear_flags_write,
        clear_active_write,
        state_bits_read,
        state_bits_write,
        arg0_flag_read,
        post_active_read,
        knockback_val_read,
        knockback_scale_read,
        knockback_arg_write,
        vel_z_read,
        vel_x_read,
        vel_y_read,
        speed_thresh_read,
        copy_vel_z_read,
        copy_vel_x_read,
        copy_vel_y_read,
        horiz_z_temp_write,
        horiz_x_write,
        horiz_y_write,
        horiz_z_zero_write,
        zero_len_read,
        impulse_scale_read,
        globals_ptr_read,
        active_count_read,
        active_count_write,
    };

    enum class Outcome : unsigned {
        no_knockback_no_dec,
        no_knockback_with_dec,
        bit29_cleared_and_dec,
        post_active_zero,
        vel_le_threshold,
        horiz_len_zero,
        impulse_applied,
    };

    struct Kept {
        std::uint32_t ebx_val;
        std::uint32_t esi_val;
        std::uint32_t edi_val;
    };

    template<class Memory, class Frame>
    static Outcome run(Memory &memory, Frame &frame, std::uint32_t unit_datum) {
        using enum Access;

        const std::uint32_t obj_arr = memory.load32(object_headers_ptr, object_headers_global);
        const std::uint32_t obj_data = memory.load32(object_headers_data, at(obj_arr, offsetof(DataArrayLayout, elements)));
        const std::uint32_t entry_words = frame.prologue_and_index(unit_datum);
        const std::uint32_t obj_ptr = memory.load32(
            object_ptr_read, at(obj_data + entry_words * 4u, offsetof(ObjectHeaderEntryLayout, object_ptr)));
        const std::uint32_t active0 = memory.load8(
            initial_active_read, at(obj_ptr, offsetof(UnitObjectLayout, active_state)));
        const std::uint32_t flags0 = memory.load32(
            initial_flags_read, at(obj_ptr, offsetof(UnitObjectLayout, flags)));
        const bool bit29_set = frame.eval_active_and_bit29(active0, flags0);

        Kept kept{0u, unit_datum, obj_ptr};
        bool cleared_bit29 = false;
        if (bit29_set) {
            if (!frame.equals_invalid(unit_datum)) {
                const std::uint32_t pslot = memory.load16(
                    parent_slot_read, at(obj_ptr, offsetof(UnitObjectLayout, parent_slot)));
                if (!frame.parent_slot_invalid(pslot)) {
                    const std::uint32_t flags1 = memory.load32(
                        recheck_flags_read, at(obj_ptr, offsetof(UnitObjectLayout, flags)));
                    if (frame.test_bit29_ecx(flags1)) {
                        frame.call_release_flag29(kept);
                    }
                    const std::uint32_t flags2 = memory.load32(
                        clear_flags_read, at(kept.edi_val, offsetof(UnitObjectLayout, flags)));
                    memory.store32(
                        clear_flags_write, at(kept.edi_val, offsetof(UnitObjectLayout, flags)),
                        frame.mask_clear_bit29(flags2));
                    cleared_bit29 = true;
                }
            }
            frame.call_wake_and_action(kept);
        }

        memory.store8(clear_active_write, at(kept.edi_val, offsetof(UnitObjectLayout, active_state)), 0u);
        const std::uint32_t sbits = memory.load8(
            state_bits_read, at(kept.edi_val, offsetof(UnitObjectLayout, state_bits)));
        memory.store8(state_bits_write, at(kept.edi_val, offsetof(UnitObjectLayout, state_bits)),
                      frame.mask_state_bits(sbits));

        frame.call_clear_and_notify(kept);

        Outcome outcome = Outcome::no_knockback_no_dec;
        const std::uint32_t arg0_byte = memory.load8(
            arg0_flag_read, frame.esp_offset(offsetof(FeedbackFrameLayout, arg0_slot)));
        if (frame.test_byte_nonzero(arg0_byte)) {
            const std::uint32_t post_active = memory.load8(
                post_active_read, at(kept.edi_val, offsetof(UnitObjectLayout, active_state)));
            if (!frame.test_byte_nonzero(post_active)) {
                outcome = Outcome::post_active_zero;
            } else {
                frame.call_query_knockback(kept);
                const std::uint32_t kb_val = memory.load32(
                    knockback_val_read, frame.esp_offset(offsetof(FeedbackFrameLayout, arg0_slot)));
                const std::uint32_t kb_scale = memory.load32(knockback_scale_read, knockback_scale_global);
                const std::uint32_t scaled_kb = frame.scale_knockback_and_push_slot(kb_val, kb_scale);
                memory.store32(knockback_arg_write, frame.esp_offset(0u), scaled_kb);
                frame.call_damage_effect_and_velocity(kept);

                const std::uint32_t vz = memory.load32(vel_z_read, frame.esp_offset(offsetof(FeedbackFrameLayout, vel) + 8u));
                frame.square_z(vz);
                const std::uint32_t vx = memory.load32(vel_x_read, frame.esp_offset(offsetof(FeedbackFrameLayout, vel) + 0u));
                frame.square_x(vx);
                const std::uint32_t vy = memory.load32(vel_y_read, frame.esp_offset(offsetof(FeedbackFrameLayout, vel) + 4u));
                frame.accum_y(vy);
                const std::uint32_t thresh = memory.load32(speed_thresh_read, speed_sq_threshold_global);
                if (!frame.speed_above_threshold(thresh)) {
                    outcome = Outcome::vel_le_threshold;
                } else {
                    const std::uint32_t cvz = memory.load32(copy_vel_z_read, frame.esp_offset(offsetof(FeedbackFrameLayout, vel) + 8u));
                    const std::uint32_t cvx = memory.load32(copy_vel_x_read, frame.esp_offset(offsetof(FeedbackFrameLayout, vel) + 0u));
                    const std::uint32_t cvy = memory.load32(copy_vel_y_read, frame.esp_offset(offsetof(FeedbackFrameLayout, vel) + 4u));
                    const std::uint32_t zero_f = frame.zero_xmm0();
                    const std::uint32_t hdir = frame.esp_offset(offsetof(FeedbackFrameLayout, horiz_dir));
                    memory.store32(horiz_z_temp_write, hdir + 8u, cvz);
                    frame.set_normalize_arg(hdir);
                    memory.store32(horiz_x_write, hdir + 0u, cvx);
                    memory.store32(horiz_y_write, hdir + 4u, cvy);
                    memory.store32(horiz_z_zero_write, hdir + 8u, zero_f);
                    frame.call_normalize(kept);

                    const std::uint32_t zero_const = memory.load32(zero_len_read, zero_length_global);
                    if (!frame.compare_length_nonzero(zero_const)) {
                        outcome = Outcome::horiz_len_zero;
                    } else {
                        const std::uint32_t imp_scale = memory.load32(impulse_scale_read, impulse_scale_global);
                        frame.call_horizontal_impulse(imp_scale, kept);
                        outcome = Outcome::impulse_applied;
                    }
                }
            }
        }

        const bool should_dec = frame.pop_and_test_was_active();
        if (should_dec) {
            const std::uint32_t globals = memory.load32(globals_ptr_read, feedback_globals_ptr);
            const std::uint32_t count = memory.load32(
                active_count_read, at(globals, offsetof(FeedbackGlobalsLayout, active_count)));
            memory.store32(
                active_count_write, at(globals, offsetof(FeedbackGlobalsLayout, active_count)),
                frame.decrement_active_count(count));
        }
        frame.epilogue();

        if (outcome == Outcome::no_knockback_no_dec) {
            if (cleared_bit29 && should_dec) return Outcome::bit29_cleared_and_dec;
            if (should_dec) return Outcome::no_knockback_with_dec;
        }
        return outcome;
    }
};

} // namespace halo2::native_unit_damage_feedback
