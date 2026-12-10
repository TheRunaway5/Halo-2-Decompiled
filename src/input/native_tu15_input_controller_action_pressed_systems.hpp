#pragma once
// Native TU1.5 input controller action pressed query (14BB3C).
// Pure logic: resolves controller slot via 193ED6, checks primary/secondary/
// tertiary per-slot bindings (via 149E96) and global fallback bindings at slot
// 4, querying the first active device for button press via 23BC5B. Retries
// fallback slot 4 if the per-slot query returns false.
#include <cstdint>

namespace halo2::native_input_controller_action_pressed {

inline constexpr std::uint32_t fallback_slot = 4u;
inline constexpr std::uint32_t invalid_slot = 0xffffffffu;
inline constexpr std::uint32_t slot_binding_stride = 0x38u;
inline constexpr std::uint32_t tertiary_binding_shift = 6u;
inline constexpr std::uint32_t primary_slot_array_base = 0x55c714u;
inline constexpr std::uint32_t secondary_slot_array_base = 0x55c5fcu;
inline constexpr std::uint32_t tertiary_slot_array_base = 0x55c4bcu;
inline constexpr std::uint32_t global_primary_device = 0x55c82cu;
inline constexpr std::uint32_t global_primary_h0 = 0x55c834u;
inline constexpr std::uint32_t global_primary_h1 = 0x55c838u;
inline constexpr std::uint32_t global_secondary_device = 0x55ca38u;
inline constexpr std::uint32_t global_secondary_h0 = 0x55ca40u;
inline constexpr std::uint32_t global_secondary_h1 = 0x55ca44u;
inline constexpr std::uint32_t global_tertiary_device = 0x55c870u;
inline constexpr std::uint32_t global_tertiary_h0 = 0x55c878u;
inline constexpr std::uint32_t global_tertiary_h1 = 0x55c87cu;
inline constexpr std::uint32_t ret_pop_bytes = 4u;

namespace input_controller_action_pressed {

enum class Access : unsigned {
    arg_input_read,
    global_primary_h0_read,
    global_primary_h1_read,
    global_secondary_h0_read,
    global_secondary_h1_read,
    global_tertiary_h0_read,
    global_tertiary_h1_read,
    arg_slot_button_read,
    arg_global_button_read,
};

enum class Outcome : unsigned {
    global_primary_hit,
    global_secondary_hit,
    global_tertiary_hit,
    slot_primary_hit,
    slot_secondary_hit,
    slot_tertiary_hit,
    none_active,
};

template<class Memory, class Frame>
Outcome run(Memory &memory, Frame &frame) {
    using enum Access;
    const std::uint32_t arg = memory.load32(arg_input_read, frame.esp_off(4u));
    frame.prologue_and_call_slot_clamp(arg, invalid_slot, fallback_slot);

    Outcome last_outcome = Outcome::none_active;
    for (;;) {
        const bool is_fallback = frame.is_edi_fallback(fallback_slot, 0x14bb55u);
        if (is_fallback) {
            const std::uint32_t p0 = memory.load32(global_primary_h0_read, global_primary_h0);
            if (frame.is_nonzero(p0, 0x14bb61u)) {
                frame.select_global_device(global_primary_device, 0x14bc02u);
                const std::uint32_t btn = memory.load32(arg_global_button_read, frame.esp_off(0x14u));
                frame.call_global_button_test(btn);
                frame.finish(ret_pop_bytes);
                return Outcome::global_primary_hit;
            }
            const std::uint32_t p1 = memory.load32(global_primary_h1_read, global_primary_h1);
            if (frame.is_nonzero(p1, 0x14bb6eu)) {
                frame.select_global_device(global_primary_device, 0x14bc02u);
                const std::uint32_t btn = memory.load32(arg_global_button_read, frame.esp_off(0x14u));
                frame.call_global_button_test(btn);
                frame.finish(ret_pop_bytes);
                return Outcome::global_primary_hit;
            }
        }

        const bool prim_active = frame.call_primary_binding_active(slot_binding_stride, primary_slot_array_base);
        if (prim_active) {
            frame.select_primary_device();
            const std::uint32_t btn = memory.load32(arg_slot_button_read, frame.esp_off(0x14u));
            frame.call_slot_button_test(btn);
            last_outcome = Outcome::slot_primary_hit;
        } else {
            if (frame.is_edi_fallback(fallback_slot, 0x14bb8eu)) {
                const std::uint32_t s0 = memory.load32(global_secondary_h0_read, global_secondary_h0);
                if (frame.is_nonzero(s0, 0x14bb9au)) {
                    frame.select_global_device(global_secondary_device, 0x14bc09u);
                    const std::uint32_t btn = memory.load32(arg_global_button_read, frame.esp_off(0x14u));
                    frame.call_global_button_test(btn);
                    frame.finish(ret_pop_bytes);
                    return Outcome::global_secondary_hit;
                }
                const std::uint32_t s1 = memory.load32(global_secondary_h1_read, global_secondary_h1);
                if (frame.is_nonzero(s1, 0x14bba3u)) {
                    frame.select_global_device(global_secondary_device, 0x14bc09u);
                    const std::uint32_t btn = memory.load32(arg_global_button_read, frame.esp_off(0x14u));
                    frame.call_global_button_test(btn);
                    frame.finish(ret_pop_bytes);
                    return Outcome::global_secondary_hit;
                }
            }

            const bool sec_active = frame.call_secondary_binding_active(secondary_slot_array_base);
            if (sec_active) {
                frame.select_esi_device();
                const std::uint32_t btn = memory.load32(arg_slot_button_read, frame.esp_off(0x14u));
                frame.call_slot_button_test(btn);
                last_outcome = Outcome::slot_secondary_hit;
            } else {
                if (frame.is_edi_fallback(fallback_slot, 0x14bbb6u)) {
                    const std::uint32_t t0 = memory.load32(global_tertiary_h0_read, global_tertiary_h0);
                    if (frame.is_nonzero(t0, 0x14bbc2u)) {
                        frame.select_global_device(global_tertiary_device, 0x14bc10u);
                        const std::uint32_t btn = memory.load32(arg_global_button_read, frame.esp_off(0x14u));
                        frame.call_global_button_test(btn);
                        frame.finish(ret_pop_bytes);
                        return Outcome::global_tertiary_hit;
                    }
                    const std::uint32_t t1 = memory.load32(global_tertiary_h1_read, global_tertiary_h1);
                    if (frame.is_nonzero(t1, 0x14bbcbu)) {
                        frame.select_global_device(global_tertiary_device, 0x14bc10u);
                        const std::uint32_t btn = memory.load32(arg_global_button_read, frame.esp_off(0x14u));
                        frame.call_global_button_test(btn);
                        frame.finish(ret_pop_bytes);
                        return Outcome::global_tertiary_hit;
                    }
                }

                const bool tert_active = frame.call_tertiary_binding_active(tertiary_binding_shift, tertiary_slot_array_base);
                if (tert_active) {
                    frame.select_esi_device();
                    const std::uint32_t btn = memory.load32(arg_slot_button_read, frame.esp_off(0x14u));
                    frame.call_slot_button_test(btn);
                    last_outcome = Outcome::slot_tertiary_hit;
                }
            }
        }

        if (!frame.should_retry_fallback(fallback_slot)) {
            frame.finish(ret_pop_bytes);
            return last_outcome;
        }
    }
}

} // namespace input_controller_action_pressed
} // namespace halo2::native_input_controller_action_pressed
