#pragma once
// Pure native logic for DirectSound object operator new (0x00383D5F).
#include <cstddef>
#include <cstdint>

namespace halo2::native_sound_sdk_alloc_object {

inline constexpr std::uint32_t kAllocTagDsob = 0x626f5344u;
inline constexpr std::uint32_t kAllocTrackedTarget = 0x387a32u;

struct AllocObjectArgs {
    std::uint32_t return_addr;
    std::uint32_t byte_count;
};
static_assert(offsetof(AllocObjectArgs, byte_count) == 0x4u);

namespace sound_sdk_alloc_object {

enum class Access : unsigned {
    arg_size_r,
};

enum class Outcome : unsigned {
    allocated,
};

template<class Memory, class Control>
Outcome run(Memory &memory, Control &control) {
    control.push_zero_flag();
    const std::uint32_t bytes = memory.load32(Access::arg_size_r, control.esp() + 8u);
    control.call_alloc(bytes);
    control.finish();
    return Outcome::allocated;
}

} // namespace sound_sdk_alloc_object
} // namespace halo2::native_sound_sdk_alloc_object
