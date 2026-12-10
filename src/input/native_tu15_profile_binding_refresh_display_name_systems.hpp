#pragma once
// Native TU1.5 profile display name refresher (193CD1).
// Refreshes the 32-wchar display name at profile+0xC1C (table 0x55D770, stride
// 0xC74): bit 5 formats the Live gamertag (with localized guest suffix via
// 23CBF2 + 142650 if guest bits at +0x478 are set, else plain 142650); bit 4
// copies local profile name (+0x20) via 1425A0; otherwise clears +0xC1C; then
// notifies via routed 192CB7.
#include <cstddef>
#include <cstdint>

namespace halo2::native_profile_binding_refresh_display_name {

struct ProfileBindingRecord {
    std::uint32_t flags;
    std::byte pad0[0x1c];
    std::byte local_name[0x450];
    std::byte live_block[0x8];
    std::uint8_t guest_flags;
    std::byte pad1[0x3];
    std::byte live_gamertag[0x7a0];
    std::uint16_t display_name_head;
    std::byte pad2[0x56];
};
static_assert(offsetof(ProfileBindingRecord, flags) == 0x0u);
static_assert(offsetof(ProfileBindingRecord, local_name) == 0x20u);
static_assert(offsetof(ProfileBindingRecord, live_block) == 0x470u);
static_assert(offsetof(ProfileBindingRecord, guest_flags) == 0x478u);
static_assert(offsetof(ProfileBindingRecord, live_gamertag) == 0x47cu);
static_assert(offsetof(ProfileBindingRecord, display_name_head) == 0xc1cu);
static_assert(sizeof(ProfileBindingRecord) == 0xc74u);

struct profile_binding_refresh_display_name {
    static constexpr std::uint32_t profiles_base = 0x55d770u;
    static constexpr std::uint32_t empty_ascii_name = 0x4486a1u;
    static constexpr std::uint32_t plain_fmt_wide = 0x45fa60u;
    static constexpr std::uint32_t guest_fmt_string_id = 0x2d000231u;
    static constexpr std::uint32_t lookup_string_target = 0x23cbf2u;
    static constexpr std::uint32_t format_wide_target = 0x142650u;
    static constexpr std::uint32_t copy_wide_target = 0x1425a0u;
    static constexpr std::uint32_t notify_target = 0x192cb7u;
    static constexpr std::uint32_t frame_bytes = 0x204u;
    static constexpr std::uint32_t pop_bytes = 4u;

    enum class Access : unsigned {
        arg_user_init_read,
        profile_flags_read,
        guest_flags_test_read,
        guest_flags_load_read,
        local_fmt_head_read,
        local_fmt_head_write,
        guest_num_write,
        guest_num_read,
        display_name_clear_read,
        display_name_clear_write,
        arg_user_notify_read,
    };

    enum class Outcome : unsigned {
        bit5_guest_formatted,
        bit5_plain_formatted,
        bit4_copied_name,
        neither_cleared_name,
    };

    template<class Memory, class Port>
    static Outcome run(Memory &memory, Port &port) {
        using enum Access;
        const std::uint32_t bp = port.enter_frame(frame_bytes);
        const std::uint32_t user_idx = memory.load32(arg_user_init_read, bp + 8u);
        const std::uint32_t profile = port.compute_profile_ptr(
            user_idx, std::uint32_t(sizeof(ProfileBindingRecord)), profiles_base);
        const std::uint32_t flags = memory.load32(
            profile_flags_read, profile + std::uint32_t(offsetof(ProfileBindingRecord, flags)));

        Outcome outcome = Outcome::neither_cleared_name;
        if (port.test_bit5_and_push_esi_edi(flags)) {
            const std::uint32_t live = port.set_live_block(
                profile + std::uint32_t(offsetof(ProfileBindingRecord, live_block)));
            const std::uint32_t eff_live = port.cmovnz_live(live, 0x193d02u);
            const std::uint8_t gf = memory.load8(guest_flags_test_read, eff_live + 8u);
            if (port.test_guest_bits(gf)) {
                outcome = Outcome::bit5_guest_formatted;
                const std::uint32_t eff2 = port.cmovnz_live(live, 0x193d0fu);
                const std::uint8_t gf2 = memory.load8(guest_flags_load_read, eff2 + 8u);
                const std::uint32_t fmt_buf = bp - frame_bytes;
                const std::uint16_t old_head = memory.load16(local_fmt_head_read, fmt_buf);
                memory.store16(local_fmt_head_write, fmt_buf, port.zero_u16(old_head));
                const std::uint32_t guest_num = port.mask_guest_num(gf2);
                memory.store32(guest_num_write, bp - 4u, guest_num);
                port.call_lookup_string(fmt_buf, guest_fmt_string_id, lookup_string_target);

                const std::uint32_t name_arg = port.select_name_arg(live, empty_ascii_name, 0x193d38u);
                port.push_guest_name_arg(name_arg);
                const std::uint16_t gnum16 = memory.load16(guest_num_read, bp - 4u);
                port.call_format_guest(
                    gnum16, fmt_buf, profile + std::uint32_t(offsetof(ProfileBindingRecord, display_name_head)),
                    format_wide_target);
            } else {
                outcome = Outcome::bit5_plain_formatted;
                const std::uint32_t name_arg = port.select_name_arg(live, empty_ascii_name, 0x193d64u);
                port.call_format_plain(
                    name_arg, plain_fmt_wide,
                    profile + std::uint32_t(offsetof(ProfileBindingRecord, display_name_head)),
                    format_wide_target);
            }
        } else if (port.test_bit4(flags)) {
            outcome = Outcome::bit4_copied_name;
            port.call_copy_wide(
                profile + std::uint32_t(offsetof(ProfileBindingRecord, local_name)),
                profile + std::uint32_t(offsetof(ProfileBindingRecord, display_name_head)),
                copy_wide_target);
        } else {
            const std::uint32_t disp_addr = profile + std::uint32_t(offsetof(ProfileBindingRecord, display_name_head));
            const std::uint16_t old_ch = memory.load16(display_name_clear_read, disp_addr);
            memory.store16(display_name_clear_write, disp_addr, port.zero_u16(old_ch));
        }

        const std::uint32_t notify_user = memory.load32(arg_user_notify_read, bp + 8u);
        port.call_notify(notify_user, notify_target);
        port.finish(pop_bytes);
        return outcome;
    }
};
} // namespace halo2::native_profile_binding_refresh_display_name
