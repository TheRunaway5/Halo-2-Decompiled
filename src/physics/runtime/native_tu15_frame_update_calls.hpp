#pragma once

#include "physics/runtime/native_tu15_motion_transfer_policy.hpp"
#include "physics/runtime/native_tu15_type_update.hpp"
#include <cstdio>

namespace halo2::native_frame_updates {
using State = physics_world_runtime_detail::WorldState;
using Owner = native_frame_tick::Owner;
using Services = SourcePhysicsWorldRuntimeServices;
using FP = SourcePhysicsFactoryFloatingPoint;
using Word = std::uint32_t;
inline constexpr Word damage = 0xd8330u;
inline constexpr Word damage_site = 0xbe557u;

// A binding belongs to one World and one run of the update pass. The
// original typed argument offer is live until this call returns or stops.
struct Binding {
    void *world;
    bool (*invoke)(void *, const Owner &, const Services &, State &, Word);
};

// Defined in the three selected owner units, next to their private children.
void scene(State &, FP, Word);
void death(State &, FP);
void object_damage(State &, FP);

inline bool reference() {
    static const bool disabled = [] {
        for (const auto *key : {"HALO2_REFERENCE_FRAME_UPDATE_CALLS", "HALO2_REFERENCE_NATIVE_FRAME_TICK",
                "HALO2_REFERENCE_OBJECT_TICK", "HALO2_VERIFY_OBJECT_TICK",
                "HALO2_REFERENCE_INSTRUCTION_CALLBACKS", "HALO2_REFERENCE_LITERAL_INSTRUCTIONS",
                "HALO2_REFERENCE_SOURCE_CALL_WORD_STORES", "HALO2_REFERENCE_WRITE_DISPATCH",
                "HALO2_LIVE_DISPATCH_STATS", "HALO2_CENSUS_NATIVE_BRIDGES", "HALO2_INSTRUCTION_CENSUS"})
            if (const auto *p = std::getenv(key); p && *p) return true;
        return false;
    }();
    return disabled;
}

struct Counts {
    unsigned long long machines{}, devices{}, deaths{}, damage_calls{}, declined{}, stopped{};
    ~Counts() {
        const auto direct = machines + devices + deaths + damage_calls;
        if (direct || declined)
            std::fprintf(stderr,"Native update calls: calls=%llu direct=%llu machines=%llu devices=%llu "
                                "deaths=%llu damage=%llu declined=%llu stopped=%llu\n",
                         direct + declined, direct, machines, devices, deaths, damage_calls, declined, stopped);
    }
};

inline Counts *metrics() {
    static const bool enabled = std::getenv("HALO2_NATIVE_FRAME_TICK_STATS") != nullptr;
    if (!enabled) return nullptr;
    thread_local Counts counts;
    return &counts;
}

inline bool invoke(const Binding *binding, const Owner &owner, const Services &services,
                   State &state, Word target) {
    if (!binding || reference()) return false;
    auto *counts = metrics();
    if (!counts) return binding->invoke(binding->world, owner, services, state, target);
    auto &direct = target == damage ? counts->damage_calls :
                   target == native_type_update::machine ? counts->machines :
                   target == native_type_update::device ? counts->devices : counts->deaths;
    try {
        if (binding->invoke(binding->world, owner, services, state, target)) {
            ++direct;
            return true;
        }
    } catch (...) {
        ++direct;
        ++counts->stopped;
        throw;
    }
    ++counts->declined;
    return false;
}
} // namespace halo2::native_frame_updates
