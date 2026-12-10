#pragma once
// Native TU1.5 profile cache slot allocator (65690).
// Scans the 4-slot profile cache at 0x4DA128 (stride 0xD0, end 0x4DA468) for a
// free slot; if arg0 (key_ptr) is null, synthesizes a 12-byte machine XUID via
// 14DF40 into a local buffer; zeroes the slot (0x34 dwords, DF aware), marks
// active=1, copies the 12-byte key to slot+1, and returns the slot index.
#include <cstddef>
#include <cstdint>

namespace halo2::native_profile_binding_alloc_cache_slot {

struct ProfileCacheSlot {
    std::uint8_t active;
    std::byte key12[0xc];
    std::byte pad0[0xc3];
};
static_assert(offsetof(ProfileCacheSlot, active) == 0x0u);
static_assert(offsetof(ProfileCacheSlot, key12) == 0x1u);
static_assert(sizeof(ProfileCacheSlot) == 0xd0u);

struct profile_binding_alloc_cache_slot {
    static constexpr std::uint32_t cache_base = 0x4da128u;
    static constexpr std::uint32_t cache_end = 0x4da468u;
    static constexpr std::uint32_t slot_dwords = 0x34u;
    static constexpr std::uint32_t build_xuid_target = 0x14df40u;
    static constexpr std::uint32_t frame_bytes = 0xcu;
    static constexpr std::uint32_t pop_bytes = 4u;

    enum class Access : unsigned {
        arg_key_read,
        slot_active_read,
        slot_zero_write,
        slot_active_write,
        key_w0_read,
        slot_key0_write,
        key_w1_read,
        slot_key1_write,
        key_w2_read,
        slot_key2_write,
    };

    enum class Outcome : unsigned {
        allocated_with_key,
        allocated_generated_key,
        all_slots_full_neg1,
    };

    template<class Memory, class Port>
    static Outcome run(Memory &memory, Port &port) {
        using enum Access;
        port.sub_frame_and_push_ebx_ebp(frame_bytes);
        std::uint32_t key_ptr = memory.load32(arg_key_read, port.esp_val() + 0x18u);
        std::uint32_t cursor = port.init_scan(cache_base);

        std::uint32_t slot = 0xffffffffu;
        bool found_slot = false;
        for (std::uint32_t idx = 0u;;) {
            const std::uint8_t active = memory.load8(slot_active_read, cursor);
            if (port.is_zero_cmp0_byte(active)) {
                slot = port.select_slot(idx);
                found_slot = true;
                break;
            }
            if (!port.advance_scan(cursor, idx, std::uint32_t(sizeof(ProfileCacheSlot)), cache_end)) break;
        }

        const bool had_key = port.is_nonzero32(key_ptr);
        if (!had_key) {
            key_ptr = port.call_build_xuid(slot, build_xuid_target);
        }

        std::uint32_t slot_off = 0u;
        const std::uint32_t slot_addr = port.compute_slot_and_setup_stosd(
            slot, std::uint32_t(sizeof(ProfileCacheSlot)), cache_base, slot_dwords, slot_off);
        std::uint32_t dst = slot_addr;
        const std::uint32_t step = port.df_set() ? 0xfffffffcu : 4u;
        for (std::uint32_t i = 0u; i < slot_dwords; ++i) {
            memory.store32(slot_zero_write, dst, 0u);
            dst = port.step_stosd(dst, step);
        }

        memory.store8(slot_active_write, slot_addr + std::uint32_t(offsetof(ProfileCacheSlot, active)), 1u);
        const std::uint32_t key_dst = cache_base + std::uint32_t(offsetof(ProfileCacheSlot, key12)) + slot_off;
        const std::uint32_t w0 = memory.load32(key_w0_read, key_ptr + 0u);
        port.set_eax_key_dst(key_dst);
        memory.store32(slot_key0_write, key_dst + 0u, w0);
        const std::uint32_t w1 = memory.load32(key_w1_read, key_ptr + 4u);
        port.pop_edi();
        memory.store32(slot_key1_write, key_dst + 4u, w1);
        const std::uint32_t w2 = memory.load32(key_w2_read, key_ptr + 8u);
        port.pop_esi();
        memory.store32(slot_key2_write, key_dst + 8u, w2);

        port.finish(slot, frame_bytes, pop_bytes);
        if (!found_slot) return Outcome::all_slots_full_neg1;
        return had_key ? Outcome::allocated_with_key : Outcome::allocated_generated_key;
    }
};
} // namespace halo2::native_profile_binding_alloc_cache_slot
