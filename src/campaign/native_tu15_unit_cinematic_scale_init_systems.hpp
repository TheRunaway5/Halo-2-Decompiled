#pragma once
// Native TU1.5 unit cinematic scale initializer (380DF0).
// Copies the float constant at 0x46A49C into 0x5564DC via XMM0.
#include <cstdint>

namespace halo2::native_unit_cinematic_scale_init {

inline constexpr std::uint32_t scale_constant_global = 0x46a49cu;
inline constexpr std::uint32_t scale_target_global = 0x5564dcu;

struct unit_cinematic_scale_init {
    enum class Access : unsigned {
        constant_read,
        target_write,
    };

    enum class Outcome : unsigned {
        initialized,
    };

    template<class Memory, class Frame>
    static Outcome run(Memory &memory, Frame &frame) {
        using enum Access;
        const std::uint32_t bits = memory.load32(constant_read, scale_constant_global);
        memory.store32(target_write, scale_target_global, bits);
        frame.finish();
        return Outcome::initialized;
    }
};

} // namespace halo2::native_unit_cinematic_scale_init
