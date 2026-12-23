#pragma once

#include "physics/runtime/native_tu15_frame_update_calls.hpp"
#include "physics/runtime/native_tu15_sphere_flood_transfer_kernel.hpp"
#include "gameplay/objects/native_tu15_indexed_gate_transfer_kernel.hpp"
#include "gameplay/units/native_tu15_damage_update_entry.hpp"

namespace halo2::native_frame_updates {
inline bool damage_reference() {
    static const bool disabled = [] {
        for (const auto *key : {"HALO2_REFERENCE_FRAME_DAMAGE_OBJECT", "HALO2_REFERENCE_FRAME_DAMAGE",
                "HALO2_REFERENCE_LIVE_ENTRY_SCAN", "HALO2_REFERENCE_DAMAGE_UPDATE_ENTRY",
                "HALO2_VERIFY_DAMAGE_UPDATE_ENTRY", "HALO2_REFERENCE_DAMAGE_UPDATE_RETURN",
                "HALO2_VERIFY_DAMAGE_UPDATE_RETURN"})
            if (const auto *p = std::getenv(key); p && *p) return true;
        return false;
    }();
    return disabled;
}

// These scopes are also required on the conventional World path. A
// machine may issue its own sphere query and a death can update gates.
template<class World, class Action>
void with_children(World &world, const Owner &permit, const Services &owner,
                   Word target, Word entry, FP defaults, Action action) {
    if (target == native_type_update::death) {
        native_indexed_gate_transfer::Scope gate(permit, owner, &world, World::valid_frame_transfer,
                                                  native_indexed_gate_transfer::Unit::death_cycle);
        action();
    } else {
        std::optional<native_frame_sphere_flood::Scope> query;
        if (target == native_type_update::machine && !native_frame_sphere_flood::Provider::current)
            query.emplace(permit, owner, &world, World::valid_frame_transfer, defaults,
                          native_frame_sphere_flood::Caller::machine, entry);
        action();
    }
}

template<class World, FP Defaults>
bool dispatch(void *context, const Owner &owner, const Services &services, State &state, Word target) {
#if (defined(__i386__) || defined(__x86_64__)) && !defined(_MSC_VER)
    auto &world = *static_cast<World *>(context);
    const auto entry = state.gp[4];
    static_assert((Defaults.x87_control_word & 63u) == 63u && (Defaults.mxcsr & 0x1f80u) == 0x1f80u);
    if (state.fp.top > 7 || (state.other_flags & 0x8d5u) ||
        state.image != SourcePhysicsContactImage::TitleUpdate15 ||
        (state.other_flags & 0x400u) || (entry & 3u) || entry < owner.low ||
        entry > owner.high || owner.high - entry < 8u) return false;
    const auto active = native_motion_transfer::admit(world, owner, services, state, &owner.cursor);
    if (!active) return false;
    if (target == damage) {
        if (damage_reference() || owner.cursor != damage_site ||
            !native_damage_update_entry_detail::ObjectInput::current || !World::selected_damage_update())
            return false;
        object_damage(state, *active);
    } else {
        if (!native_type_update::Pending::enter_live(state, target, owner.cursor)) return false;
        with_children(world, world.effect_frame_owner(), services, target, entry, Defaults, [&] {
            if (target == native_type_update::death) death(state, *active);
            else scene(state, *active, target);
        });
    }
    return true;
#else
    return false;
#endif
}
} // namespace halo2::native_frame_updates
