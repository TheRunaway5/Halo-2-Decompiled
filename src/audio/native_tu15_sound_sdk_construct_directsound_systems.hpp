#pragma once
// Pure native logic for DirectSound root API object constructor (0x00384212).
#include <cstddef>
#include <cstdint>

namespace halo2::native_sound_sdk_construct_directsound {

inline constexpr std::uint32_t kDirectSoundVtableAddr = 0x4211c0u;
inline constexpr std::uint32_t kSingletonGlobalAddr = 0x391278u;

struct DirectSoundRootObject {
    std::uint32_t vtable;
    std::uint32_t ref_count;
    std::uint32_t pad[2];
    std::uint32_t list_flink;
    std::uint32_t list_blink;
};
static_assert(offsetof(DirectSoundRootObject, vtable) == 0x0u);
static_assert(offsetof(DirectSoundRootObject, ref_count) == 0x4u);
static_assert(offsetof(DirectSoundRootObject, list_flink) == 0x10u);
static_assert(offsetof(DirectSoundRootObject, list_blink) == 0x14u);

namespace sound_sdk_construct_directsound {

enum class Access : unsigned {
    ref_count_w,
    vtable_w,
    singleton_w,
    list_blink_w,
    list_flink_w,
};

enum class Outcome : unsigned {
    constructed,
};

template<class Memory, class Control>
Outcome run(Memory &memory, Control &control) {
    const std::uint32_t obj = control.capture_this();
    const std::uint32_t list_head = obj + std::uint32_t(offsetof(DirectSoundRootObject, list_flink));
    memory.store32(Access::ref_count_w, obj + std::uint32_t(offsetof(DirectSoundRootObject, ref_count)), 2u);
    memory.store32(Access::vtable_w, obj + std::uint32_t(offsetof(DirectSoundRootObject, vtable)), kDirectSoundVtableAddr);
    memory.store32(Access::singleton_w, kSingletonGlobalAddr, obj);
    memory.store32(Access::list_blink_w, obj + std::uint32_t(offsetof(DirectSoundRootObject, list_blink)), list_head);
    memory.store32(Access::list_flink_w, list_head, list_head);
    control.finish();
    return Outcome::constructed;
}

} // namespace sound_sdk_construct_directsound
} // namespace halo2::native_sound_sdk_construct_directsound
