#pragma once
// Pure native logic for DirectSound COM GetCaps interface thunk (0x0038568E).
#include <cstddef>
#include <cstdint>

namespace halo2::native_sound_sdk_com_get_caps {

inline constexpr std::uint32_t kGetCapsTarget = 0x3842b0u;

struct ComGetCapsArgs {
    std::uint32_t return_addr;
    std::uint32_t iface_ptr;
    std::uint32_t caps_out_ptr;
};
static_assert(offsetof(ComGetCapsArgs, iface_ptr) == 0x4u);
static_assert(offsetof(ComGetCapsArgs, caps_out_ptr) == 0x8u);

namespace sound_sdk_com_get_caps {

enum class Access : unsigned {
    arg_iface_r,
    arg_caps_r,
};

enum class Outcome : unsigned {
    forwarded,
};

template<class Memory, class Control>
Outcome run(Memory &memory, Control &control) {
    const std::uint32_t esp = control.esp();
    const std::uint32_t iface = memory.load32(Access::arg_iface_r, esp + std::uint32_t(offsetof(ComGetCapsArgs, iface_ptr)));
    const std::uint32_t caps = memory.load32(Access::arg_caps_r, esp + std::uint32_t(offsetof(ComGetCapsArgs, caps_out_ptr)));
    control.adjust_and_forward(iface, caps);
    control.finish();
    return Outcome::forwarded;
}

} // namespace sound_sdk_com_get_caps
} // namespace halo2::native_sound_sdk_com_get_caps
