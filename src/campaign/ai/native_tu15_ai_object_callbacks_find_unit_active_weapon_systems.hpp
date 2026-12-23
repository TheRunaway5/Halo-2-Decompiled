#pragma once
// Pure native domain logic for recursive unit/passenger active weapon lookup (CE260).
#include <cstdint>

namespace halo2::native_ai_object_callbacks_find_unit_active_weapon {

inline constexpr std::uint32_t kObjectHeaderArrayPtrAddr = 0x4ecbd0u;
inline constexpr std::uint32_t kTagInstancesPtrAddr = 0x4f0414u;
inline constexpr std::uint32_t kSelfRecurseTarget = 0xce260u;

namespace ai_object_callbacks_find_unit_active_weapon {

enum class Access : unsigned {
    arg_unit_r,
    obj_hdr_1_r,
    obj_data_1_r,
    obj_datum_1_r,
    unit_wslot_r,
    unit_weapon_r,
    arg_out_owner_1_r,
    out_owner_w,
    obj_data_2_r,
    obj_datum_2_r,
    first_child_r,
    arg_out_owner_2_r,
    child_data_r,
    child_datum_r,
    child_type_r,
    child_tag_r,
    tag_table_r,
    child_tdef_r,
    child_tflags_r,
    obj_hdr_reload_r,
    child_next_r,
};

enum class Outcome : unsigned {
    direct_weapon_found,
    no_children,
    child_recursed_found,
    not_found_after_children,
};

template<class Memory, class Adapter>
Outcome run(Memory &memory, Adapter &adapter) {
    adapter.push_ebx();
    const std::uint32_t unit_h = memory.load32(Access::arg_unit_r, adapter.esp_off(8u));
    const std::uint32_t slot3 = adapter.save_regs_and_slot3(unit_h);
    std::uint32_t ohdr = memory.load32(Access::obj_hdr_1_r, kObjectHeaderArrayPtrAddr);
    const std::uint32_t odata1 = memory.load32(Access::obj_data_1_r, ohdr + 0x44u);
    const std::uint32_t slot12 = adapter.shift_slot12(slot3);
    const std::uint32_t datum1 = memory.load32(Access::obj_datum_1_r, odata1 + slot12 + 8u);
    const std::uint8_t wslot8 = memory.load8(Access::unit_wslot_r, datum1 + 0x212u);
    std::uint32_t weapon = 0xffffffffu;
    if (adapter.init_neg1_and_has_wslot(wslot8)) {
        const std::uint32_t widx = adapter.sign_extend_wslot();
        weapon = memory.load32(Access::unit_weapon_r, datum1 + 0x218u + widx * 4u);
    }
    if (adapter.copy_ebp_and_is_valid_weapon(weapon)) {
        const std::uint32_t out_owner = memory.load32(Access::arg_out_owner_1_r, adapter.esp_off(0x18u));
        if (adapter.is_nonzero_eax(out_owner)) {
            adapter.pop_edi_before_store();
            memory.store32(Access::out_owner_w, out_owner, unit_h);
            adapter.finish_direct_written();
            return Outcome::direct_weapon_found;
        }
        adapter.finish_common();
        return Outcome::direct_weapon_found;
    }

    const std::uint32_t odata2 = memory.load32(Access::obj_data_2_r, ohdr + 0x44u);
    const std::uint32_t datum2 = memory.load32(Access::obj_datum_2_r, odata2 + slot12 + 8u);
    std::uint32_t child = memory.load32(Access::first_child_r, datum2 + 0x10u);
    if (!adapter.is_valid_edx(child)) {
        adapter.finish_common();
        return Outcome::no_children;
    }
    const std::uint32_t out_owner_arg = memory.load32(Access::arg_out_owner_2_r, adapter.esp_off(0x18u));
    for (;;) {
        const std::uint32_t cslot3 = adapter.child_slot3(child);
        const std::uint32_t cdata = memory.load32(Access::child_data_r, ohdr + 0x44u);
        const std::uint32_t cdatum = memory.load32(Access::child_datum_r, cdata + cslot3 * 4u + 8u);
        const std::uint8_t ctype = memory.load8(Access::child_type_r, cdatum + 0xaau);
        if (adapter.is_unit_type(ctype)) {
            const std::uint32_t ctag = memory.load32(Access::child_tag_r, cdatum + 0u);
            const std::uint32_t ttbl = memory.load32(Access::tag_table_r, kTagInstancesPtrAddr);
            const std::uint32_t ctdef = memory.load32(Access::child_tdef_r, ttbl + adapter.tag_off_ecx(ctag) + 8u);
            const std::uint32_t tflags = memory.load32(Access::child_tflags_r, ctdef + 0xbcu);
            if (adapter.flag_bit27_set(tflags)) {
                const std::uint32_t found = adapter.call_self(out_owner_arg, child);
                if (adapter.set_ebp_and_valid(found)) {
                    adapter.finish_common();
                    return Outcome::child_recursed_found;
                }
                ohdr = memory.load32(Access::obj_hdr_reload_r, kObjectHeaderArrayPtrAddr);
            }
        }
        child = memory.load32(Access::child_next_r, cdatum + 0xcu);
        if (!adapter.is_valid_edx(child)) {
            adapter.finish_common();
            return Outcome::not_found_after_children;
        }
    }
}

} // namespace ai_object_callbacks_find_unit_active_weapon
} // namespace halo2::native_ai_object_callbacks_find_unit_active_weapon
