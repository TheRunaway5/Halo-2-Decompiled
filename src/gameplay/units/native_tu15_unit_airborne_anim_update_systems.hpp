#pragma once
// Native game logic for TU1.5 unit airborne/air-state animation update (E61E0).
// Checks airborne state (E65A0), updates bit 29 of object flags and triggers
// airborne transition (C1A70 / BC380 / 111B10) when entering/leaving airborne,
// handles landing/crouch state overrides, optional 0xD000042 air animation
// (111A20 / E5E60) or fallback physics clear (1EDDA0), and tail action flags.
#include <cstdint>

namespace halo2::native_unit_airborne_anim_update {

namespace globals {
inline constexpr std::uint32_t object_headers = 0x4ecbd0u;
inline constexpr std::uint32_t tag_instances = 0x4f0414u;
} // namespace globals

namespace actions {
inline constexpr std::uint32_t anim_mode_any = 0x7000101u;
inline constexpr std::uint32_t anim_airborne = 0xd000042u;
inline constexpr std::uint32_t anim_fallback = 0xc000043u;
inline constexpr std::uint32_t anim_tail_mode = 0x6000087u;
inline constexpr std::uint32_t anim_tail_action = 0x400000cu;
} // namespace actions

inline constexpr std::uint32_t frame_size = 0x0cu;
inline constexpr std::uint32_t none_handle = 0xffffffffu;
inline constexpr std::uint32_t bit29_mask = 0x20000000u;
inline constexpr std::uint32_t bit29_clear_mask = 0xdfffffffu;
inline constexpr std::uint32_t bc380_scale = 0x3e88b439u;
inline constexpr std::uint32_t anim_overlay_flags = 0x210u;

enum class Access : unsigned {
    object_headers_init,
    object_data_init,
    tag_instances_init,
    unit_ptr_init,
    unit_def_datum,
    anim_mgr_offset,
    unit_def_ptr,
    unit_def_save,
    flag_out_init,
    unit_c1_flag,
    object_headers_clear29,
    object_data_clear29,
    unit_ptr_clear29,
    obj_flags_clear29_check,
    unit_reload_save,
    unit_112_clear29,
    obj_flags_clear29_recheck,
    unit_reload_after_c1a70,
    obj_flags_clear29_read,
    obj_flags_clear29_write,
    anim_field_0,
    anim_field_6,
    anim_field_11,
    object_headers_set29,
    object_data_set29,
    unit_ptr_set29,
    obj_flags_set29_check,
    anim_cur_action_set29,
    unit_112_set29,
    obj_flags_set29_read,
    obj_flags_set29_write,
    flag_out_early_load,
    unit_34b_load,
    out_state_34b_ptr,
    out_34b_mode_store,
    out_34b_action_store,
    out_34b_b8_store,
    out_34b_b9_store,
    unit_34b_cmp_one,
    anim_cur_action_42,
    anim_6c_check,
    anim_6c_read,
    anim_6c_write,
    out_state_42_ptr,
    out_42_action_store,
    anim_cur_action_fallback,
    control_ptr_load,
    unit_3a0_zero_store,
    control_28_zero_store,
    out_state_fb_ptr_eax,
    out_state_fb_ptr_ecx,
    out_fb_action_store,
    flag_out_fb_load,
    unit_10a_tail,
    unit_def_tail_load,
    unit_def_1f0_tail,
    object_headers_tail,
    object_data_tail,
    unit_ptr_tail,
    unit_39d_tail,
    out_tail_mode_store,
    out_tail_action_store,
    out_tail_b8_store,
    out_tail_b9_store,
    out_tail_clear_b9_store,
    count,
};

template<class Memory, class Frame>
void run(Memory &memory, Frame &frame) {
    using enum Access;

    frame.open_frame();
    const std::uint32_t headers0 = memory.load32(object_headers_init, globals::object_headers);
    const std::uint32_t data0 = memory.load32(object_data_init, headers0 + 0x44u);
    const std::uint32_t tags0 = memory.load32(tag_instances_init, globals::tag_instances);
    const std::uint32_t slot_off = frame.save_edi_and_slot_offset();
    const std::uint32_t unit = memory.load32(unit_ptr_init, slot_off + data0 + 0x08u);

    const std::uint32_t def_datum = memory.load32(unit_def_datum, unit + 0x00u);
    const std::uint32_t anim_off = memory.load16(anim_mgr_offset, unit + 0x12au);
    const std::uint32_t tag_off = frame.tag_offset(def_datum);
    const std::uint32_t unit_def = memory.load32(unit_def_ptr, tag_off + tags0 + 0x08u);
    frame.prepare_first_e65a0();
    memory.store32(unit_def_save, frame.local(0x18u), unit_def);
    const std::uint32_t anim_mgr = frame.compute_anim_mgr(anim_off);
    memory.store8(flag_out_init, frame.local(0x13u), 0u);

    if (frame.call_e65a0_initial()) {
        const std::uint32_t c1 = memory.load8(unit_c1_flag, unit + 0xc1u);
        if (frame.is_unit_c1_clear(c1)) {
            const std::uint32_t h1 = memory.load32(object_headers_clear29, globals::object_headers);
            const std::uint32_t d1 = memory.load32(object_data_clear29, h1 + 0x44u);
            std::uint32_t u1 = memory.load32(unit_ptr_clear29, slot_off + d1 + 0x08u);
            const std::uint32_t oflags = memory.load32(obj_flags_clear29_check, u1 + 0x04u);
            const bool bit29_set = frame.test_obj_bit29_clear_path(oflags);
            memory.store32(unit_reload_save, frame.local(0x14u), u1);
            if (bit29_set) {
                if (frame.handle_not_none_clear29()) {
                    const std::uint32_t f112 = memory.load16(unit_112_clear29, u1 + 0x112u);
                    if (frame.field_112_not_none_clear29(f112)) {
                        const std::uint32_t oflags2 = memory.load32(obj_flags_clear29_recheck, u1 + 0x04u);
                        if (frame.recheck_obj_bit29(oflags2)) {
                            frame.call_c1a70();
                            u1 = memory.load32(unit_reload_after_c1a70, frame.local(0x14u));
                        }
                        const std::uint32_t cur = memory.load32(obj_flags_clear29_read, u1 + 0x04u);
                        memory.store32(obj_flags_clear29_write, u1 + 0x04u, frame.clear_bit29(cur));
                    }
                }
                frame.trigger_airborne_transition_and_return();
                return;
            }
        }
    }

    const std::uint32_t f0 = memory.load32(anim_field_0, anim_mgr + 0x00u);
    bool enter_set29 = frame.anim_field0_is_none(f0);
    if (!enter_set29) {
        const std::uint32_t f6 = memory.load16(anim_field_6, anim_mgr + 0x06u);
        enter_set29 = frame.anim_field6_is_none(f6);
    }
    if (!enter_set29) {
        const std::uint32_t f11 = memory.load8(anim_field_11, anim_mgr + 0x11u);
        enter_set29 = frame.anim_field11_nonzero(f11);
    }

    if (enter_set29) {
        const std::uint32_t h2 = memory.load32(object_headers_set29, globals::object_headers);
        const std::uint32_t d2 = memory.load32(object_data_set29, h2 + 0x44u);
        const std::uint32_t u2 = memory.load32(unit_ptr_set29, slot_off + d2 + 0x08u);
        const std::uint32_t oflags = memory.load32(obj_flags_set29_check, u2 + 0x04u);
        if (frame.obj_bit29_clear_for_set(oflags)) {
            const std::uint32_t cur_act = memory.load32(anim_cur_action_set29, anim_mgr + 0x7cu);
            if (frame.anim_action_not_42_for_set(cur_act)) {
                if (frame.handle_not_none_set29()) {
                    const std::uint32_t f112 = memory.load16(unit_112_set29, u2 + 0x112u);
                    if (frame.field_112_not_none_set29(f112)) {
                        const std::uint32_t cur = memory.load32(obj_flags_set29_read, u2 + 0x04u);
                        memory.store32(obj_flags_set29_write, u2 + 0x04u, frame.set_bit29(cur));
                    }
                }
                (void)memory.load8(flag_out_early_load, frame.local(0x13u));
                frame.finish_early_flag();
                return;
            }
        }
    }

    const std::uint32_t b34b = memory.load8(unit_34b_load, unit + 0x34bu);
    if (frame.is_34b_nonzero(b34b)) {
        const std::uint32_t out_s = memory.load32(out_state_34b_ptr, frame.local(0x20u));
        memory.store32(out_34b_mode_store, out_s + 0x00u, actions::anim_mode_any);
        memory.store32(out_34b_action_store, out_s + 0x04u, actions::anim_fallback);
        memory.store8(out_34b_b8_store, out_s + 0x08u, 0u);
        memory.store8(out_34b_b9_store, out_s + 0x09u, 0u);
        const std::uint32_t b34b_again = memory.load8(unit_34b_cmp_one, unit + 0x34bu);
        if (frame.is_34b_one(b34b_again)) {
            frame.finish_34b_one();
            return;
        }
        (void)memory.load8(flag_out_early_load, frame.local(0x13u));
        frame.finish_early_flag();
        return;
    }

    std::uint32_t out_state_ecx = 0u;
    if (frame.call_e65a0_second() && frame.query_has_anim_42()) {
        const std::uint32_t cur_act = memory.load32(anim_cur_action_42, anim_mgr + 0x7cu);
        if (frame.cur_action_is_42(cur_act))
            frame.call_e5e60();
        const std::uint32_t f6c = memory.load8(anim_6c_check, anim_mgr + 0x6cu);
        if (frame.is_anim_6c_set(f6c)) {
            const std::uint32_t cur6c = memory.load8(anim_6c_read, anim_mgr + 0x6cu);
            memory.store8(anim_6c_write, anim_mgr + 0x6cu, frame.clear_anim_6c_bit0(cur6c));
        }
        out_state_ecx = memory.load32(out_state_42_ptr, frame.local(0x20u));
        memory.store32(out_42_action_store, out_state_ecx + 0x04u, actions::anim_airborne);
        frame.set_al_one_for_tail();
    } else {
        const std::uint32_t cur_act = memory.load32(anim_cur_action_fallback, anim_mgr + 0x7cu);
        if (frame.fallback_cur_action_is_42(cur_act)) {
            frame.zero_xmm0();
            const std::uint32_t ctrl = memory.load32(control_ptr_load, frame.local(0x24u));
            frame.push_unit_70();
            memory.store32(unit_3a0_zero_store, unit + 0x3a0u, 0u);
            frame.stage_1edda0_regs();
            memory.store32(control_28_zero_store, ctrl + 0x28u, 0u);
            frame.call_1edda0();
        }
        const std::uint32_t out_eax = memory.load32(out_state_fb_ptr_eax, frame.local(0x20u));
        out_state_ecx = memory.load32(out_state_fb_ptr_ecx, frame.local(0x20u));
        memory.store32(out_fb_action_store, out_eax + 0x04u, actions::anim_fallback);
        (void)memory.load8(flag_out_fb_load, frame.local(0x13u));
    }

    const std::uint32_t u10a = memory.load8(unit_10a_tail, unit + 0x10au);
    if (frame.tail_obj_bit2_clear(u10a)) {
        const std::uint32_t udef = memory.load32(unit_def_tail_load, frame.local(0x18u));
        const std::uint32_t d1f0 = memory.load32(unit_def_1f0_tail, udef + 0x1f0u);
        if (frame.tail_def_bit10_set(d1f0)) {
            const std::uint32_t h3 = memory.load32(object_headers_tail, globals::object_headers);
            const std::uint32_t d3 = memory.load32(object_data_tail, h3 + 0x44u);
            const std::uint32_t u3 = memory.load32(unit_ptr_tail, d3 + slot_off + 0x08u);
            const std::uint32_t b39d = memory.load8(unit_39d_tail, u3 + 0x39du);
            if (frame.tail_39d_nonzero(b39d)) {
                frame.pop_inner_for_tail_override();
                memory.store32(out_tail_mode_store, out_state_ecx + 0x00u, actions::anim_tail_mode);
                memory.store32(out_tail_action_store, out_state_ecx + 0x04u, actions::anim_tail_action);
                memory.store8(out_tail_b8_store, out_state_ecx + 0x08u, 1u);
                memory.store8(out_tail_b9_store, out_state_ecx + 0x09u, 1u);
                frame.finish_tail_override();
                return;
            }
        }
    }

    frame.pop_inner_for_tail_clear();
    memory.store8(out_tail_clear_b9_store, out_state_ecx + 0x09u, 0u);
    frame.finish_tail_clear();
}

} // namespace halo2::native_unit_airborne_anim_update
