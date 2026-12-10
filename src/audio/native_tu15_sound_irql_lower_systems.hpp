#pragma once
// Native TU1.5 Xbox audio IRQL lock lower (383D92).
// Checks lock->raised (+0x04); if non-zero, loads lock->saved_irql (+0x00) into
// CL, invokes KfLowerIrql (IAT 0x41B6FC), and clears lock->raised via RMW AND 0.
#include <cstddef>
#include <cstdint>

namespace halo2::native_sound_irql_lower {

inline constexpr std::uint32_t kf_lower_irql_iat_global = 0x41b6fcu;

struct SoundIrqlLockLayout {
    std::uint8_t saved_irql; // +0x00
    std::byte pad_01[3];
    std::uint32_t raised;    // +0x04
};
static_assert(offsetof(SoundIrqlLockLayout, saved_irql) == 0x00u);
static_assert(offsetof(SoundIrqlLockLayout, raised) == 0x04u);
static_assert(sizeof(SoundIrqlLockLayout) == 0x08u);

inline std::uint32_t at(std::uint32_t base, std::uint32_t offset) { return base + offset; }

struct sound_irql_lower {
    enum class Access : unsigned {
        raised_flag_read,
        saved_irql_read,
        kf_lower_irql_iat_read,
        raised_clear_read,
        raised_clear_write,
    };

    enum class Outcome : unsigned {
        not_raised,
        lowered_irql,
    };

    template<class Memory, class Frame>
    static Outcome run(Memory &memory, Frame &frame, std::uint32_t lock_ptr) {
        using enum Access;

        frame.prologue(lock_ptr);
        const std::uint32_t raised = memory.load32(raised_flag_read, at(lock_ptr, offsetof(SoundIrqlLockLayout, raised)));
        if (!frame.is_raised(raised)) {
            frame.finish();
            return Outcome::not_raised;
        }
        (void)memory.load8(saved_irql_read, at(lock_ptr, offsetof(SoundIrqlLockLayout, saved_irql)));
        const std::uint32_t target = memory.load32(kf_lower_irql_iat_read, kf_lower_irql_iat_global);
        frame.call_kf_lower_irql(target);
        const std::uint32_t old_flag = memory.load32(raised_clear_read, at(lock_ptr, offsetof(SoundIrqlLockLayout, raised)));
        const std::uint32_t cleared = frame.clear_raised_flag(old_flag);
        memory.store32(raised_clear_write, at(lock_ptr, offsetof(SoundIrqlLockLayout, raised)), cleared);
        frame.finish();
        return Outcome::lowered_irql;
    }
};

} // namespace halo2::native_sound_irql_lower
