#pragma once
// Native TU1.5 profile binding slot value setter (54FB0).
// If both global enable flags (0x4D61D8 and 0x48377C) are non-zero, writes arg0
// into the per-user binding table at 0x4D61C8 + ecx * 4.
#include <cstdint>

namespace halo2::native_profile_binding_set_slot_value {

struct profile_binding_set_slot_value {
    static constexpr std::uint32_t global_enabled = 0x4d61d8u;
    static constexpr std::uint32_t device_enabled = 0x48377cu;
    static constexpr std::uint32_t slot_table_base = 0x4d61c8u;
    static constexpr std::uint32_t pop_bytes = 4u;

    enum class Access : unsigned {
        global_flag_read,
        device_flag_read,
        arg_value_read,
        slot_value_write,
    };

    enum class Outcome : unsigned {
        global_disabled,
        device_disabled,
        stored_slot_value,
    };

    template<class Memory, class Port>
    static Outcome run(Memory &memory, Port &port) {
        using enum Access;
        const std::uint8_t g = memory.load8(global_flag_read, global_enabled);
        if (!port.is_nonzero8(g, 0x54fb5u)) {
            port.finish(pop_bytes);
            return Outcome::global_disabled;
        }
        const std::uint8_t d = memory.load8(device_flag_read, device_enabled);
        if (!port.is_nonzero8(d, 0x54fbeu)) {
            port.finish(pop_bytes);
            return Outcome::device_disabled;
        }
        const std::uint32_t val = memory.load32(arg_value_read, port.esp_val() + 4u);
        memory.store32(slot_value_write, slot_table_base + port.ecx_val() * 4u, val);
        port.finish(pop_bytes);
        return Outcome::stored_slot_value;
    }
};
} // namespace halo2::native_profile_binding_set_slot_value
