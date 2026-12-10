#pragma once
// Native TU1.5 renderer tail storage initialization continuation (12822).
// Zeroes 0x1030 dwords at 0x52DFD8 via REP STOSD, initializes all 0x1FF lens
// query slots via run_20e30, carves a 0x34-byte block at 0x515E2C (updating
// startup CRC via run_166a80), invokes run_20e90, optionally sets 0x4922A8 = 1
// when [ESP+0xF] != BL, and unwinds the caller's saved EDI/ESI/EBX + 8-byte frame.
#include <cstdint>

namespace halo2::native_renderer_tail_storage_init {

inline constexpr std::uint32_t tail_table_base = 0x52dfd8u;
inline constexpr std::uint32_t tail_table_dwords = 0x1030u;
inline constexpr std::uint32_t lens_slot_count = 0x1ffu;
inline constexpr std::uint32_t bump_base_global = 0x4f2950u;
inline constexpr std::uint32_t bump_offset_global = 0x4f2954u;
inline constexpr std::uint32_t bump_crc_global = 0x4f295cu;
inline constexpr std::uint32_t tail_block_ptr_global = 0x515e2cu;
inline constexpr std::uint32_t tail_flag_global = 0x4922a8u;
inline constexpr std::uint32_t lens_slot_init_target = 0x20e30u;
inline constexpr std::uint32_t crc32_update_target = 0x166a80u;
inline constexpr std::uint32_t tail_state_init_target = 0x20e90u;
inline constexpr std::uint32_t block_size_bytes = 0x34u;
inline constexpr std::uint32_t crc_input_len = 4u;

struct renderer_tail_storage_init {
    enum class Access : unsigned {
        tail_table_zero_dword,
        bump_offset_read,
        bump_base_read,
        bump_offset_write,
        local_size_write,
        tail_block_ptr_write,
        caller_flag_read,
        tail_flag_write,
    };

    enum class Outcome : unsigned {
        flag_unchanged_forward,
        flag_set_forward,
        flag_unchanged_backward,
        flag_set_backward,
    };

    template<class Memory, class Frame>
    static Outcome run(Memory &memory, Frame &frame) {
        using enum Access;

        const bool backward = frame.direction_backward();
        std::uint32_t dst = frame.begin_table_zero();
        const std::uint32_t step = backward ? 0xfffffffcu : 4u;
        for (std::uint32_t left = tail_table_dwords; left > 0u; --left) {
            memory.store32(tail_table_zero_dword, dst, 0u);
            dst += step;
            frame.step_stosd(dst, left - 1u);
        }

        std::uint32_t slot = frame.zero_esi();
        for (;;) {
            frame.call_lens_slot_init(slot);
            slot = frame.inc_esi(slot);
            if (!frame.more_lens_slots(slot)) {
                break;
            }
        }

        const std::uint32_t offset = memory.load32(bump_offset_read, bump_offset_global);
        const std::uint32_t base = memory.load32(bump_base_read, bump_base_global);
        const std::uint32_t block = frame.compute_block(offset, base);
        const std::uint32_t next_off = frame.advance_offset(offset);
        memory.store32(bump_offset_write, bump_offset_global, next_off);

        frame.prepare_crc_call();
        memory.store32(local_size_write, frame.local_size_addr(), block_size_bytes);
        frame.call_crc32();

        memory.store32(tail_block_ptr_write, tail_block_ptr_global, block);
        frame.call_tail_state_init();

        const std::uint32_t flag_byte = memory.load8(caller_flag_read, frame.caller_flag_addr());
        const bool set_flag = frame.check_flag_and_pop_edi_esi(flag_byte);
        if (set_flag) {
            memory.store8(tail_flag_write, tail_flag_global, 1u);
        }

        frame.finish();
        if (backward) return set_flag ? Outcome::flag_set_backward : Outcome::flag_unchanged_backward;
        return set_flag ? Outcome::flag_set_forward : Outcome::flag_unchanged_forward;
    }
};

} // namespace halo2::native_renderer_tail_storage_init
