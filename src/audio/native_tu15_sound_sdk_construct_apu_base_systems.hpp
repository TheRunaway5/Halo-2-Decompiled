#pragma once
// Pure native logic for DirectSound MCPX APU hardware base constructor (0x0038E801).
#include <cstddef>
#include <cstdint>

namespace halo2::native_sound_sdk_construct_apu_base {

inline constexpr std::uint32_t kApuBaseVtableAddr = 0x421374u;
inline constexpr std::uint32_t kBindAc97Target = 0x38ecf7u;
inline constexpr std::uint32_t kAddRefNullableTarget = 0x38524fu;

struct McpxApuHwBase {
    std::uint32_t vtable;
    std::uint32_t settings_ptr;
    std::uint8_t pad0[0xc];
    std::uint32_t ac97_subobject;
};
static_assert(offsetof(McpxApuHwBase, vtable) == 0x0u);
static_assert(offsetof(McpxApuHwBase, settings_ptr) == 0x4u);
static_assert(offsetof(McpxApuHwBase, ac97_subobject) == 0x14u);

namespace sound_sdk_construct_apu_base {

enum class Access : unsigned {
    vtable_w,
    arg_settings_r,
    settings_w,
};

enum class Outcome : unsigned {
    constructed,
};

template<class Memory, class Control>
Outcome run(Memory &memory, Control &control) {
    const std::uint32_t base = control.prolog();
    memory.store32(Access::vtable_w, base + std::uint32_t(offsetof(McpxApuHwBase, vtable)), kApuBaseVtableAddr);
    control.call_bind_ac97();
    const std::uint32_t sarg = memory.load32(Access::arg_settings_r, control.esp() + 8u);
    const std::uint32_t settings = control.call_add_ref(sarg);
    memory.store32(Access::settings_w, base + std::uint32_t(offsetof(McpxApuHwBase, settings_ptr)), settings);
    control.finish(base);
    return Outcome::constructed;
}

} // namespace sound_sdk_construct_apu_base
} // namespace halo2::native_sound_sdk_construct_apu_base
