#pragma once
// Native TU1.5 MCPX APU Global Processor mode switch (38E606).
// Acquires IRQL lock (run_383d70), updates mode control bits in MMIO register
// 0xFE802000 according to mode (0..5, or no-op for other values), releases
// IRQL lock (run_383d92), and returns via stdcall RET 4.
#include <cstdint>

namespace halo2::native_sound_apu_gp_mode {

inline constexpr std::uint32_t apu_gp_mode_mmio = 0xfe802000u;
inline constexpr std::uint32_t mode0_and_mask = 0xffffffe7u;
inline constexpr std::uint32_t mode1_and_mask = 0xffffffefu;
inline constexpr std::uint32_t mode1_or_mask = 0x8u;
inline constexpr std::uint32_t mode2_and_mask = 0xfffffff7u;
inline constexpr std::uint32_t mode2_or_mask = 0x10u;
inline constexpr std::uint32_t mode3_or_mask = 0x18u;
inline constexpr std::uint32_t mode4_or_mask = 0x7u;
inline constexpr std::uint32_t mode5_and_mask = 0xfffffff8u;
inline constexpr std::uint32_t irql_raise_target = 0x383d70u;
inline constexpr std::uint32_t irql_lower_target = 0x383d92u;
inline constexpr std::uint32_t stack_cleanup_bytes = 4u;

struct sound_apu_gp_mode {
    enum class Access : unsigned {
        lock_flag_read,
        lock_flag_write,
        mode_arg_read,
        mmio_mode_read,
        mmio_mode_write,
    };

    enum class Outcome : unsigned {
        mode_0,
        mode_1,
        mode_2,
        mode_3,
        mode_4,
        mode_5,
        mode_default,
    };

    template<class Memory, class Frame>
    static Outcome run(Memory &memory, Frame &frame) {
        using enum Access;

        frame.prologue_begin();
        const std::uint32_t old_flag = memory.load32(lock_flag_read, frame.local_lock_flag_addr());
        memory.store32(lock_flag_write, frame.local_lock_flag_addr(), frame.clear_lock_flag(old_flag));
        frame.call_irql_raise();

        const std::uint32_t mode = memory.load32(mode_arg_read, frame.arg_mode_addr());
        const bool is_mode0 = frame.sub_mode_zero(mode);
        const std::uint32_t cur_reg = memory.load32(mmio_mode_read, apu_gp_mode_mmio);

        Outcome outcome = Outcome::mode_default;
        if (is_mode0) {
            frame.apply_mode0(cur_reg);
            outcome = Outcome::mode_0;
        } else if (frame.dec_mode_is_zero()) {
            frame.apply_mode1(cur_reg);
            outcome = Outcome::mode_1;
        } else if (frame.dec_mode_is_zero()) {
            frame.apply_mode2(cur_reg);
            outcome = Outcome::mode_2;
        } else if (frame.dec_mode_is_zero()) {
            frame.apply_mode3(cur_reg);
            outcome = Outcome::mode_3;
        } else if (frame.dec_mode_is_zero()) {
            frame.apply_mode4(cur_reg);
            outcome = Outcome::mode_4;
        } else if (frame.dec_mode_is_zero()) {
            frame.apply_mode5(cur_reg);
            outcome = Outcome::mode_5;
        }

        memory.store32(mmio_mode_write, apu_gp_mode_mmio, frame.ecx_val());
        frame.call_irql_lower_and_finish();
        return outcome;
    }
};

} // namespace halo2::native_sound_apu_gp_mode
