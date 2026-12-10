#pragma once
// Native game logic for TU1.5 unit damage-ping state update (E69A0).
// Advances a unit's ping tick counter, clears expired or interruptible pings,
// emits vocalization events (E72E0) on start/completion when enabled, and
// overrides the desired animation action state (via 111A20 check or ping type).
#include <cstdint>

namespace halo2::native_unit_ping_state_update {

namespace globals {
inline constexpr std::uint32_t object_headers = 0x4ecbd0u;
inline constexpr std::uint32_t game_state = 0x51df50u;
} // namespace globals

namespace actions {
inline constexpr std::uint32_t ping_cancel_0 = 0xa000014u;
inline constexpr std::uint32_t ping_cancel_1 = 0x9000015u;
inline constexpr std::uint32_t ping_cancel_2 = 0x9000016u;
inline constexpr std::uint32_t ping_cancel_3 = 0xa000017u;
inline constexpr std::uint32_t anim_check_0 = 0xd00003fu;
inline constexpr std::uint32_t anim_ping_alt = 0x90006b2u;
inline constexpr std::uint32_t anim_mode_any = 0x7000101u;
inline constexpr std::uint32_t anim_ping_heavy = 0x9000020u;
inline constexpr std::uint32_t anim_ping_light = 0x900001fu;
} // namespace actions

inline constexpr std::uint32_t event_scale_one = 0x3f800000u;
inline constexpr std::uint32_t event_kind = 5u;
inline constexpr std::uint32_t event_channel = 2u;

enum class Access : unsigned {
    arg_unit_handle,
    object_headers_ptr,
    object_data_init,
    unit_ptr_init,
    ping_timer_load,
    ping_duration_load,
    ping_timer_store,
    reached_limit_store,
    object_data_expire,
    unit_ptr_expire,
    expire_type_store,
    expire_timer_store,
    expire_duration_store,
    ping_type_check,
    out_state_ptr_cancel,
    out_action_cancel,
    cancel_duration_load,
    cancel_timer_load,
    object_data_cancel,
    unit_ptr_cancel,
    cancel_type_store,
    cancel_timer_store,
    cancel_duration_store,
    game_state_ptr,
    game_state_flag,
    ping_timer_event_check,
    reached_limit_load,
    arg_handle_event,
    ping_type_active_check,
    anim_mgr_offset,
    anim_current_action,
    arg_handle_anim_check,
    out_state_ptr_alt,
    out_action_alt_store,
    ping_type_out_load,
    out_state_ptr_heavy,
    out_action_heavy_store,
    out_state_ptr_light,
    out_action_light_store,
    count,
};

template<class Memory, class Frame>
void run(Memory &memory, Frame &frame) {
    using enum Access;

    frame.push_scratch_slot();
    const std::uint32_t handle = memory.load32(arg_unit_handle, frame.local(0x08u));
    frame.save_ebx_and_mask(handle);
    const std::uint32_t headers = memory.load32(object_headers_ptr, globals::object_headers);
    const std::uint32_t data0 = memory.load32(object_data_init, headers + 0x44u);
    const std::uint32_t entry_off = frame.compute_entry_offset();
    const std::uint32_t unit = memory.load32(unit_ptr_init, data0 + entry_off + 0x08u);

    const std::uint32_t timer_raw = memory.load8(ping_timer_load, unit + 0x34eu);
    const std::uint32_t dur_raw = memory.load8(ping_duration_load, unit + 0x34fu);
    const std::uint32_t next_timer = frame.increment_timer_and_compare(timer_raw, dur_raw);
    memory.store8(ping_timer_store, unit + 0x34eu, next_timer);

    const std::uint32_t at_limit = frame.compute_reached_limit();
    memory.store8(reached_limit_store, frame.local(0x13u), at_limit);

    if (frame.prepare_sentinels_and_check_expired()) {
        const std::uint32_t data_exp = memory.load32(object_data_expire, headers + 0x44u);
        const std::uint32_t unit_exp = memory.load32(unit_ptr_expire, data_exp + entry_off + 0x08u);
        memory.store16(expire_type_store, unit_exp + 0x34cu, 0xffffu);
        memory.store8(expire_timer_store, unit_exp + 0x34eu, 0u);
        memory.store8(expire_duration_store, unit_exp + 0x34fu, 0u);
    }

    const std::uint32_t ping_type0 = memory.load16(ping_type_check, unit + 0x34cu);
    if (frame.is_ping_type_zero(ping_type0)) {
        const std::uint32_t out_state = memory.load32(out_state_ptr_cancel, frame.local(0x1cu));
        const std::uint32_t cur_action = memory.load32(out_action_cancel, out_state + 0x04u);
        if (frame.is_cancellable_action(cur_action)) {
            const std::uint32_t dur_c = memory.load8(cancel_duration_load, unit + 0x34fu);
            const std::uint32_t tim_c = memory.load8(cancel_timer_load, unit + 0x34eu);
            if (frame.reached_half_duration(tim_c, dur_c)) {
                const std::uint32_t data_c = memory.load32(object_data_cancel, headers + 0x44u);
                const std::uint32_t unit_c = memory.load32(unit_ptr_cancel, data_c + entry_off + 0x08u);
                memory.store16(cancel_type_store, unit_c + 0x34cu, 0xffffu);
                memory.store8(cancel_timer_store, unit_c + 0x34eu, 0u);
                memory.store8(cancel_duration_store, unit_c + 0x34fu, 0u);
            }
        }
    }

    const std::uint32_t gs = memory.load32(game_state_ptr, globals::game_state);
    bool allow_event = frame.game_state_is_null(gs);
    if (!allow_event) {
        const std::uint32_t flag_byte = memory.load8(game_state_flag, gs + 0x05u);
        allow_event = frame.game_state_flag_clear(flag_byte);
    }
    if (allow_event) {
        const std::uint32_t cur_timer = memory.load8(ping_timer_event_check, unit + 0x34eu);
        bool fire = frame.is_first_ping_tick(cur_timer);
        if (!fire) {
            const std::uint32_t limit_byte = memory.load8(reached_limit_load, frame.local(0x13u));
            fire = frame.reached_limit_nonzero(limit_byte);
        }
        if (fire) {
            const std::uint32_t h = memory.load32(arg_handle_event, frame.local(0x18u));
            frame.emit_ping_event(h);
        }
    }

    const std::uint32_t ping_type1 = memory.load16(ping_type_active_check, unit + 0x34cu);
    if (frame.is_ping_inactive(ping_type1)) {
        frame.finish_default();
        return;
    }

    const std::uint32_t anim_off = memory.load16(anim_mgr_offset, unit + 0x12au);
    const std::uint32_t anim_mgr = frame.add_anim_mgr_offset(anim_off);
    const std::uint32_t anim_action = memory.load32(anim_current_action, anim_mgr + 0x7cu);
    if (frame.wants_alt_ping_anim(anim_action)) {
        const std::uint32_t h = memory.load32(arg_handle_anim_check, frame.local(0x18u));
        if (frame.query_alt_ping_anim(h)) {
            const std::uint32_t out_state = memory.load32(out_state_ptr_alt, frame.local(0x1cu));
            frame.pop_inner_for_alt();
            memory.store32(out_action_alt_store, out_state + 0x04u, actions::anim_ping_alt);
            frame.finish_after_alt_store();
            return;
        }
    }

    const std::uint32_t final_type = memory.load16(ping_type_out_load, unit + 0x34cu);
    if (frame.is_ping_heavy(final_type)) {
        const std::uint32_t out_state = memory.load32(out_state_ptr_heavy, frame.local(0x1cu));
        frame.pop_inner_for_heavy();
        memory.store32(out_action_heavy_store, out_state + 0x04u, actions::anim_ping_heavy);
        frame.finish_after_heavy_store();
        return;
    }

    if (frame.is_ping_light(final_type)) {
        const std::uint32_t out_state = memory.load32(out_state_ptr_light, frame.local(0x1cu));
        memory.store32(out_action_light_store, out_state + 0x04u, actions::anim_ping_light);
    }

    frame.finish_default();
}

} // namespace halo2::native_unit_ping_state_update
