#pragma once
// Native TU1.5 MCPX APU Encode Processor enable toggle (38E574).
// Acquires IRQL lock (run_383d70), sets bit 0 of the APU EP control register
// at 0xFE801510 to (enable != 0), releases IRQL lock (run_383d92), and returns
// via stdcall RET 4.
#include <cstdint>

namespace halo2::native_sound_apu_ep_enable {

inline constexpr std::uint32_t apu_ep_control_mmio = 0xfe801510u;
inline constexpr std::uint32_t enable_bit_mask = 0x1u;
inline constexpr std::uint32_t irql_raise_target = 0x383d70u;
inline constexpr std::uint32_t irql_lower_target = 0x383d92u;
inline constexpr std::uint32_t stack_cleanup_bytes = 4u;

struct sound_apu_ep_enable {
    enum class Access : unsigned {
        lock_flag_read,
        lock_flag_write,
        mmio_control_read,
        enable_arg_read,
        mmio_control_write,
    };

    enum class Outcome : unsigned {
        enabled,
        disabled,
    };

    template<class Memory, class Frame>
    static Outcome run(Memory &memory, Frame &frame) {
        using enum Access;

        frame.prologue_begin();
        const std::uint32_t old_flag = memory.load32(lock_flag_read, frame.local_lock_flag_addr());
        memory.store32(lock_flag_write, frame.local_lock_flag_addr(), frame.clear_lock_flag(old_flag));
        frame.call_irql_raise();

        const std::uint32_t cur_reg = memory.load32(mmio_control_read, apu_ep_control_mmio);
        frame.zero_ecx();
        const std::uint32_t arg_enable = memory.load32(enable_arg_read, frame.arg_enable_addr());
        const bool want_enable = frame.compute_updated_reg(cur_reg, arg_enable);
        memory.store32(mmio_control_write, apu_ep_control_mmio, frame.ecx_val());

        frame.call_irql_lower_and_finish();
        return want_enable ? Outcome::enabled : Outcome::disabled;
    }
};

} // namespace halo2::native_sound_apu_ep_enable
