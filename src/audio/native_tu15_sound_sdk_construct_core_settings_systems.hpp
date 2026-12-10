#pragma once
// Pure native logic for DirectSound core settings constructor (0x00386D4A).
#include <cstddef>
#include <cstdint>

namespace halo2::native_sound_sdk_construct_core_settings {

inline constexpr std::uint32_t kCoreSettingsVtableAddr = 0x42124cu;
inline constexpr std::uint32_t kDefaultListenerTableSrc = 0x38f8ccu;
inline constexpr std::uint32_t kDefaultI3dl2TableSrc = 0x38f898u;
inline constexpr std::uint32_t kOverrideSpeakerConfigAddr = 0x390be8u;
inline constexpr std::uint32_t kActiveSpeakerConfigAddr = 0x390be4u;
inline constexpr std::uint32_t kQuerySurroundCapsTarget = 0x37da9au;
inline constexpr std::uint32_t kSet3dPairTarget = 0x3841f0u;

struct CoreSettingsLayout {
    std::uint32_t vtable;
    std::uint32_t ref_count;
    std::uint8_t pad0[0x8];
    std::uint8_t mix_bin_headroom[0x20];
    std::uint32_t listener_dirty_mask;
    std::uint32_t pad1;
    std::uint32_t listener_block[0xf];
    std::uint32_t pad2[3];
    std::uint32_t i3dl2_dirty_mask;
    std::uint32_t i3dl2_block[0xc];
};
static_assert(offsetof(CoreSettingsLayout, vtable) == 0x0u);
static_assert(offsetof(CoreSettingsLayout, ref_count) == 0x4u);
static_assert(offsetof(CoreSettingsLayout, mix_bin_headroom) == 0x10u);
static_assert(offsetof(CoreSettingsLayout, listener_dirty_mask) == 0x30u);
static_assert(offsetof(CoreSettingsLayout, listener_block) == 0x38u);
static_assert(offsetof(CoreSettingsLayout, i3dl2_dirty_mask) == 0x80u);
static_assert(offsetof(CoreSettingsLayout, i3dl2_block) == 0x84u);

namespace sound_sdk_construct_core_settings {

enum class Access : unsigned {
    ref_count_w,
    vtable_w,
    listener_dirty1_w,
    i3dl2_dirty1_w,
    listener_dirty2_w,
    i3dl2_dirty2_w,
    override_cfg_r,
    active_cfg_w,
    last_headroom_w,
};

enum class Outcome : unsigned {
    used_override_config,
    queried_nv_config,
};

template<class Memory, class Control>
Outcome run(Memory &memory, Control &control) {
    const std::uint32_t obj = control.prolog();
    memory.store32(Access::ref_count_w, obj + std::uint32_t(offsetof(CoreSettingsLayout, ref_count)), 1u);
    memory.store32(Access::vtable_w, obj + std::uint32_t(offsetof(CoreSettingsLayout, vtable)), kCoreSettingsVtableAddr);
    control.copy_listener_defaults(obj + std::uint32_t(offsetof(CoreSettingsLayout, listener_block)), kDefaultListenerTableSrc);
    const std::uint32_t i3dl2_dirty_addr = control.setup_dirty_constants(obj);
    memory.store32(Access::listener_dirty1_w, obj + std::uint32_t(offsetof(CoreSettingsLayout, listener_dirty_mask)), 0x3fu);
    memory.store32(Access::i3dl2_dirty1_w, i3dl2_dirty_addr, 0xfffu);
    control.copy_i3dl2_defaults(obj + std::uint32_t(offsetof(CoreSettingsLayout, i3dl2_block)), kDefaultI3dl2TableSrc);
    memory.store32(Access::listener_dirty2_w, obj + std::uint32_t(offsetof(CoreSettingsLayout, listener_dirty_mask)), 0x3fu);
    memory.store32(Access::i3dl2_dirty2_w, i3dl2_dirty_addr, 0xfffu);

    std::uint32_t cfg = memory.load32(Access::override_cfg_r, kOverrideSpeakerConfigAddr);
    Outcome outcome = Outcome::used_override_config;
    if (control.needs_nv_query(cfg)) {
        cfg = control.call_query_surround();
        outcome = Outcome::queried_nv_config;
    }
    memory.store32(Access::active_cfg_w, kActiveSpeakerConfigAddr, cfg);
    control.fill_default_headrooms(obj + std::uint32_t(offsetof(CoreSettingsLayout, mix_bin_headroom)));
    control.prepare_set_3d_pair(obj);
    memory.store8(Access::last_headroom_w, obj + 0x2fu, 0u);
    control.call_set_3d_pair_and_finish(obj);
    return outcome;
}

} // namespace sound_sdk_construct_core_settings
} // namespace halo2::native_sound_sdk_construct_core_settings
