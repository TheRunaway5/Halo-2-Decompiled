#pragma once
// Native TU1.5 workshop script helper: toggle unit flag bit 0x1000 (11DB00).
// Looks up unit datum in *(0x4ECBD0); sets bit 0x1000 at +0x134 when arg==0,
// clears bit 0x1000 when arg!=0.
#include <cstddef>
#include <cstdint>

namespace halo2::native_workshop_script_unit_set_flag_12 {

struct UnitFlagsLayout {
    std::uint8_t pad0[0x134];
    std::uint32_t unit_flags;
};
static_assert(offsetof(UnitFlagsLayout, unit_flags) == 0x134u);

inline constexpr std::uint32_t kObjectTableGlobal = 0x4ecbd0u;

struct workshop_script_unit_set_flag_12 {
    enum class Access : unsigned {
        obj_tbl_r, obj_data_r, arg_flag_r, obj_ptr_r, flags_r, flags_set_w, flags_clr_w,
    };
    enum class Outcome : unsigned { invalid_handle, flag_set, flag_cleared };

    template<class Memory, class Port>
    static Outcome run(Memory &memory, Port &port) {
        using enum Access;
        const std::uint32_t handle = port.entry_handle();
        if (!port.check_valid(handle)) {
            port.epilog_common();
            return Outcome::invalid_handle;
        }
        const std::uint32_t tbl = memory.load32(obj_tbl_r, kObjectTableGlobal);
        const std::uint32_t data = memory.load32(obj_data_r, tbl + 0x44u);
        const std::uint8_t flag_b = std::uint8_t(memory.load8(arg_flag_r, port.esp() + 4u));
        const std::uint32_t off = port.compute_slot_off(handle);
        const std::uint32_t unit = memory.load32(obj_ptr_r, data + off + 8u);
        const std::uint32_t flags_addr = port.add_flags_off(unit);
        const bool is_zero = port.test_flag_zero(flag_b);
        const std::uint32_t cur = memory.load32(flags_r, flags_addr);
        if (is_zero) {
            memory.store32(flags_set_w, flags_addr, port.set_bit(cur));
            port.epilog_set();
            return Outcome::flag_set;
        }
        memory.store32(flags_clr_w, flags_addr, port.clear_bit(cur));
        port.epilog_common();
        return Outcome::flag_cleared;
    }
};

} // namespace halo2::native_workshop_script_unit_set_flag_12
