#pragma once
// Native TU1.5 profile binding slot update dispatcher (53840).
// If both global enable flags (0x4D61D8 and 0x48377C) are non-zero, computes
// preset pointer (ecx << 4) + 0x449F08 and invokes 55E30 on device block 0x483778.
#include <cstdint>

namespace halo2::native_profile_binding_dispatch_slot_update {

struct profile_binding_dispatch_slot_update {
    static constexpr std::uint32_t global_enabled = 0x4d61d8u;
    static constexpr std::uint32_t device_enabled = 0x48377cu;
    static constexpr std::uint32_t preset_table_base = 0x449f08u;
    static constexpr std::uint32_t device_block = 0x483778u;
    static constexpr std::uint32_t apply_target = 0x55e30u;
    static constexpr std::uint32_t pop_bytes = 4u;

    enum class Access : unsigned {
        global_flag_read,
        device_flag_read,
        arg_slot_read,
    };

    enum class Outcome : unsigned {
        global_disabled,
        device_disabled,
        dispatched_update,
    };

    template<class Memory, class Port>
    static Outcome run(Memory &memory, Port &port) {
        using enum Access;
        const std::uint8_t g = memory.load8(global_flag_read, global_enabled);
        if (!port.is_nonzero8(g, 0x53845u)) {
            port.finish(pop_bytes);
            return Outcome::global_disabled;
        }
        const std::uint8_t d = memory.load8(device_flag_read, device_enabled);
        if (!port.is_nonzero8(d, 0x5384eu)) {
            port.finish(pop_bytes);
            return Outcome::device_disabled;
        }
        const std::uint32_t slot = memory.load32(arg_slot_read, port.esp_val() + 4u);
        port.call_apply_update(slot, preset_table_base, device_block, apply_target);
        port.finish(pop_bytes);
        return Outcome::dispatched_update;
    }
};
} // namespace halo2::native_profile_binding_dispatch_slot_update
