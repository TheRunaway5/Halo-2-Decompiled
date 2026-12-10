#pragma once
// Native TU1.5 user profile binder (192931).
// Binds a player profile into user slot [ebp+8] (table 0x55D770, stride 0xC74):
// allocates a cache slot via 14DF40 + 65690 if unbound, unregisters previous
// active user via 21DCB0 if changed, copies 0x78 dwords of settings from arg1
// (DF aware), sets bound flag bit 4, updates bound_id (+0x1F8), notifies via
// 193A4C + 193CD1, appends to 0x56B000/0x56AFC0 if changed & valid, and pushes
// controller bindings via 53840 + 54FB0.
#include <cstddef>
#include <cstdint>

namespace halo2::native_profile_binding_bind_user_profile {

struct ProfileBindingRecord {
    std::uint32_t flags;
    std::uint32_t cache_slot;
    std::byte xuid12[0xc];
    std::byte pad0[0x4];
    std::uint32_t settings[0x78];
    std::uint32_t bound_id;
    std::byte pad1[0xa78];
};
static_assert(offsetof(ProfileBindingRecord, flags) == 0x0u);
static_assert(offsetof(ProfileBindingRecord, cache_slot) == 0x4u);
static_assert(offsetof(ProfileBindingRecord, xuid12) == 0x8u);
static_assert(offsetof(ProfileBindingRecord, settings) == 0x18u);
static_assert(offsetof(ProfileBindingRecord, bound_id) == 0x1f8u);
static_assert(sizeof(ProfileBindingRecord) == 0xc74u);

struct SettingsSource {
    std::byte pad0[0x148];
    std::uint32_t preset_index;
    std::uint32_t slot_value;
};
static_assert(offsetof(SettingsSource, preset_index) == 0x148u);
static_assert(offsetof(SettingsSource, slot_value) == 0x14cu);

struct profile_binding_bind_user_profile {
    static constexpr std::uint32_t profiles_base = 0x55d770u;
    static constexpr std::uint32_t active_count_global = 0x56b000u;
    static constexpr std::uint32_t active_entries_offset_base = 0x56afc0u;
    static constexpr std::uint32_t settings_dwords = 0x78u;
    static constexpr std::uint32_t active_entry_stride = 0x44u;
    static constexpr std::uint32_t invalid_id = 0xffffffffu;
    static constexpr std::uint32_t build_xuid_target = 0x14df40u;
    static constexpr std::uint32_t alloc_cache_target = 0x65690u;
    static constexpr std::uint32_t remove_user_target = 0x21dcb0u;
    static constexpr std::uint32_t notify_profile_target = 0x193a4cu;
    static constexpr std::uint32_t refresh_name_target = 0x193cd1u;
    static constexpr std::uint32_t dispatch_slot_target = 0x53840u;
    static constexpr std::uint32_t set_slot_target = 0x54fb0u;
    static constexpr std::uint32_t pop_bytes = 12u;

    enum class Access : unsigned {
        arg_user_init_read,
        profile_flags_read,
        arg_new_id_cmp_read,
        old_bound_id_cmp_read,
        changed_clear_write,
        changed_set_write,
        arg_user_xuid_read,
        bound_id_or_read,
        bound_id_or_write,
        cache_slot_write,
        changed_remove_read,
        old_bound_id_remove_read,
        arg_src_copy_read,
        arg_new_id_store_read,
        settings_copy_read,
        settings_copy_write,
        profile_flags_or_read,
        profile_flags_or_write,
        arg_user_notify_read,
        bound_id_store_write,
        changed_append_read,
        bound_id_append_read,
        active_count_read,
        active_count_write,
        active_entry_write,
        arg_src_tail_read,
        src_preset_read,
        src_slot_val_read,
    };

    enum class Outcome : unsigned {
        unchanged_existing,
        rebound_existing_removed_old,
        fresh_bind_invalid_id,
        fresh_bind_appended,
    };

