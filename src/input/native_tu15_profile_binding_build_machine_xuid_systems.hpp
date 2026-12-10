#pragma once
// Native TU1.5 synthetic machine-based XUID builder (14DF40).
// Clears the 12-byte output XUID at ECX, packs 6 machine address bytes from
// 0x4DC431 down to 0x4DC42C with 16-bit/32-bit slot_id (arg0) into the low
// 64 bits (lo/hi dwords), and writes the offline sentinel 0xBAD00000 at +8.
#include <cstddef>
#include <cstdint>

namespace halo2::native_profile_binding_build_machine_xuid {

struct MachineXuid12 {
    std::uint32_t low;
    std::uint32_t high;
    std::uint32_t tag;
};
static_assert(offsetof(MachineXuid12, low) == 0x0u);
static_assert(offsetof(MachineXuid12, high) == 0x4u);
static_assert(offsetof(MachineXuid12, tag) == 0x8u);
static_assert(sizeof(MachineXuid12) == 0xcu);

struct profile_binding_build_machine_xuid {
    static constexpr std::uint32_t mac_base = 0x4dc42cu;
    static constexpr std::uint32_t offline_tag = 0xbad00000u;
    static constexpr std::uint32_t pop_bytes = 4u;

    enum class Access : unsigned {
        clear_low_write,
        clear_high_write,
        clear_tag_write,
        mac_byte5_read,
        mac_byte4_read,
        mac_byte3_read,
        mac_byte2_read,
        mac_byte1_read,
        mac_byte0_read,
        arg_slot_read,
        out_high_write,
        out_low_write,
        out_tag_write,
    };

    enum class Outcome : unsigned {
        built,
    };

    template<class Memory, class Port>
    static Outcome run(Memory &memory, Port &port) {
        using enum Access;
        const std::uint32_t out = port.zero_eax_and_get_out();
        memory.store32(clear_low_write, out + std::uint32_t(offsetof(MachineXuid12, low)), 0u);
        memory.store32(clear_high_write, out + std::uint32_t(offsetof(MachineXuid12, high)), 0u);
        memory.store32(clear_tag_write, out + std::uint32_t(offsetof(MachineXuid12, tag)), 0u);

        const std::uint8_t b5 = memory.load8(mac_byte5_read, mac_base + 5u);
        port.shift_first_byte(b5);
        const std::uint8_t b4 = memory.load8(mac_byte4_read, mac_base + 4u);
        port.merge_second_byte(b4);

        const std::uint8_t b3 = memory.load8(mac_byte3_read, mac_base + 3u);
        port.shift_and_merge_byte(b3, 0x14df72u);
        const std::uint8_t b2 = memory.load8(mac_byte2_read, mac_base + 2u);
        port.shift_and_merge_byte(b2, 0x14df85u);
        const std::uint8_t b1 = memory.load8(mac_byte1_read, mac_base + 1u);
        port.shift_and_merge_byte(b1, 0x14df98u);
        const std::uint8_t b0 = memory.load8(mac_byte0_read, mac_base + 0u);
        port.shift_and_merge_byte(b0, 0x14dfabu);

        const std::uint32_t slot = memory.load32(arg_slot_read, port.esp_val() + 0xcu);
        std::uint32_t lo = 0u;
        std::uint32_t hi = 0u;
        port.shift_and_merge_slot(slot, lo, hi);

        memory.store32(out_high_write, out + std::uint32_t(offsetof(MachineXuid12, high)), hi);
        port.pop_edi();
        memory.store32(out_low_write, out + std::uint32_t(offsetof(MachineXuid12, low)), lo);
        memory.store32(out_tag_write, out + std::uint32_t(offsetof(MachineXuid12, tag)), offline_tag);
        port.finish(pop_bytes);
        return Outcome::built;
    }
};
} // namespace halo2::native_profile_binding_build_machine_xuid
