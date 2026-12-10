#pragma once
// Native TU1.5 startup sound channel storage allocator (220550).
// Allocates a 0x40-entry datum table (stride 0x1C) via 11F5E0 (-> 0x52D668)
// and a 4-byte-aligned 0x1C-byte channel state block from the startup sound
// arena (0x51DB00/0x51DB04 -> 0x52D66C), resets the table via 16E600, seeds
// the channel RNG from 32BBAE/32C075/33B590, initializes fields, and returns 1/0.
#include <cstddef>
#include <cstdint>

namespace halo2::native_startup_sound_alloc_channel_storage {

struct SoundDatumTableHeader {
    std::byte pad0[0x29];
    std::uint8_t active;
};
static_assert(offsetof(SoundDatumTableHeader, active) == 0x29u);

struct GlobalSoundState {
    std::byte pad0[0x7f];
    std::uint8_t mode_flag;
};
static_assert(offsetof(GlobalSoundState, mode_flag) == 0x7fu);

struct ChannelStorageState {
    std::byte pad0[0x2];
    std::uint8_t flags;
    std::uint8_t volume_byte;
    std::uint32_t current_handle;
    std::uint32_t rng_seed;
    std::uint32_t counters[4];
};
static_assert(offsetof(ChannelStorageState, flags) == 0x2u);
static_assert(offsetof(ChannelStorageState, volume_byte) == 0x3u);
static_assert(offsetof(ChannelStorageState, current_handle) == 0x4u);
static_assert(offsetof(ChannelStorageState, rng_seed) == 0x8u);
static_assert(offsetof(ChannelStorageState, counters) == 0xcu);
static_assert(sizeof(ChannelStorageState) == 0x1cu);

struct startup_sound_alloc_channel_storage {
    static constexpr std::uint32_t arena_base_global = 0x51db00u;
    static constexpr std::uint32_t arena_offset_global = 0x51db04u;
    static constexpr std::uint32_t arena_tag_global = 0x51db08u;
    static constexpr std::uint32_t sound_state_global = 0x4f2c50u;
    static constexpr std::uint32_t table_global = 0x52d668u;
    static constexpr std::uint32_t state_global = 0x52d66cu;
    static constexpr std::uint32_t table_name = 0x463368u;
    static constexpr std::uint32_t entry_count = 0x40u;
    static constexpr std::uint32_t entry_stride = 0x1cu;
    static constexpr std::uint32_t alloc_table_target = 0x11f5e0u;
    static constexpr std::uint32_t account_target = 0x166a80u;
    static constexpr std::uint32_t reset_table_target = 0x16e600u;
    static constexpr std::uint32_t time_target = 0x32bbaeu;
    static constexpr std::uint32_t clock_target = 0x32c075u;
    static constexpr std::uint32_t tick_target = 0x33b590u;

    enum class Access : unsigned {
        arena_offset_read,
        arena_base_read,
        local_size_write,
        table_global_write,
        arena_offset_write,
        state_global_write,
        table_active_write,
        sound_state_ptr_read,
        sound_mode_flag_read,
        state_ptr_reload,
        state_flags_read,
        state_seed_write,
        table_ptr_reload,
        state_handle_write,
        state_flags_write,
        state_volume_write,
        state_counter0_write,
        state_counter1_write,
        state_counter2_write,
        state_counter3_write,
    };

    enum class Outcome : unsigned {
        table_null,
        state_null,
        initialized_ok,
    };

    template<class Memory, class Port>
    static Outcome run(Memory &memory, Port &port) {
        using enum Access;
        port.push_prolog();
        std::uint32_t table = port.call_alloc_table(entry_count, table_name, entry_stride, alloc_table_target);
        const std::uint32_t off = memory.load32(arena_offset_read, arena_offset_global);
        port.save_table_esi(table);
        const std::uint32_t base = memory.load32(arena_base_read, arena_base_global);

        std::uint32_t alloc_bytes = 0u;
        std::uint32_t new_off = 0u;
        std::uint32_t state = port.compute_aligned_state(
            base, off, std::uint32_t(sizeof(ChannelStorageState)), alloc_bytes, new_off);

        memory.store32(local_size_write, port.esp_val() + 0xcu, alloc_bytes);
        port.prepare_account_call(arena_tag_global);
        memory.store32(table_global_write, table_global, table);
        memory.store32(arena_offset_write, arena_offset_global, new_off);
        port.call_account(account_target);

        const bool table_nz = port.test_table_and_move_state(table, state);
        memory.store32(state_global_write, state_global, state);
        if (!table_nz) {
            port.finish_zero();
            return Outcome::table_null;
        }

        Outcome outcome = Outcome::state_null;
        if (port.is_nonzero32(state)) {
            memory.store8(table_active_write, table + std::uint32_t(offsetof(SoundDatumTableHeader, active)), 1u);
            port.call_reset_table(reset_table_target);
            const std::uint32_t gs = memory.load32(sound_state_ptr_read, sound_state_global);
            const std::uint8_t mode_flag = memory.load8(
                sound_mode_flag_read, gs + std::uint32_t(offsetof(GlobalSoundState, mode_flag)));
            const std::uint32_t s0 = port.call_time(time_target);
            const std::uint32_t s1 = port.call_clock(clock_target);
            const std::uint32_t s2 = port.call_tick(tick_target);
            const std::uint32_t xored12 = port.xor_seed_s1_s2(s1, s2);

            state = memory.load32(state_ptr_reload, state_global);
            const std::uint8_t cur_flags = memory.load8(
                state_flags_read, state + std::uint32_t(offsetof(ChannelStorageState, flags)));
            std::uint8_t new_flags = 0u;
            const std::uint32_t final_seed = port.combine_flags_and_seed(cur_flags, mode_flag, xored12, s0, new_flags);

            memory.store32(state_seed_write, state + std::uint32_t(offsetof(ChannelStorageState, rng_seed)), final_seed);
            table = memory.load32(table_ptr_reload, table_global);
            memory.store32(state_handle_write, state + std::uint32_t(offsetof(ChannelStorageState, current_handle)), 0xffffffffu);
            memory.store8(state_flags_write, state + std::uint32_t(offsetof(ChannelStorageState, flags)), new_flags);
            memory.store8(state_volume_write, state + std::uint32_t(offsetof(ChannelStorageState, volume_byte)), 0x80u);
            const std::uint32_t cnt_base = port.zero_ecx_and_counters_ptr(
                state + std::uint32_t(offsetof(ChannelStorageState, counters)));
            memory.store32(state_counter0_write, cnt_base + 0u, 0u);
            memory.store32(state_counter1_write, cnt_base + 4u, 0u);
            memory.store32(state_counter2_write, cnt_base + 8u, 0u);
            memory.store32(state_counter3_write, cnt_base + 12u, 0u);
            outcome = Outcome::initialized_ok;
        }

        if (!port.is_nonzero32(table)) {
            port.finish_zero();
            return outcome;
        }
        if (!port.is_nonzero32(state)) {
            port.finish_zero();
            return outcome;
        }

        port.finish_one();
        return outcome;
    }
};
} // namespace halo2::native_startup_sound_alloc_channel_storage
