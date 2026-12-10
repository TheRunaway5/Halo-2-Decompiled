#pragma once
// Native TU1.5 workshop script helper: toggle object flag bit 0x100000 (BE130).
// Looks up object datum in *(0x4ECBD0), sets or clears bit 0x100000 at +0x4,
// and dispatches object flag update hook 0xBABA0.
#include <cstddef>
#include <cstdint>

namespace halo2::native_workshop_script_object_set_flag_20 {

struct ObjectHeaderLayout {
    std::uint32_t tag_index;
    std::uint32_t object_flags;
};
static_assert(offsetof(ObjectHeaderLayout, object_flags) == 0x4u);

inline constexpr std::uint32_t kObjectTableGlobal = 0x4ecbd0u;
inline constexpr std::uint32_t kNotifyHookTarget = 0xbaba0u;

struct workshop_script_object_set_flag_20 {
    enum class Access : unsigned {
        obj_tbl_r, obj_data_r, arg_flag_r, obj_ptr_r, flags_r, flags_set_w, flags_clr_w,
    };
    enum class Outcome : unsigned { invalid_handle, flag_set, flag_cleared };

    template<class Memory, class Port>
    static Outcome run(Memory &memory, Port &port) {
        using enum Access;
        const std::uint32_t handle = port.prolog();
        if (!port.check_valid(handle)) {
            port.epilog_skip();
            return Outcome::invalid_handle;
        }
        const std::uint32_t tbl = memory.load32(obj_tbl_r, kObjectTableGlobal);
        const std::uint32_t data = memory.load32(obj_data_r, tbl + 0x44u);
        const std::uint8_t enable = std::uint8_t(memory.load8(arg_flag_r, port.esp() + 8u));
        const std::uint32_t off = port.compute_slot_off(handle);
        const std::uint32_t obj = memory.load32(obj_ptr_r, data + off + 8u);
        const std::uint32_t flags_addr = port.add_flags_off(obj);
        const bool want_set = port.test_enable(enable);
        const std::uint32_t cur = memory.load32(flags_r, flags_addr);
        if (want_set) {
            memory.store32(flags_set_w, flags_addr, port.set_bit(cur));
            port.call_notify(0xbe162u, 0xbe167u);
            port.epilog_set();
            return Outcome::flag_set;
        }
        memory.store32(flags_clr_w, flags_addr, port.clear_bit(cur));
        port.call_notify(0xbe173u, 0xbe178u);
        port.epilog_skip();
        return Outcome::flag_cleared;
    }
};

} // namespace halo2::native_workshop_script_object_set_flag_20
