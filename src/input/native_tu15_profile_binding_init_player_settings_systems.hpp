#pragma once
// Native TU1.5 player profile settings initializer (1AA360).
// Zeroes 0x78 dwords (0x1E0 bytes) at EDX (direction-flag aware), then sets
// default sensitivity, look/voice/control bytes, and enables flag bit 0 at +4.
#include <cstddef>
#include <cstdint>

namespace halo2::native_profile_binding_init_player_settings {

struct PlayerProfileSettings {
    std::byte pad0[0x4];
    std::uint32_t flags;
    std::byte pad1[0xf4];
    std::uint32_t field_fc;
    std::uint8_t field_100;
    std::uint8_t field_101;
    std::uint8_t field_102;
    std::byte pad2[0x15];
    std::uint8_t field_118;
    std::uint8_t field_119;
    std::uint8_t field_11a;
    std::uint8_t field_11b;
    std::byte pad3[0x1];
    std::uint8_t field_11d;
    std::uint8_t field_11e;
    std::byte pad4[0xc1];
};
static_assert(offsetof(PlayerProfileSettings, flags) == 0x4u);
static_assert(offsetof(PlayerProfileSettings, field_fc) == 0xfcu);
static_assert(offsetof(PlayerProfileSettings, field_100) == 0x100u);
static_assert(offsetof(PlayerProfileSettings, field_101) == 0x101u);
static_assert(offsetof(PlayerProfileSettings, field_102) == 0x102u);
static_assert(offsetof(PlayerProfileSettings, field_118) == 0x118u);
static_assert(offsetof(PlayerProfileSettings, field_11b) == 0x11bu);
static_assert(offsetof(PlayerProfileSettings, field_11e) == 0x11eu);
static_assert(sizeof(PlayerProfileSettings) == 0x1e0u);

struct profile_binding_init_player_settings {
    static constexpr std::uint32_t clear_dwords = 0x78u;

    enum class Access : unsigned {
        zero_dword_write,
        field_118_write,
        field_119_write,
        field_11a_write,
        field_11b_write,
        field_11d_write,
        field_11e_write,
        flags_read,
        flags_write,
        field_102_write,
        field_fc_write,
        field_100_write,
        field_101_write,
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

        port.set_cl_ten();
        memory.store8(field_118_write, base + std::uint32_t(offsetof(PlayerProfileSettings, field_118)), 0xau);
        memory.store8(field_119_write, base + std::uint32_t(offsetof(PlayerProfileSettings, field_119)), 0u);
        memory.store8(field_11a_write, base + std::uint32_t(offsetof(PlayerProfileSettings, field_11a)), 0u);
        memory.store8(field_11b_write, base + std::uint32_t(offsetof(PlayerProfileSettings, field_11b)), 0xau);
        memory.store8(field_11d_write, base + std::uint32_t(offsetof(PlayerProfileSettings, field_11d)), 0u);
        memory.store8(field_11e_write, base + std::uint32_t(offsetof(PlayerProfileSettings, field_11e)), 0u);

        const std::uint32_t flags_addr = base + std::uint32_t(offsetof(PlayerProfileSettings, flags));
        const std::uint32_t cur_flags = memory.load32(flags_read, flags_addr);
        memory.store32(flags_write, flags_addr, port.or32(cur_flags, 1u));

        memory.store8(field_102_write, base + std::uint32_t(offsetof(PlayerProfileSettings, field_102)), 3u);
        memory.store32(field_fc_write, base + std::uint32_t(offsetof(PlayerProfileSettings, field_fc)), 0u);
        memory.store8(field_100_write, base + std::uint32_t(offsetof(PlayerProfileSettings, field_100)), 0u);
        memory.store8(field_101_write, base + std::uint32_t(offsetof(PlayerProfileSettings, field_101)), 0u);

        port.finish();
        return Outcome::initialized;
    }
};
} // namespace halo2::native_profile_binding_init_player_settings
