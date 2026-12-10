#pragma once
// Pure native logic for DirectSound core settings 3D pair copy/reset (0x003841F0).
#include <cstddef>
#include <cstdint>

namespace halo2::native_sound_sdk_set_3d_pair {

struct DwordPair {
    std::uint32_t first;
    std::uint32_t second;
};
static_assert(offsetof(DwordPair, first) == 0x0u);
static_assert(offsetof(DwordPair, second) == 0x4u);

struct CoreSettingsPairSlot {
    std::uint8_t pad0[0x8];
    std::uint32_t pair_first;
    std::uint32_t pair_second;
};
static_assert(offsetof(CoreSettingsPairSlot, pair_first) == 0x8u);
static_assert(offsetof(CoreSettingsPairSlot, pair_second) == 0xcu);

namespace sound_sdk_set_3d_pair {

enum class Access : unsigned {
    arg_src_r,
    src_first_r,
    dst_first_w,
    src_second_r,
    dst_second_w,
};

enum class Outcome : unsigned {
    copied_pair,
    filled_invalid,
};

template<class Memory, class Control>
Outcome run(Memory &memory, Control &control) {
    const std::uint32_t src = memory.load32(Access::arg_src_r, control.esp() + 4u);
    const std::uint32_t obj = control.obj_ptr();
    if (control.test_zero32(src)) {
        control.fill_invalid_pair(obj + std::uint32_t(offsetof(CoreSettingsPairSlot, pair_first)));
        control.finish();
        return Outcome::filled_invalid;
    }
    const std::uint32_t w0 = memory.load32(Access::src_first_r, src + std::uint32_t(offsetof(DwordPair, first)));
    memory.store32(Access::dst_first_w, obj + std::uint32_t(offsetof(CoreSettingsPairSlot, pair_first)), w0);
    const std::uint32_t w1 = memory.load32(Access::src_second_r, src + std::uint32_t(offsetof(DwordPair, second)));
    memory.store32(Access::dst_second_w, obj + std::uint32_t(offsetof(CoreSettingsPairSlot, pair_second)), w1);
    control.finish();
    return Outcome::copied_pair;
}

} // namespace sound_sdk_set_3d_pair
} // namespace halo2::native_sound_sdk_set_3d_pair
