#pragma once
// Native TU1.5 level-handle signed int32 greater-than comparator (1A6000).
// Returns AL = 1 if int32([esp+4]) > int32([esp+8]) else 0, popping 12 bytes
// (three stdcall arguments: a, b, unused context).
#include <cstdint>

namespace halo2::native_level_handles_cmp_gt_int32 {

inline constexpr std::uint32_t kArgAOff = 0x4u;
inline constexpr std::uint32_t kArgBOff = 0x8u;
inline constexpr std::uint32_t kStackPopBytes = 12u;

struct level_handles_cmp_gt_int32 {
    enum class Access : unsigned {
        arg_a_read,
        arg_b_read,
    };

    enum class Outcome : unsigned {
        not_greater,
        greater,
    };

    template<class Memory, class Abi>
    static Outcome run(Memory &memory, Abi &abi) {
        const std::uint32_t a = memory.load32(Access::arg_a_read, abi.esp_val() + kArgAOff);
        const std::uint32_t b = memory.load32(Access::arg_b_read, abi.esp_val() + kArgBOff);
        const bool gt = abi.compare_gt_and_set_al(a, b);
        abi.finish(kStackPopBytes);
        return gt ? Outcome::greater : Outcome::not_greater;
    }
};

} // namespace halo2::native_level_handles_cmp_gt_int32
