#pragma once
// Native TU1.5 AC97 codec semaphore wait (38ECFF).
// Polls AC97 codec access semaphore byte at 0xFEC00134 bit 0 up to 1000 times,
// stalling 20us via *(0x41B7B8) (KeStallExecutionProcessor) between polls.
// Returns 1 when clear or 0 on timeout.
#include <cstddef>
#include <cstdint>

namespace halo2::native_sound_ac97_wait_codec_ready {

struct Ac97CodecSemaphoreRegs {
    std::uint8_t codec_semaphore;
};
static_assert(offsetof(Ac97CodecSemaphoreRegs, codec_semaphore) == 0u);

inline constexpr std::uint32_t kRegCodecSemaphore = 0xfec00134u;
inline constexpr std::uint32_t kStallImportPtr = 0x41b7b8u;
inline constexpr std::uint32_t kMaxPolls = 0x3e8u;
inline constexpr std::uint32_t kStallMicroseconds = 0x14u;

struct sound_ac97_wait_codec_ready {
    enum class Access : unsigned { sem_r, stall_fn_r };
    enum class Outcome : unsigned { ready_immediately, ready_after_poll, timed_out };

    template<class Memory, class Port>
    static Outcome run(Memory &memory, Port &port) {
        using enum Access;
        port.prolog();
        bool polled = false;
        for (;;) {
            const std::uint8_t sem = std::uint8_t(memory.load8(sem_r, kRegCodecSemaphore));
            if (port.is_ready(sem)) {
                port.finish();
                return polled ? Outcome::ready_after_poll : Outcome::ready_immediately;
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

} // namespace halo2::native_sound_ac97_wait_codec_ready
