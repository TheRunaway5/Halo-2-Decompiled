#pragma once
// Pure native logic for DirectSound SGE mapping pool constructor (0x0038A33A).
#include <cstddef>
#include <cstdint>

namespace halo2::native_sound_sdk_construct_mapping_pool {

inline constexpr std::uint32_t kMappingPoolVtableAddr = 0x4212f0u;
inline constexpr std::uint32_t kFreeSgesCounterAddr = 0x390bd8u;

struct SgeMappingPool {
    std::uint32_t vtable;
    std::uint32_t active_flink;
    std::uint32_t active_blink;
    std::uint32_t free_flink;
    std::uint32_t free_blink;
    std::uint32_t entries_buffer;
    std::uint32_t largest_free_ptr;
    std::uint32_t free_counter_ptr;
};
static_assert(offsetof(SgeMappingPool, vtable) == 0x0u);
static_assert(offsetof(SgeMappingPool, active_flink) == 0x4u);
static_assert(offsetof(SgeMappingPool, active_blink) == 0x8u);
static_assert(offsetof(SgeMappingPool, free_flink) == 0xcu);
static_assert(offsetof(SgeMappingPool, free_blink) == 0x10u);
static_assert(offsetof(SgeMappingPool, free_counter_ptr) == 0x1cu);

namespace sound_sdk_construct_mapping_pool {

enum class Access : unsigned {
    active_blink_w,
    active_flink_w,
    vtable_w,
    counter_ptr_w,
    free_blink_w,
    free_flink_w,
};

enum class Outcome : unsigned {
    constructed,
};

template<class Memory, class Control>
Outcome run(Memory &memory, Control &control) {
    const std::uint32_t pool = control.capture_this();
    const std::uint32_t active = control.set_ecx(pool + std::uint32_t(offsetof(SgeMappingPool, active_flink)));
    memory.store32(Access::active_blink_w, pool + std::uint32_t(offsetof(SgeMappingPool, active_blink)), active);
    memory.store32(Access::active_flink_w, active, active);
    const std::uint32_t free_h = control.set_ecx(pool + std::uint32_t(offsetof(SgeMappingPool, free_flink)));
    memory.store32(Access::vtable_w, pool + std::uint32_t(offsetof(SgeMappingPool, vtable)), kMappingPoolVtableAddr);
    memory.store32(Access::counter_ptr_w, pool + std::uint32_t(offsetof(SgeMappingPool, free_counter_ptr)), kFreeSgesCounterAddr);
    memory.store32(Access::free_blink_w, pool + std::uint32_t(offsetof(SgeMappingPool, free_blink)), free_h);
    memory.store32(Access::free_flink_w, free_h, free_h);
    control.finish();
    return Outcome::constructed;
}

} // namespace sound_sdk_construct_mapping_pool
} // namespace halo2::native_sound_sdk_construct_mapping_pool
