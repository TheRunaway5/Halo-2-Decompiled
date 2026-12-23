#pragma once
// Pure native domain logic for emitting a decal on particle collision (250380).
#include <cstddef>
#include <cstdint>

namespace halo2::native_effect_particle_frame_emit_particle_collision_decal {

inline constexpr std::uint32_t kFrameSize = 0x8u;
inline constexpr std::uint32_t kLocateClusterTarget = 0x11e600u;
inline constexpr std::uint32_t kResolveInterfaceTarget = 0x13a6b0u;
inline constexpr std::uint32_t kComputeSpeedTarget = 0x2501c0u;
inline constexpr std::uint32_t kEmitDecalTarget = 0x18af70u;
inline constexpr std::uint32_t kVtableAllowDecalOffset = 0x30u;
inline constexpr std::uint32_t kDecalLayerTag = 0xau;
inline constexpr std::uint32_t kInvalidHandle = 0xffffffffu;

struct ParticleDatum {
    std::uint8_t pad_00[0x1cu];
    std::uint32_t pos_x;
};
static_assert(offsetof(ParticleDatum, pos_x) == 0x1cu);

struct CollisionInfo {
    std::uint8_t pad_00[0xcu];
    std::uint32_t normal_x;
    std::uint8_t pad_10[0x8u];
    std::uint32_t velocity_x;
    std::uint8_t pad_1c[0x8u];
    std::uint16_t surface_index;
};
static_assert(offsetof(CollisionInfo, normal_x) == 0xcu);
static_assert(offsetof(CollisionInfo, velocity_x) == 0x18u);
static_assert(offsetof(CollisionInfo, surface_index) == 0x24u);

namespace effect_particle_frame_emit_particle_collision_decal {

enum class Access : unsigned {
    arg0_r,
    vtable_ptr_r,
    vtable_slot_r,
    surface_index_r,
    arg0_surface_w,
    speed_arg_w,
    packed_surface_arg_r,
    arg1_r,
};

enum class Outcome : unsigned {
    no_hit_info,
    emitted,
};

template<class Memory, class Adapter>
Outcome run(Memory &memory, Adapter &adapter) {
    adapter.enter_and_locate();
    if (adapter.hit_info_is_null()) {
        adapter.finish();
        return Outcome::no_hit_info;
    }
    memory.load32(Access::arg0_r, adapter.arg0_addr());
    const std::uint32_t iface = adapter.call_resolve_interface();
    const std::uint32_t vtbl = memory.load32(Access::vtable_ptr_r, iface);
    adapter.set_this_ptr(iface);
    const std::uint32_t slot_target = memory.load32(Access::vtable_slot_r, vtbl + kVtableAllowDecalOffset);
    adapter.call_vtable_query(slot_target);
    const std::uint32_t mode_arg = adapter.compute_mode_from_flag();
    const std::uint16_t surf = memory.load16(Access::surface_index_r, adapter.hit_info_ptr() + offsetof(CollisionInfo, surface_index));
    memory.store16(Access::arg0_surface_w, adapter.arg0_addr(), surf);
    const std::uint32_t speed_bits = adapter.call_compute_speed();
    const std::uint32_t speed_slot = adapter.push_speed_slot();
    memory.store32(Access::speed_arg_w, speed_slot, speed_bits);
    adapter.push_location_and_normal();
    const std::uint32_t packed_surf = memory.load32(Access::packed_surface_arg_r, adapter.packed_surface_arg_addr());
    adapter.push_surface_and_mode(packed_surf, mode_arg);
    const std::uint32_t arg1 = memory.load32(Access::arg1_r, adapter.arg1_addr());
    adapter.call_emit_decal(arg1);
    adapter.finish();
    return Outcome::emitted;
}

} // namespace effect_particle_frame_emit_particle_collision_decal
} // namespace halo2::native_effect_particle_frame_emit_particle_collision_decal
