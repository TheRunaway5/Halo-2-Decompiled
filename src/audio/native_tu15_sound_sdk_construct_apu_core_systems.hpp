#pragma once
// Pure native logic for DirectSound MCPX APU core constructor (0x0038871C).
#include <cstddef>
#include <cstdint>

namespace halo2::native_sound_sdk_construct_apu_core {

inline constexpr std::uint32_t kBaseVtableAddr = 0x42124cu;
inline constexpr std::uint32_t kApuCoreVtableAddr = 0x4212b0u;
inline constexpr std::uint32_t kApuSubVtableAddr = 0x4212acu;
inline constexpr std::uint32_t kFree2dCounterAddr = 0x390bd0u;
inline constexpr std::uint32_t kFree3dCounterAddr = 0x390bd4u;
inline constexpr std::uint32_t kInitial2dVoiceCount = 0xc0u;
inline constexpr std::uint32_t kInitial3dVoiceCount = 0x40u;
inline constexpr std::uint32_t kConstructApuBaseTarget = 0x38e801u;
inline constexpr std::uint32_t kConstructMappingPoolTarget = 0x38a33au;

struct McpxApuCoreInit {
    std::uint32_t vtable;
    std::uint32_t ref_count;
    std::uint32_t sub_object_vtable;
    std::uint8_t pad0[0x4c];
    std::uint32_t free_2d_ptr;
    std::uint32_t free_3d_ptr;
    std::uint32_t mapping_pool_anchor;
    std::uint8_t pad1[0x424];
    std::uint32_t active_heads[6];
    std::uint32_t deferred_flink;
    std::uint32_t deferred_blink;
    std::uint32_t list_4a8_flink;
    std::uint32_t list_4a8_blink;
    std::uint32_t list_4b0_flink;
    std::uint32_t list_4b0_blink;
};
static_assert(offsetof(McpxApuCoreInit, vtable) == 0x0u);
static_assert(offsetof(McpxApuCoreInit, ref_count) == 0x4u);
static_assert(offsetof(McpxApuCoreInit, sub_object_vtable) == 0x8u);
static_assert(offsetof(McpxApuCoreInit, free_2d_ptr) == 0x58u);
static_assert(offsetof(McpxApuCoreInit, free_3d_ptr) == 0x5cu);
static_assert(offsetof(McpxApuCoreInit, mapping_pool_anchor) == 0x60u);
static_assert(offsetof(McpxApuCoreInit, active_heads) == 0x488u);
static_assert(offsetof(McpxApuCoreInit, deferred_flink) == 0x4a0u);
static_assert(offsetof(McpxApuCoreInit, list_4a8_flink) == 0x4a8u);
static_assert(offsetof(McpxApuCoreInit, list_4b0_flink) == 0x4b0u);

namespace sound_sdk_construct_apu_core {

enum class Access : unsigned {
    arg_settings_r,
    base_vtable_w,
    ref_count_w,
    apu_vtable_w,
    sub_vtable_w,
    free_2d_ptr_w,
    free_3d_ptr_w,
    active_blink_w,
    active_flink_w,
    def_blink_w,
    def_flink_w,
    l4a8_blink_w,
    l4a8_flink_w,
    l4b0_blink_w,
    l4b0_flink_w,
    free_2d_ptr_r,
    free_2d_val_w,
    free_3d_ptr_r,
    free_3d_val_w,
};

enum class Outcome : unsigned {
    constructed,
};

template<class Memory, class Control>
Outcome run(Memory &memory, Control &control) {
    const std::uint32_t apu = control.prolog();
    const std::uint32_t settings = memory.load32(Access::arg_settings_r, control.esp() + 0xcu);
    const std::uint32_t sub = control.prepare_base_ctor(apu, settings);
    memory.store32(Access::base_vtable_w, apu + std::uint32_t(offsetof(McpxApuCoreInit, vtable)), kBaseVtableAddr);
    memory.store32(Access::ref_count_w, apu + std::uint32_t(offsetof(McpxApuCoreInit, ref_count)), 1u);
    control.call_base_ctor();

    control.set_mapping_pool_this(apu + std::uint32_t(offsetof(McpxApuCoreInit, mapping_pool_anchor)));
    memory.store32(Access::apu_vtable_w, apu + std::uint32_t(offsetof(McpxApuCoreInit, vtable)), kApuCoreVtableAddr);
    memory.store32(Access::sub_vtable_w, sub, kApuSubVtableAddr);
    memory.store32(Access::free_2d_ptr_w, apu + std::uint32_t(offsetof(McpxApuCoreInit, free_2d_ptr)), kFree2dCounterAddr);
    memory.store32(Access::free_3d_ptr_w, apu + std::uint32_t(offsetof(McpxApuCoreInit, free_3d_ptr)), kFree3dCounterAddr);
    control.call_mapping_pool_ctor();

    std::uint32_t head = control.init_active_heads_loop(apu);
    for (;;) {
        memory.store32(Access::active_blink_w, head + 4u, head);
        memory.store32(Access::active_flink_w, head, head);
        if (!control.step_active_heads_loop(head)) break;
    }

    const std::uint32_t h4a0 = control.set_eax(apu + 0x4a0u);
    memory.store32(Access::def_blink_w, apu + 0x4a4u, h4a0);
    memory.store32(Access::def_flink_w, h4a0, h4a0);
    const std::uint32_t h4a8 = control.set_eax(apu + 0x4a8u);
    memory.store32(Access::l4a8_blink_w, apu + 0x4acu, h4a8);
    memory.store32(Access::l4a8_flink_w, h4a8, h4a8);
    const std::uint32_t h4b0 = control.set_eax(apu + 0x4b0u);
    memory.store32(Access::l4b0_blink_w, apu + 0x4b4u, h4b0);
    memory.store32(Access::l4b0_flink_w, h4b0, h4b0);

    const std::uint32_t p2d = memory.load32(Access::free_2d_ptr_r, apu + std::uint32_t(offsetof(McpxApuCoreInit, free_2d_ptr)));
    memory.store32(Access::free_2d_val_w, p2d, kInitial2dVoiceCount);
    const std::uint32_t p3d = memory.load32(Access::free_3d_ptr_r, apu + std::uint32_t(offsetof(McpxApuCoreInit, free_3d_ptr)));
    memory.store32(Access::free_3d_val_w, p3d, kInitial3dVoiceCount);
    control.finish(apu);
    return Outcome::constructed;
}

} // namespace sound_sdk_construct_apu_core
} // namespace halo2::native_sound_sdk_construct_apu_core
