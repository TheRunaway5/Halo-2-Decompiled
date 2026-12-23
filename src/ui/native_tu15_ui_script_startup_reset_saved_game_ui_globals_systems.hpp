#pragma once
// Pure native logic for saved-game UI singleton reset (0x0014A1FF).
#include <cstddef>
#include <cstdint>

namespace halo2::native_ui_script_startup_reset_saved_game_ui_globals {

inline constexpr std::uint32_t kContextBaseAddr = 0x55c428u;
inline constexpr std::uint32_t kHeaderWidgetAddr = 0x55c454u;
inline constexpr std::uint32_t kSlotWidgetsAddr = 0x55c4bcu;
inline constexpr std::uint32_t kBaseWidgetsAddr = 0x55c5fcu;
inline constexpr std::uint32_t kItemWidgetsAddr = 0x55c714u;
inline constexpr std::uint32_t kMetadataWidgetAddr = 0x55c82cu;
inline constexpr std::uint32_t kListWidgetAddr = 0x55c870u;
inline constexpr std::uint32_t kPrimaryWidgetAddr = 0x55ca38u;
inline constexpr std::uint32_t kAuxClearTableAddr = 0x4fad90u;
inline constexpr std::uint32_t kResetHeaderWidgetTarget = 0x23b670u;
inline constexpr std::uint32_t kResetBaseWidgetTarget = 0x23b844u;
inline constexpr std::uint32_t kResetUserProfilesTarget = 0x192380u;
inline constexpr std::uint32_t kInvalidIndex = 0xffffffffu;
inline constexpr std::uint32_t kWidgetSlotCount = 5u;
inline constexpr std::uint32_t kLastWidgetSlot = 4u;

struct SavedGameGlobalsPrefix {
    std::uint32_t status_flags;
    std::uint8_t flag_04;
    std::uint8_t flag_05;
    std::uint8_t flag_06;
    std::uint8_t flag_07;
    std::uint8_t flag_08;
    std::uint8_t pad_09[3];
    std::uint32_t counter_0c;
    std::uint8_t sentinel_10;
    std::uint8_t pad_11[3];
    std::uint32_t timer_a;
    std::uint32_t timer_b;
    std::uint32_t timer_c;
};
static_assert(offsetof(SavedGameGlobalsPrefix, status_flags) == 0x0u);
static_assert(offsetof(SavedGameGlobalsPrefix, flag_04) == 0x4u);
static_assert(offsetof(SavedGameGlobalsPrefix, flag_08) == 0x8u);
static_assert(offsetof(SavedGameGlobalsPrefix, counter_0c) == 0xcu);
static_assert(offsetof(SavedGameGlobalsPrefix, sentinel_10) == 0x10u);
static_assert(offsetof(SavedGameGlobalsPrefix, timer_a) == 0x14u);
static_assert(offsetof(SavedGameGlobalsPrefix, timer_b) == 0x18u);
static_assert(offsetof(SavedGameGlobalsPrefix, timer_c) == 0x1cu);

namespace ui_script_startup_reset_saved_game_ui_globals {

enum class Access : unsigned {
    status_flags_r,
    status_flags_w,
    flag_04_w,
    flag_05_w,
    flag_06_w,
    flag_07_w,
    flag_08_w,
    counter_0c_w,
    sentinel_10_w,
    timer_a_w,
    timer_b_w,
    timer_c_w,
    slot_vtable_r,
    slot_vfn_r,
    slot_index_w,
    base_vtable_r,
    base_vfn_r,
    item_vtable_r,
    base_index_w,
    item_vfn_r,
    item_index_w,
    meta_index_w,
    list_index_w,
    primary_index_w,
    block_cafc_w,
    field_cb74_w,
    field_cb78_w,
    block_cb7c_w,
    tail_cb7c_w,
    block_d21e_w,
    tail_d21e_w,
    d2b0_0_w,
    d2b0_1_w,
    d2b0_2_w,
    flag_d648_w,
    flag_d65c_w,
    field_d68c_w,
    aux_clear_w,
    flag_c430_again_w,
    inv_d32c_w,
    inv_d460_w,
    inv_d464_w,
    inv_d64c_w,
    inv_d650_w,
    inv_d654_w,
    inv_d658_w,
    d65e_0_w,
    d65e_1_w,
    d65e_2_w,
    d65e_3_w,
};

enum class Outcome : unsigned {
    reset_forward,
    reset_backward,
};

template<class Memory, class Control>
Outcome run(Memory &memory, Control &control) {
    const std::uint32_t zero_f = control.zero_xmm();
    const std::uint32_t old_flags = memory.load32(Access::status_flags_r, kContextBaseAddr);
    const std::uint32_t new_flags = control.or_invalid_flags(old_flags);
    memory.store32(Access::status_flags_w, kContextBaseAddr, new_flags);
    control.enter_and_init_header_arg();
    memory.store8(Access::flag_04_w, kContextBaseAddr + std::uint32_t(offsetof(SavedGameGlobalsPrefix, flag_04)), 0u);
    memory.store8(Access::flag_05_w, kContextBaseAddr + std::uint32_t(offsetof(SavedGameGlobalsPrefix, flag_05)), 0u);
    memory.store8(Access::flag_06_w, kContextBaseAddr + std::uint32_t(offsetof(SavedGameGlobalsPrefix, flag_06)), 0u);
    memory.store8(Access::flag_07_w, kContextBaseAddr + std::uint32_t(offsetof(SavedGameGlobalsPrefix, flag_07)), 0u);
    memory.store8(Access::flag_08_w, kContextBaseAddr + std::uint32_t(offsetof(SavedGameGlobalsPrefix, flag_08)), 0u);
    memory.store32(Access::counter_0c_w, kContextBaseAddr + std::uint32_t(offsetof(SavedGameGlobalsPrefix, counter_0c)), 0u);
    memory.store8(Access::sentinel_10_w, kContextBaseAddr + std::uint32_t(offsetof(SavedGameGlobalsPrefix, sentinel_10)), 0xffu);
    memory.store32(Access::timer_a_w, kContextBaseAddr + std::uint32_t(offsetof(SavedGameGlobalsPrefix, timer_a)), zero_f);
    memory.store32(Access::timer_b_w, kContextBaseAddr + std::uint32_t(offsetof(SavedGameGlobalsPrefix, timer_b)), zero_f);
    memory.store32(Access::timer_c_w, kContextBaseAddr + std::uint32_t(offsetof(SavedGameGlobalsPrefix, timer_c)), zero_f);
    control.call_reset_header();
    std::uint32_t slot = control.begin_widget_loop();
    do {
        const std::uint32_t slot_off = control.scale_slot_64(slot);
        const std::uint32_t slot_vt = memory.load32(Access::slot_vtable_r, kSlotWidgetsAddr + slot_off);
        const std::uint32_t slot_fn = memory.load32(Access::slot_vfn_r, slot_vt);
        control.call_slot_vfn(slot_fn);
        memory.store32(Access::slot_index_w, kSlotWidgetsAddr + 4u + slot_off, slot);
        const std::uint32_t base_off = control.scale_slot_56(slot);
        const std::uint32_t base_vt = memory.load32(Access::base_vtable_r, kBaseWidgetsAddr + base_off);
        const std::uint32_t base_fn = memory.load32(Access::base_vfn_r, base_vt);
        control.call_base_vfn(base_fn);
        const std::uint32_t item_vt = memory.load32(Access::item_vtable_r, kItemWidgetsAddr + base_off);
        memory.store32(Access::base_index_w, kBaseWidgetsAddr + 4u + base_off, slot);
        const std::uint32_t item_fn = memory.load32(Access::item_vfn_r, item_vt);
        control.call_item_vfn(item_fn);
        const bool is_last = control.compare_is_last_slot(slot);
        memory.store32(Access::item_index_w, kItemWidgetsAddr + 4u + base_off, slot);
        if (is_last) {
            control.call_reset_metadata();
            memory.store32(Access::meta_index_w, kMetadataWidgetAddr + 4u, kLastWidgetSlot);
            control.call_reset_list();
            memory.store32(Access::list_index_w, kListWidgetAddr + 4u, kLastWidgetSlot);
            control.call_reset_primary();
            memory.store32(Access::primary_index_w, kPrimaryWidgetAddr + 4u, kLastWidgetSlot);
        }
    } while (control.advance_widget_slot(slot));

    control.call_reset_profiles();
    const bool backward = control.direction_backward();
    const std::uint32_t step4 = backward ? 0xfffffffcu : 4u;
    const std::uint32_t step2 = backward ? 0xfffffffeu : 2u;

    std::uint32_t dst = control.begin_cafc_clear();
    for (std::uint32_t left = 0x1eu; left > 0u; --left) {
        memory.store32(Access::block_cafc_w, dst, 0u);
        dst += step4;
        control.step_rep_stosd(dst, left - 1u);
    }
    memory.store32(Access::field_cb74_w, 0x55cb74u, kInvalidIndex);
    memory.store32(Access::field_cb78_w, 0x55cb78u, kInvalidIndex);
    dst = control.begin_cb7c_clear();
    for (std::uint32_t left = 0x1a8u; left > 0u; --left) {
        memory.store32(Access::block_cb7c_w, dst, 0u);
        dst += step4;
        control.step_rep_stosd(dst, left - 1u);
    }
    memory.store16(Access::tail_cb7c_w, dst, 0u); dst += step2; control.set_edi(dst);

    dst = control.begin_d21e_clear();
    for (std::uint32_t left = 0x24u; left > 0u; --left) {
        memory.store32(Access::block_d21e_w, dst, 0u);
        dst += step4;
        control.step_rep_stosd(dst, left - 1u);
    }
    memory.store16(Access::tail_d21e_w, dst, 0u); dst += step2; control.set_edi(dst);

    dst = control.begin_d2b0_clear();
    memory.store32(Access::d2b0_0_w, dst, 0u); dst += step4; control.set_edi(dst);
    memory.store32(Access::d2b0_1_w, dst, 0u); dst += step4; control.set_edi(dst);
    memory.store32(Access::d2b0_2_w, dst, 0u); dst += step4; control.set_edi(dst);

    control.prepare_aux_clear_regs();
    memory.store8(Access::flag_d648_w, 0x55d648u, 0u);
    memory.store8(Access::flag_d65c_w, 0x55d65cu, 0u);
    memory.store32(Access::field_d68c_w, 0x55d68cu, 0u);
    dst = control.set_aux_clear_dst();
    for (std::uint32_t left = 8u; left > 0u; --left) {
        memory.store32(Access::aux_clear_w, dst, 0u);
        dst += step4;
        control.step_rep_stosd(dst, left - 1u);
    }
    memory.store8(Access::flag_c430_again_w, 0x55c430u, 0u);
    memory.store32(Access::inv_d32c_w, 0x55d32cu, kInvalidIndex);
    memory.store32(Access::inv_d460_w, 0x55d460u, kInvalidIndex);
    memory.store32(Access::inv_d464_w, 0x55d464u, kInvalidIndex);
    memory.store32(Access::inv_d64c_w, 0x55d64cu, kInvalidIndex);
    memory.store32(Access::inv_d650_w, 0x55d650u, kInvalidIndex);
    memory.store32(Access::inv_d654_w, 0x55d654u, kInvalidIndex);
    memory.store32(Access::inv_d658_w, 0x55d658u, kInvalidIndex);
    dst = control.set_d65e_dst();
    memory.store32(Access::d65e_0_w, dst, 0u); dst += step4; control.set_edi(dst);
    memory.store32(Access::d65e_1_w, dst, 0u); dst += step4; control.set_edi(dst);
    memory.store32(Access::d65e_2_w, dst, 0u); dst += step4; control.set_edi(dst);
    memory.store32(Access::d65e_3_w, dst, 0u); dst += step4; control.set_edi(dst);
    control.finish();
    return backward ? Outcome::reset_backward : Outcome::reset_forward;
}

} // namespace ui_script_startup_reset_saved_game_ui_globals
} // namespace halo2::native_ui_script_startup_reset_saved_game_ui_globals
