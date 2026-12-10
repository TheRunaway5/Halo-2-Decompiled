#pragma once
// Native TU1.5 profile binding user rank query (192B91).
// Reads the user's binding slot value at 0x55D974 + user_index * 0xC74,
// returning 4 instead if the global override byte at 0x51D2C8 is non-zero.
#include <cstdint>

namespace halo2::native_profile_binding_query_user_rank {

struct profile_binding_query_user_rank {
    static constexpr std::uint32_t override_flag_global = 0x51d2c8u;
    static constexpr std::uint32_t profile_rank_base = 0x55d974u;
    static constexpr std::uint32_t profile_stride = 0xc74u;

    enum class Access : unsigned {
        override_flag_read,
        profile_rank_read,
    };

    enum class Outcome : unsigned {
        returned_profile_value,
        override_returned_four,
    };

    template<class Memory, class Port>
    static Outcome run(Memory &memory, Port &port) {
        using enum Access;
        const std::uint32_t offset = port.mul_stride(port.eax_val(), profile_stride);
        const std::uint8_t flag = memory.load8(override_flag_read, override_flag_global);
        const bool overridden = port.is_nonzero_cmp0_byte(flag);
        (void)memory.load32(profile_rank_read, profile_rank_base + offset);
        port.at(0x192ba4u);
        if (overridden) {
            port.push_pop_four();
            port.finish();
            return Outcome::override_returned_four;
        }
        port.finish();
        return Outcome::returned_profile_value;
    }
};
} // namespace halo2::native_profile_binding_query_user_rank
