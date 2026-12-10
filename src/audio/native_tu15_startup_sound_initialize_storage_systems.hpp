#pragma once
// Native TU1.5 startup sound storage initializer (127EE0).
// Reference-counted one-time sound subsystem initialization: allocates and clears
// global sound state (0x4F2C50), cache storage (21EFE0), voice datum table
// (0x4F2C4C) and 0x1200-byte channel pool (0x4F2C48), runs channel/looping/
// tracker/platform/hardware init steps, clears bitmaps via 12DAD0, initializes
// 36-byte channel pool slots across 3 channel groups, and increments 0x4F2C44.
#include <cstddef>
#include <cstdint>

namespace halo2::native_startup_sound_initialize_storage {

struct GlobalSoundState {
    std::byte pad0[0x60];
    std::byte bitmap_a[0x10];
    std::byte bitmap_b[0x8];
    std::uint8_t initialized;
    std::uint8_t flag_79;
    std::byte pad1[0x3];
    std::uint8_t flag_7d;
    std::byte pad2[0x132];
    std::uint32_t slot_a_handle;
    std::uint32_t slot_a_f0;
    std::uint32_t slot_a_f1;
    std::byte pad3[0x10];
    std::uint32_t slot_b_handle;
    std::uint32_t slot_b_f0;
    std::uint32_t slot_b_f1;
    std::byte pad4[0x30];
    std::uint16_t channel_total;
    std::uint16_t channel_version;
};
static_assert(offsetof(GlobalSoundState, bitmap_a) == 0x60u);
static_assert(offsetof(GlobalSoundState, bitmap_b) == 0x70u);
static_assert(offsetof(GlobalSoundState, initialized) == 0x78u);
static_assert(offsetof(GlobalSoundState, flag_79) == 0x79u);
static_assert(offsetof(GlobalSoundState, flag_7d) == 0x7du);
static_assert(offsetof(GlobalSoundState, slot_a_handle) == 0x1b0u);
static_assert(offsetof(GlobalSoundState, slot_b_handle) == 0x1ccu);
static_assert(offsetof(GlobalSoundState, channel_total) == 0x208u);
static_assert(offsetof(GlobalSoundState, channel_version) == 0x20au);
static_assert(sizeof(GlobalSoundState) == 0x20cu);

struct SoundDatumTableHeader {
    std::byte pad0[0x29];
    std::uint8_t active;
};
static_assert(offsetof(SoundDatumTableHeader, active) == 0x29u);

struct SoundChannelSlot {
    std::uint32_t voice_handle;
    std::uint32_t owner_handle;
    std::uint8_t group;
    std::uint8_t flag_9;
    std::uint8_t flag_a;
    std::uint8_t flag_b;
    std::uint16_t index_c;
    std::uint16_t index_e;
    std::byte pad0[0xc];
    std::uint32_t state_1c;
    std::uint32_t state_20;
};
static_assert(offsetof(SoundChannelSlot, voice_handle) == 0x0u);
static_assert(offsetof(SoundChannelSlot, owner_handle) == 0x4u);
static_assert(offsetof(SoundChannelSlot, group) == 0x8u);
static_assert(offsetof(SoundChannelSlot, flag_9) == 0x9u);
static_assert(offsetof(SoundChannelSlot, flag_a) == 0xau);
static_assert(offsetof(SoundChannelSlot, flag_b) == 0xbu);
static_assert(offsetof(SoundChannelSlot, index_c) == 0xcu);
static_assert(offsetof(SoundChannelSlot, index_e) == 0xeu);
static_assert(offsetof(SoundChannelSlot, state_1c) == 0x1cu);
static_assert(offsetof(SoundChannelSlot, state_20) == 0x20u);
static_assert(sizeof(SoundChannelSlot) == 0x24u);

struct startup_sound_initialize_storage {
    static constexpr std::uint32_t refcount_global = 0x4f2c44u;
    static constexpr std::uint32_t channel_pool_global = 0x4f2c48u;
    static constexpr std::uint32_t voice_table_global = 0x4f2c4cu;
    static constexpr std::uint32_t sound_state_global = 0x4f2c50u;
    static constexpr std::uint32_t arena_base_global = 0x51db00u;
    static constexpr std::uint32_t arena_offset_global = 0x51db04u;
    static constexpr std::uint32_t arena_tag_global = 0x51db08u;
    static constexpr std::uint32_t float_const_global = 0x44923cu;
    static constexpr std::uint32_t voice_table_name = 0x45f1f8u;
    static constexpr std::uint32_t platform_config_global = 0x455b20u;
    static constexpr std::uint32_t group_counts_array = 0x455b26u;
    static constexpr std::uint32_t state_dwords = 0x83u;
    static constexpr std::uint32_t pool_bytes = 0x1200u;
    static constexpr std::uint32_t pool_dwords = 0x480u;
    static constexpr std::uint32_t account_target = 0x166a80u;
    static constexpr std::uint32_t cache_init_target = 0x21efe0u;
    static constexpr std::uint32_t alloc_table_target = 0x11f5e0u;
    static constexpr std::uint32_t reset_table_target = 0x16e600u;
    static constexpr std::uint32_t channel_init_target = 0x220550u;
    static constexpr std::uint32_t looping_init_target = 0x220ad0u;
    static constexpr std::uint32_t tracker_init_target = 0x223ea0u;
    static constexpr std::uint32_t platform_init_target = 0x2247b0u;
    static constexpr std::uint32_t hardware_init_target = 0x224ec0u;
    static constexpr std::uint32_t fill_bitmap_target = 0x12dad0u;

