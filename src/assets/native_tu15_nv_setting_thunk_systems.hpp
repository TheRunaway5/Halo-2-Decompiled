#pragma once
// Native TU1.5 Xbox kernel ExQueryNonVolatileSetting import thunk (2E101C).
// Loads the indirect jump target from IAT slot 0x41B6F0 and tail-jumps to it.
#include <cstdint>

namespace halo2::native_nv_setting_thunk {

inline constexpr std::uint32_t import_slot_global = 0x41b6f0u;

struct nv_setting_thunk {
    enum class Access : unsigned {
        import_slot_read,
    };

    enum class Outcome : unsigned {
        forwarded,
    };

    template<class Memory, class Frame>
    static Outcome run(Memory &memory, Frame &frame) {
        const std::uint32_t target = memory.load32(Access::import_slot_read, import_slot_global);
        frame.tail_enter(target);
        return Outcome::forwarded;
    }
};

} // namespace halo2::native_nv_setting_thunk