    template<class Memory, class Port>
    static Outcome run(Memory &memory, Port &port) {
        using enum Access;
        const std::uint32_t bp = port.enter_frame();
        const std::uint32_t user_idx = memory.load32(arg_user_init_read, bp + 8u);
        const std::uint32_t profile = port.compute_profile_ptr(
            user_idx, std::uint32_t(sizeof(ProfileBindingRecord)), profiles_base);
        const std::uint32_t flags = memory.load32(
            profile_flags_read, profile + std::uint32_t(offsetof(ProfileBindingRecord, flags)));
        const std::uint32_t bound_bit = port.mask_bound_bit_and_push(flags);

        bool changed = true;
        if (port.is_zf_clear()) {
            const std::uint32_t new_id = memory.load32(arg_new_id_cmp_read, bp + 0x10u);
            const std::uint32_t old_id = memory.load32(
                old_bound_id_cmp_read, profile + std::uint32_t(offsetof(ProfileBindingRecord, bound_id)));
            const bool same = port.is_equal32(old_id, new_id);
            memory.store8(changed_clear_write, bp - 1u, 0u);
            port.at(0x19295bu);
            if (!same) {
                memory.store8(changed_set_write, bp - 1u, 1u);
            } else {
                changed = false;
            }
        } else {
            memory.store8(changed_set_write, bp - 1u, 1u);
        }

        const bool was_fresh = !port.is_nonzero32(bound_bit);
        if (was_fresh) {
            const std::uint32_t u_xuid = memory.load32(arg_user_xuid_read, bp + 8u);
            const std::uint32_t xuid_ptr = profile + std::uint32_t(offsetof(ProfileBindingRecord, xuid12));
            port.call_build_xuid(u_xuid, xuid_ptr, build_xuid_target);
            const std::uint32_t slot = port.call_alloc_cache(xuid_ptr, alloc_cache_target);
            const std::uint32_t bid_addr = profile + std::uint32_t(offsetof(ProfileBindingRecord, bound_id));
            const std::uint32_t old_bid = memory.load32(bound_id_or_read, bid_addr);
            memory.store32(bound_id_or_write, bid_addr, port.or32(old_bid, invalid_id));
            memory.store32(cache_slot_write, profile + std::uint32_t(offsetof(ProfileBindingRecord, cache_slot)), slot);
        }

        const std::uint8_t chg1 = memory.load8(changed_remove_read, bp - 1u);
        bool removed_old = false;
        if (port.is_nonzero_cmp0_byte(chg1, 0x192986u)) {
            const std::uint32_t old_id = memory.load32(
                old_bound_id_remove_read, profile + std::uint32_t(offsetof(ProfileBindingRecord, bound_id)));
            if (!port.is_equal32(old_id, invalid_id, 0x19298eu, 0x192991u)) {
                removed_old = true;
                port.call_remove_user(old_id, remove_user_target);
            }
        }

        std::uint32_t src = memory.load32(arg_src_copy_read, bp + 0xcu);
        const std::uint32_t new_id = memory.load32(arg_new_id_store_read, bp + 0x10u);
        std::uint32_t dst = port.setup_movsd(
            profile + std::uint32_t(offsetof(ProfileBindingRecord, settings)), settings_dwords);
        const std::uint32_t step = port.df_set() ? 0xfffffffcu : 4u;
        for (std::uint32_t i = 0u; i < settings_dwords; ++i) {
            const std::uint32_t w = memory.load32(settings_copy_read, src);
            memory.store32(settings_copy_write, dst, w);
            port.step_movsd(src, dst, step);
        }

        const std::uint32_t flags_addr = profile + std::uint32_t(offsetof(ProfileBindingRecord, flags));
        const std::uint32_t cur_flags = memory.load32(profile_flags_or_read, flags_addr);
        memory.store32(profile_flags_or_write, flags_addr, port.or32(cur_flags, 0x10u));

        const std::uint32_t u_notify = memory.load32(arg_user_notify_read, bp + 8u);
        const std::uint32_t bid_addr = port.advance_ebx_to_bound_id(
            profile, std::uint32_t(offsetof(ProfileBindingRecord, bound_id)));
        memory.store32(bound_id_store_write, bid_addr, new_id);
        port.call_notify_and_refresh(u_notify, notify_profile_target, refresh_name_target);

        const std::uint8_t chg2 = memory.load8(changed_append_read, bp - 1u);
        bool appended = false;
        if (port.is_nonzero_cmp0_byte(chg2, 0x1929c5u)) {
            const std::uint32_t stored_id = memory.load32(bound_id_append_read, bid_addr);
            if (!port.is_equal32(stored_id, invalid_id, 0x1929c9u, 0x1929ccu)) {
                appended = true;
                const std::uint32_t cnt = memory.load32(active_count_read, active_count_global);
                const std::uint32_t next_cnt = port.inc_eax(cnt);
                memory.store32(active_count_write, active_count_global, next_cnt);
                const std::uint32_t off = port.mul_entry_stride(next_cnt, active_entry_stride);
                memory.store32(active_entry_write, active_entries_offset_base + off, stored_id);
            }
        }

        const std::uint32_t src_tail = memory.load32(arg_src_tail_read, bp + 0xcu);
        const std::uint32_t preset_idx = memory.load32(
            src_preset_read, src_tail + std::uint32_t(offsetof(SettingsSource, preset_index)));
        port.call_dispatch_slot(preset_idx, u_notify, dispatch_slot_target);
        const std::uint32_t slot_val = memory.load32(
            src_slot_val_read, src_tail + std::uint32_t(offsetof(SettingsSource, slot_value)));
        port.call_set_slot(slot_val, u_notify, set_slot_target);

        port.finish(pop_bytes);
        if (!changed) return Outcome::unchanged_existing;
        if (was_fresh) return appended ? Outcome::fresh_bind_appended : Outcome::fresh_bind_invalid_id;
        return removed_old ? Outcome::rebound_existing_removed_old : Outcome::fresh_bind_appended;
    }
};
} // namespace halo2::native_profile_binding_bind_user_profile
