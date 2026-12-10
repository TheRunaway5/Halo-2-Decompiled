#pragma once
// Native TU1.5 Xbox audio IRQL lock raise (383D70).
// Reads KPCR CurrentIrql at fs:[0x24]; if below DISPATCH_LEVEL (2), stores 1
// into lock->raised (+0x04), invokes KfRaiseIrql (IAT 0x41B7AC) with CL=2, and
// saves the previous IRQL byte to lock->saved_irql (+0x00). Otherwise stores 0
// into lock->raised and returns immediately.
#include <cstddef>
#include <cstdint>

namespace halo2::native_sound_irql_raise {

inline constexpr std::uint32_t kpcr_irql_offset = 0x24u;
inline constexpr std::uint32_t kf_raise_irql_iat_global = 0x41b7acu;
inline constexpr std::uint8_t dispatch_irql_level = 2u;

struct SoundIrqlLockLayout {
    std::uint8_t saved_irql; // +0x00
    std::byte pad_01[3];
    std::uint32_t raised;    // +0x04
};
static_assert(offsetof(SoundIrqlLockLayout, saved_irql) == 0x00u);
static_assert(offsetof(SoundIrqlLockLayout, raised) == 0x04u);
static_assert(sizeof(SoundIrqlLockLayout) == 0x08u);

inline std::uint32_t at(std::uint32_t base, std::uint32_t offset) { return base + offset; }

struct sound_irql_raise {
    enum class Access : unsigned {
        kpcr_irql_read,
        raised_flag_write,
        kf_raise_irql_iat_read,
        saved_irql_write,
    };

    enum class Outcome : unsigned {
        already_at_dispatch_level,
        raised_to_dispatch_level,
    };

    template<class Memory, class Frame>
    static Outcome run(Memory &memory, Frame &frame, std::uint32_t lock_ptr) {
        using enum Access;

        frame.prologue(lock_ptr);
        const std::uint32_t cur_irql = memory.load8(kpcr_irql_read, frame.kpcr_irql_addr());
        const std::uint32_t needs_raise = frame.check_below_dispatch(cur_irql);
        memory.store32(raised_flag_write, at(lock_ptr, offsetof(SoundIrqlLockLayout, raised)), needs_raise);
        if (needs_raise == 0u) {
            frame.finish();
            return Outcome::already_at_dispatch_level;
        }
        const std::uint32_t target = memory.load32(kf_raise_irql_iat_read, kf_raise_irql_iat_global);
        const std::uint32_t old_irql = frame.call_kf_raise_irql(target);
        memory.store8(saved_irql_write, at(lock_ptr, offsetof(SoundIrqlLockLayout, saved_irql)), old_irql & 0xffu);
        frame.finish();
        return Outcome::raised_to_dispatch_level;
    }
};

} // namespace halo2::native_sound_irql_raise
