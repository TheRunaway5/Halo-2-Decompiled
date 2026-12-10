#pragma once
// Native TU1.5 AC97 codec cold-reset and ready poll (38ED2C).
// Ensures bit 1 (cold reset deassert) is set and bits 2..3 (shutdown/warm reset)
// cleared in global control register 0xFEC0012C, then polls global status
// 0xFEC00130 bit 0x100 (primary codec ready) up to 1000 times with 20us stalls.
#include <cstddef>
#include <cstdint>

namespace halo2::native_sound_ac97_cold_reset_codec {

struct Ac97GlobalControlRegs {
    std::uint32_t global_control;
    std::uint32_t global_status;
};
static_assert(offsetof(Ac97GlobalControlRegs, global_control) == 0u);
static_assert(offsetof(Ac97GlobalControlRegs, global_status) == 4u);

inline constexpr std::uint32_t kRegGlobalControl = 0xfec0012cu;
inline constexpr std::uint32_t kRegGlobalStatus = 0xfec00130u;
inline constexpr std::uint32_t kStallImportPtr = 0x41b7b8u;
inline constexpr std::uint32_t kMaxPolls = 0x3e8u;
inline constexpr std::uint32_t kStallMicroseconds = 0x14u;
inline constexpr std::uint32_t kPrimaryCodecReadyBit = 0x100u;

struct sound_ac97_cold_reset_codec {
    enum class Access : unsigned { ctrl_r, ctrl_set_w, ctrl_clr_w, status_r, stall_fn_r };
    enum class Outcome : unsigned {
        ready_immediate_no_writes,
        ready_after_set_cold_reset,
        ready_after_clear_shutdown,
        ready_after_both_writes,
        ready_after_poll,
        timed_out,
    };

    template<class Memory, class Port>
    static Outcome run(Memory &memory, Port &port) {
        using enum Access;
        std::uint32_t ctrl = memory.load32(ctrl_r, kRegGlobalControl);
        const bool need_set = port.prolog_and_test_cold(ctrl);
        if (need_set) {
            ctrl = port.set_cold_bit(ctrl);
            memory.store32(ctrl_set_w, kRegGlobalControl, ctrl);
        }
        const bool need_clr = port.test_shutdown_bit(ctrl);
        if (need_clr) {
            ctrl = port.clear_shutdown_bits(ctrl);
            memory.store32(ctrl_clr_w, kRegGlobalControl, ctrl);
        }
        port.init_ready_mask();

        bool polled = false;
        for (;;) {
            const std::uint32_t st = memory.load32(status_r, kRegGlobalStatus);
            if (port.is_codec_ready(st)) {
                port.finish();
                if (polled) return Outcome::ready_after_poll;
                if (need_set && need_clr) return Outcome::ready_after_both_writes;
                if (need_set) return Outcome::ready_after_set_cold_reset;
                if (need_clr) return Outcome::ready_after_clear_shutdown;
                return Outcome::ready_immediate_no_writes;
            }
            if (!port.step_budget()) {
                port.mark_timeout();
                port.finish();
                return Outcome::timed_out;
            }
            polled = true;
            port.push_stall_arg();
            const std::uint32_t fn = memory.load32(stall_fn_r, kStallImportPtr);
            port.call_stall(fn);
        }
    }
};

} // namespace halo2::native_sound_ac97_cold_reset_codec
