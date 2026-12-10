#pragma once
// Native TU1.5 controller profile block initializer (156320).
// Zeroes 0x24 dwords (0x90 bytes) at EDX (direction-flag aware), zeroes nested
// sub-blocks at +0x40 and +0x70, and writes default sentinel flags/indices
// across offsets +0x7C..+0x8F.
#include <cstddef>
#include <cstdint>

namespace halo2::native_profile_binding_init_controller_profile {

struct ControllerProfileBlock {
    std::byte pad0[0x40];
    std::uint32_t sub_a[4];
    std::byte pad1[0x20];
    std::uint32_t sub_b[3];
    std::uint8_t flag_7c;
    std::uint8_t flag_7d;
    std::uint8_t sentinel_7e;
    std::uint8_t sentinel_7f;
    std::byte pad2[0x4];
    std::uint32_t sentinel_84;
    std::uint16_t sentinel_88;
    std::uint16_t sentinel_8a;
    std::uint32_t sentinel_8c;
};
static_assert(offsetof(ControllerProfileBlock, sub_a) == 0x40u);
static_assert(offsetof(ControllerProfileBlock, sub_b) == 0x70u);
static_assert(offsetof(ControllerProfileBlock, flag_7c) == 0x7cu);
static_assert(offsetof(ControllerProfileBlock, flag_7d) == 0x7du);
static_assert(offsetof(ControllerProfileBlock, sentinel_7e) == 0x7eu);
static_assert(offsetof(ControllerProfileBlock, sentinel_7f) == 0x7fu);
static_assert(offsetof(ControllerProfileBlock, sentinel_84) == 0x84u);
static_assert(offsetof(ControllerProfileBlock, sentinel_88) == 0x88u);
static_assert(offsetof(ControllerProfileBlock, sentinel_8a) == 0x8au);
static_assert(offsetof(ControllerProfileBlock, sentinel_8c) == 0x8cu);
static_assert(sizeof(ControllerProfileBlock) == 0x90u);

struct profile_binding_init_controller_profile {
    static constexpr std::uint32_t clear_dwords = 0x24u;

    enum class Access : unsigned {
        zero_dword_write,
        sub_a0_write,
        sub_a1_write,
        sub_a2_write,
        sub_a3_write,
        sub_b0_write,
        sub_b1_write,
        sub_b2_write,
        flag_7c_write,
        sentinel_7e_write,
        sentinel_7f_write,
        sentinel_84_write,
        sentinel_8c_write,
        sentinel_88_write,
        sentinel_8a_write,
        flag_7d_write,
    };

    enum class Outcome : unsigned {
        initialized,
    };

    template<class Memory, class Port>
    static Outcome run(Memory &memory, Port &port) {
        using enum Access;
        const std::uint32_t base = port.edx_val();
        std::uint32_t dst = port.setup_stosd(base, clear_dwords);
        const std::uint32_t step = port.df_set() ? 0xfffffffcu : 4u;
        for (std::uint32_t i = 0u; i < clear_dwords; ++i) {
            memory.store32(zero_dword_write, dst, 0u);
            dst = port.step_stosd(dst, step);
        }

        const std::uint32_t sub_a = port.set_ecx(base + std::uint32_t(offsetof(ControllerProfileBlock, sub_a)), 0x15632cu);
        memory.store32(sub_a0_write, sub_a + 0u, 0u);
        memory.store32(sub_a1_write, sub_a + 4u, 0u);
        memory.store32(sub_a2_write, sub_a + 8u, 0u);
        memory.store32(sub_a3_write, sub_a + 12u, 0u);

        const std::uint32_t sub_b = port.set_ecx(base + std::uint32_t(offsetof(ControllerProfileBlock, sub_b)), 0x15633au);
        memory.store32(sub_b0_write, sub_b + 0u, 0u);
        memory.store32(sub_b1_write, sub_b + 4u, 0u);
        memory.store32(sub_b2_write, sub_b + 8u, 0u);

        port.set_neg1_eax_and_zero_cl();
        memory.store8(flag_7c_write, base + std::uint32_t(offsetof(ControllerProfileBlock, flag_7c)), 0u);
        memory.store8(sentinel_7e_write, base + std::uint32_t(offsetof(ControllerProfileBlock, sentinel_7e)), 0xffu);
        memory.store8(sentinel_7f_write, base + std::uint32_t(offsetof(ControllerProfileBlock, sentinel_7f)), 0xffu);
        memory.store32(sentinel_84_write, base + std::uint32_t(offsetof(ControllerProfileBlock, sentinel_84)), 0xffffffffu);
        memory.store32(sentinel_8c_write, base + std::uint32_t(offsetof(ControllerProfileBlock, sentinel_8c)), 0xffffffffu);
        memory.store16(sentinel_88_write, base + std::uint32_t(offsetof(ControllerProfileBlock, sentinel_88)), 0xffffu);
        memory.store16(sentinel_8a_write, base + std::uint32_t(offsetof(ControllerProfileBlock, sentinel_8a)), 0xffffu);
        memory.store8(flag_7d_write, base + std::uint32_t(offsetof(ControllerProfileBlock, flag_7d)), 0u);

        port.finish();
        return Outcome::initialized;
    }
};
} // namespace halo2::native_profile_binding_init_controller_profile
