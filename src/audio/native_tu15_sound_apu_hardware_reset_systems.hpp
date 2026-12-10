#pragma once
// Native TU1.5 MCPX APU hardware reset sequence (38EC0E).
// Pauses the APU DSP (run_38eb16(1)), disables GP (run_38e53d(0)), enables EP
// (run_38e574(1)), resets VP and GP modes (run_38e5ab(0), run_38e606(0)),
// writes 0xFFFF to the 9 APU interrupt/status MMIO registers 0xFE802054..74,
// clears 0xFE83FFFC and sets 0xFE85FFFC=1, then tail-calls run_38f3d4 on
// (this + 0x14).
#include <cstdint>

namespace halo2::native_sound_apu_hardware_reset {

inline constexpr std::uint32_t dsp_idle_wait_target = 0x38eb16u;
inline constexpr std::uint32_t gp_enable_target = 0x38e53du;
inline constexpr std::uint32_t ep_enable_target = 0x38e574u;
inline constexpr std::uint32_t vp_mode_target = 0x38e5abu;
inline constexpr std::uint32_t gp_mode_target = 0x38e606u;
inline constexpr std::uint32_t teardown_all_target = 0x38f3d4u;

inline constexpr std::uint32_t status_clear_mask = 0xffffu;
inline constexpr std::uint32_t scratch_end_zero_mmio = 0xfe83fffcu;
inline constexpr std::uint32_t scratch_end_one_mmio = 0xfe85fffcu;
inline constexpr std::uint32_t channel_table_offset = 0x14u;

struct sound_apu_hardware_reset {
    enum class Access : unsigned {
        mmio_status_write,
        mmio_zero_write,
        mmio_one_write,
    };

    enum class Outcome : unsigned {
        reset_and_teardown,
    };

    template<class Memory, class Frame>
    static Outcome run(Memory &memory, Frame &frame) {
        using enum Access;

        frame.prologue_and_call_subsystems();
        const std::uint32_t mask = frame.set_eax_clear_mask();

        static constexpr struct { std::uint32_t pc; std::uint32_t addr; } status_regs[]{
            {0x38ec41u, 0xfe802054u}, {0x38ec46u, 0xfe802060u}, {0x38ec4bu, 0xfe80206cu},
            {0x38ec50u, 0xfe802058u}, {0x38ec55u, 0xfe802064u}, {0x38ec5au, 0xfe802070u},
            {0x38ec5fu, 0xfe80205cu}, {0x38ec64u, 0xfe802068u}, {0x38ec69u, 0xfe802074u},
        };
        for (const auto &reg : status_regs) {
            frame.set_dynamic_pc(reg.pc);
            memory.store32(mmio_status_write, reg.addr, mask);
        }

        memory.store32(mmio_zero_write, scratch_end_zero_mmio, 0u);
        frame.prepare_channel_table_this();
        memory.store32(mmio_one_write, scratch_end_one_mmio, 1u);
        frame.pop_esi_and_tail_call_teardown();
        return Outcome::reset_and_teardown;
    }
};

} // namespace halo2::native_sound_apu_hardware_reset