    enum class Access : unsigned {
        refcount_init_read,
        arena1_offset_read,
        arena1_base_read,
        local1_size_write,
        arena1_offset_write,
        state_zero_write,
        sound_state_write,
        state_flag79_write,
        state_flag7d_write,
        sound_state_reload_f,
        float_const_read,
        slot_a_handle_write,
        slot_a_f0_write,
        slot_a_f1_write,
        slot_b_handle_write,
        slot_b_f0_write,
        slot_b_f1_write,
        arena2_offset_read,
        arena2_base_read,
        local2_size_write,
        voice_table_write,
        arena2_offset_write,
        channel_pool_write,
        voice_table_active_write,
        channel_pool_reload,
        pool_zero_write,
        sound_state_bitmap_read,
        sound_state_group_read,
        group_count_add_read,
        state_total_read,
        state_total_write,
        group_count_cmp_read,
        channel_pool_slot_read,
        slot_voice_write,
        slot_group_write,
        slot_flag_a_write,
        slot_flag_b_write,
        slot_index_c_write,
        slot_index_e_write,
        slot_owner_write,
        slot_state_1c_write,
        slot_state_20_write,
        slot_flag_9_write,
        group_count_loop_read,
        sound_state_final_read,
        state_version_write,
        state_initialized_write,
        refcount_inc_read,
        refcount_inc_write,
    };

    enum class Outcome : unsigned {
        already_initialized,
        alloc_or_subinit_failed,
        initialized_fully,
    };

