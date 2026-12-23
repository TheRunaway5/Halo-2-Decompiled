#pragma once
// Pure native domain logic for unit or mounted-vehicle weapon resolution (E77D0).
#include <cstdint>

namespace halo2::native_ai_object_callbacks_resolve_unit_or_vehicle_weapon {

inline constexpr std::uint32_t kObjectHeaderArrayPtrAddr = 0x4ecbd0u;
inline constexpr std::uint32_t kFindActiveWeaponTarget = 0xce260u;

namespace ai_object_callbacks_resolve_unit_or_vehicle_weapon {

enum class Access : unsigned {
    obj_hdr_r,
    obj_data_1_r,
    unit_datum_1_r,
    parent_handle_r,
    parent_datum_r,
    parent_type_r,
    parent_driver_r,
    obj_data_2_r,
    unit_datum_2_r,
    unit_wslot_r,
    unit_weapon_r,
};

enum class Outcome : unsigned {
    vehicle_weapon_found,
    unit_own_weapon,
    no_weapon,
};

template<class Memory, class Adapter>
Outcome run(Memory &memory, Adapter &adapter) {
    adapter.push_ebp();
    const std::uint32_t ohdr = memory.load32(Access::obj_hdr_r, kObjectHeaderArrayPtrAddr);
    const std::uint32_t odata1 = memory.load32(Access::obj_data_1_r, ohdr + 0x44u);
    const std::uint32_t uslot12 = adapter.compute_unit_slot12();
    const std::uint32_t udatum = memory.load32(Access::unit_datum_1_r, odata1 + uslot12 + 8u);
    const std::uint32_t parent = memory.load32(Access::parent_handle_r, udatum + 0x14u);
    if (adapter.check_parent_and_push_edi(parent)) {
        const std::uint32_t pslot3 = adapter.parent_slot3(parent);
        const std::uint32_t pdatum = memory.load32(Access::parent_datum_r, odata1 + pslot3 * 4u + 8u);
        const std::uint8_t ptype = memory.load8(Access::parent_type_r, pdatum + 0xaau);
        if (adapter.is_unit_type(ptype)) {
            const std::uint32_t drv = memory.load32(Access::parent_driver_r, pdatum + 0x24cu);
            if (adapter.matches_unit_ebx(drv)) {
                if (adapter.call_find_vehicle_weapon(parent)) {
                    adapter.finish();
                    return Outcome::vehicle_weapon_found;
                }
            }
        }
    }
    const std::uint32_t odata2 = memory.load32(Access::obj_data_2_r, ohdr + 0x44u);
    const std::uint32_t udatum2 = memory.load32(Access::unit_datum_2_r, odata2 + uslot12 + 8u);
    const std::uint8_t w8 = memory.load8(Access::unit_wslot_r, udatum2 + 0x212u);
    if (!adapter.init_neg1_and_has_wslot(w8)) {
        adapter.finish();
        return Outcome::no_weapon;
    }
    const std::uint32_t widx = adapter.sign_extend_wslot();
    (void)memory.load32(Access::unit_weapon_r, udatum2 + 0x218u + widx * 4u);
    adapter.finish();
    return Outcome::unit_own_weapon;
}

} // namespace ai_object_callbacks_resolve_unit_or_vehicle_weapon
} // namespace halo2::native_ai_object_callbacks_resolve_unit_or_vehicle_weapon
