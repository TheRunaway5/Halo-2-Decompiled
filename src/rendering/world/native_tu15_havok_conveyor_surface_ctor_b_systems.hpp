#pragma once
// Native TU1.5 Havok conveyor surface response constructor B (31F820).
// Pure logic: calls base constructor 0x326100 on `this` (ECX), installs vtable
// 0x41EDBC at +0x0 and secondary vtable 0x41ED80 at +0x8, and returns `this`.
#include <cstddef>
#include <cstdint>

namespace halo2::native_havok_conveyor_surface_ctor_b {

inline constexpr std::uint32_t base_ctor_target = 0x326100u;
inline constexpr std::uint32_t primary_vtable = 0x41edbcu;
inline constexpr std::uint32_t secondary_vtable = 0x41ed80u;

struct ConveyorSurfaceObject {
    std::uint32_t vtable0;
    std::uint32_t reserved04;
    std::uint32_t vtable8;
};
static_assert(offsetof(ConveyorSurfaceObject, vtable0) == 0x0u);
static_assert(offsetof(ConveyorSurfaceObject, vtable8) == 0x8u);

namespace havok_conveyor_surface_ctor_b {

enum class Access : unsigned {
    primary_vtable_write,
    secondary_vtable_write,
};

enum class Outcome : unsigned {
    constructed,
};

template<class Memory, class Frame>
Outcome run(Memory &memory, Frame &frame) {
    using enum Access;
    const std::uint32_t self = frame.save_self_and_call_base(base_ctor_target);
    memory.store32(primary_vtable_write, self + offsetof(ConveyorSurfaceObject, vtable0), primary_vtable);
    memory.store32(secondary_vtable_write, self + offsetof(ConveyorSurfaceObject, vtable8), secondary_vtable);
    frame.finish();
    return Outcome::constructed;
}

} // namespace havok_conveyor_surface_ctor_b
} // namespace halo2::native_havok_conveyor_surface_ctor_b
