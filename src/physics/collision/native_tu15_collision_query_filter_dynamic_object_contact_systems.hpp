#pragma once
// Pure domain logic for TU1.5 dynamic object collision contact filter (1CE2C0).
// Resolves the contact body entity (optional arg0 - 0x10), runs the physics world
// filter predicate, and if accepted for a type-1 dynamic object with valid handle,
// wakes/notifies the object via 0xBBBC0. Always returns 1.0f on x87 ST(0).
#include <cstdint>

namespace halo2::native_collision_query_filter_dynamic_object_contact {

namespace globals {
inline constexpr std::uint32_t kPhysicsWorldPtr = 0x52be48u;
inline constexpr std::uint32_t kObjectArrayPtr = 0x52be5cu;
inline constexpr std::uint32_t kOneFloat = 0x46a0d0u;
inline constexpr std::uint32_t kGetContextTarget = 0x3161e0u;
inline constexpr std::uint32_t kResolveObjectTarget = 0x1d7530u;
inline constexpr std::uint32_t kWakeObjectTarget = 0xbbbc0u;
} // namespace globals

inline constexpr std::uint32_t kEntityHeaderDelta = 0xfffffff0u;
inline constexpr std::uint32_t kDynamicTypeId = 0x1u;

namespace collision_query_filter_dynamic_object_contact {
enum class Outcome : unsigned {
    null_arg_filtered,
    nonnull_arg_filtered,
    not_dynamic_type,
    null_object_ref,
    invalid_object_handle,
    woke_object,
};

template<class Port>
Outcome run(Port &port) {
    const bool has_arg = port.load_entity_header();
    if (!port.invoke_world_filter()) {
        port.finish();
        return has_arg ? Outcome::nonnull_arg_filtered : Outcome::null_arg_filtered;
    }
    if (!port.is_dynamic_type()) {
        port.finish();
        return Outcome::not_dynamic_type;
    }
    if (!port.has_object_ref()) {
        port.finish();
        return Outcome::null_object_ref;
    }
    if (!port.resolve_object_handle()) {
        port.finish();
        return Outcome::invalid_object_handle;
    }
    port.wake_object();
    port.finish();
    return Outcome::woke_object;
}
} // namespace collision_query_filter_dynamic_object_contact

} // namespace halo2::native_collision_query_filter_dynamic_object_contact