    template<class Memory, class Port>
    static Outcome run(Memory &memory, Port &port) {
        using enum Access;
        port.push_ecx();
        const std::uint32_t refcnt = memory.load32(refcount_init_read, refcount_global);
        if (!port.push_ebx_zero_and_is_zero(refcnt)) {
            const std::uint32_t cur = memory.load32(refcount_inc_read, refcount_global);
            const std::uint32_t next = port.inc32(cur);
            memory.store32(refcount_inc_write, refcount_global, next);
            port.finish_short();
            return Outcome::already_initialized;
        }

        const std::uint32_t off1 = memory.load32(arena1_offset_read, arena_offset_global);
        const std::uint32_t base1 = memory.load32(arena1_base_read, arena_base_global);
        std::uint32_t alloc1 = 0u;
        std::uint32_t new_off1 = 0u;
        std::uint32_t state = port.compute_state_alloc(
            base1, off1, std::uint32_t(sizeof(GlobalSoundState)), alloc1, new_off1);

        memory.store32(local1_size_write, port.esp_val() + 0x10u, alloc1);
        port.prepare_account1_call(arena_tag_global);
        memory.store32(arena1_offset_write, arena_offset_global, new_off1);
        port.call_account1(account_target);

        std::uint32_t dst = port.setup_stosd(state, state_dwords);
        const std::uint32_t step = port.df_set() ? 0xfffffffcu : 4u;
        for (std::uint32_t i = 0u; i < state_dwords; ++i) {
            memory.store32(state_zero_write, dst, 0u);
            dst = port.step_stosd(dst, step);
        }

        memory.store32(sound_state_write, sound_state_global, state);
        memory.store8(state_flag79_write, state + std::uint32_t(offsetof(GlobalSoundState, flag_79)), 1u);
        memory.store8(state_flag7d_write, state + std::uint32_t(offsetof(GlobalSoundState, flag_7d)), 0u);
        port.call_cache_init(cache_init_target);

        state = memory.load32(sound_state_reload_f, sound_state_global);
        port.zero_xmm0();
        const std::uint32_t f1_bits = memory.load32(float_const_read, float_const_global);
        port.load_xmm1_and_neg1_ecx(f1_bits);

        memory.store32(slot_a_handle_write, state + std::uint32_t(offsetof(GlobalSoundState, slot_a_handle)), 0xffffffffu);
        memory.store32(slot_a_f0_write, state + std::uint32_t(offsetof(GlobalSoundState, slot_a_f0)), 0u);
        memory.store32(slot_a_f1_write, state + std::uint32_t(offsetof(GlobalSoundState, slot_a_f1)), f1_bits);
        port.push_voice_stride(0xbcu);
        memory.store32(slot_b_handle_write, state + std::uint32_t(offsetof(GlobalSoundState, slot_b_handle)), 0xffffffffu);
        memory.store32(slot_b_f0_write, state + std::uint32_t(offsetof(GlobalSoundState, slot_b_f0)), 0u);
        memory.store32(slot_b_f1_write, state + std::uint32_t(offsetof(GlobalSoundState, slot_b_f1)), 0u);

        const std::uint32_t vtable = port.call_alloc_voice_table(voice_table_name, 0x180u, alloc_table_target);

        const std::uint32_t off2 = memory.load32(arena2_offset_read, arena_offset_global);
        const std::uint32_t base2 = memory.load32(arena2_base_read, arena_base_global);
        std::uint32_t alloc2 = 0u;
        std::uint32_t new_off2 = 0u;
        const std::uint32_t pool = port.compute_pool_alloc(vtable, base2, off2, pool_bytes, alloc2, new_off2);

        memory.store32(local2_size_write, port.esp_val() + 0x10u, alloc2);
        port.prepare_account2_call(arena_tag_global);
        memory.store32(voice_table_write, voice_table_global, vtable);
        memory.store32(arena2_offset_write, arena_offset_global, new_off2);
        port.call_account2(account_target);

        const bool vt_nz = port.is_nonzero_cmp_ebx(vtable);
        memory.store32(channel_pool_write, channel_pool_global, pool);
        bool ok = vt_nz && port.is_nonzero_cmp_ebx(pool);

        if (ok) {
            memory.store8(voice_table_active_write, vtable + std::uint32_t(offsetof(SoundDatumTableHeader, active)), 1u);
            port.call_reset_table(reset_table_target);

            const std::uint32_t pool_ptr = memory.load32(channel_pool_reload, channel_pool_global);
            std::uint32_t pdst = port.setup_stosd_pool(pool_ptr, pool_dwords);
            for (std::uint32_t i = 0u; i < pool_dwords; ++i) {
                memory.store32(pool_zero_write, pdst, 0u);
                pdst = port.step_stosd(pdst, step);
            }

            ok = port.call_subinit(0, channel_init_target)
                && port.call_subinit(1, looping_init_target)
                && port.call_subinit(2, tracker_init_target)
                && port.call_platform_init(platform_config_global, platform_init_target)
                && port.call_hardware_init(platform_config_global, hardware_init_target);
        }

        Outcome outcome = Outcome::alloc_or_subinit_failed;
        if (ok) {
            outcome = Outcome::initialized_fully;
            state = memory.load32(sound_state_bitmap_read, sound_state_global);
            port.call_fill_bitmap_a(state + std::uint32_t(offsetof(GlobalSoundState, bitmap_a)), 0x80u, fill_bitmap_target);
            port.call_fill_bitmap_b(state + std::uint32_t(offsetof(GlobalSoundState, bitmap_b)), 0x40u, fill_bitmap_target);

            std::uint32_t group = 0u;
            std::uint32_t group_ptr = port.init_group_loop(group_counts_array);
            std::uint32_t slot_idx = 0u;
            for (;;) {
                if (group != 0u) {
                    state = memory.load32(sound_state_group_read, sound_state_global);
                }
                const std::uint16_t grp_cnt = memory.load16(group_count_add_read, group_ptr);
                const std::uint32_t total_addr = state + std::uint32_t(offsetof(GlobalSoundState, channel_total));
                const std::uint16_t cur_total = memory.load16(state_total_read, total_addr);
                const std::uint16_t next_total = port.add_u16_and_zero_esi(cur_total, grp_cnt);
                memory.store16(state_total_write, total_addr, next_total);

                const std::uint16_t grp_cnt2 = memory.load16(group_count_cmp_read, group_ptr);
                if (port.is_positive_i16(grp_cnt2)) {
                    for (std::uint32_t j = 0u;;) {
                        const std::uint32_t stride_off = port.compute_slot_offset(slot_idx);
                        const std::uint32_t pool_base = memory.load32(channel_pool_slot_read, channel_pool_global);
                        const std::uint32_t slot = port.compute_slot_ptr_and_inc_idx(pool_base, stride_off, slot_idx);
                        memory.store32(slot_voice_write, slot + std::uint32_t(offsetof(SoundChannelSlot, voice_handle)), 0xffffffffu);
                        memory.store8(slot_group_write, slot + std::uint32_t(offsetof(SoundChannelSlot, group)), std::uint8_t(group));
                        j = port.inc_esi();
                        memory.store8(slot_flag_a_write, slot + std::uint32_t(offsetof(SoundChannelSlot, flag_a)), 0u);
                        memory.store8(slot_flag_b_write, slot + std::uint32_t(offsetof(SoundChannelSlot, flag_b)), 0u);
                        memory.store16(slot_index_c_write, slot + std::uint32_t(offsetof(SoundChannelSlot, index_c)), 0xffffu);
                        memory.store16(slot_index_e_write, slot + std::uint32_t(offsetof(SoundChannelSlot, index_e)), 0xffffu);
                        memory.store32(slot_owner_write, slot + std::uint32_t(offsetof(SoundChannelSlot, owner_handle)), 0xffffffffu);
                        memory.store32(slot_state_1c_write, slot + std::uint32_t(offsetof(SoundChannelSlot, state_1c)), 0u);
                        memory.store32(slot_state_20_write, slot + std::uint32_t(offsetof(SoundChannelSlot, state_20)), 0u);
                        memory.store8(slot_flag_9_write, slot + std::uint32_t(offsetof(SoundChannelSlot, flag_9)), 0u);
                        const std::uint16_t limit = memory.load16(group_count_loop_read, group_ptr);
                        if (!port.is_signed_lt_i16(std::uint16_t(j), limit)) break;
                    }
                }
                if (!port.advance_group_loop(group, group_ptr)) break;
            }

            state = memory.load32(sound_state_final_read, sound_state_global);
            memory.store16(state_version_write, state + std::uint32_t(offsetof(GlobalSoundState, channel_version)), 0x33u);
            memory.store8(state_initialized_write, state + std::uint32_t(offsetof(GlobalSoundState, initialized)), 1u);
        }

        port.pop_full_regs();
        const std::uint32_t cur = memory.load32(refcount_inc_read, refcount_global);
        const std::uint32_t next = port.inc32(cur);
        memory.store32(refcount_inc_write, refcount_global, next);
        port.finish_short();
        return outcome;
    }
};
} // namespace halo2::native_startup_sound_initialize_storage
