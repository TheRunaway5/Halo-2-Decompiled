#pragma once
#include "physics/vehicles/native_tu15_frame_steering_power.hpp"
#include "physics/runtime/physics_instruction_remap_tu15.hpp"
#include <cstdio>
#include <cstdlib>

namespace halo2::native_frame_vehicle_calls {
using namespace native_frame_steering_power;

struct Totals {
    unsigned long long animation{}, suspension{}, idle{}, faults{}, handles{}, stores{},
        requests{}, fields{}, writes{}, resolves{}, resolve_fields{}, returns{}, policy{}, remap{}, layout{};
    ~Totals() {
        if (animation || suspension || idle || policy || remap || layout)
            std::fprintf(stderr, "Native frame vehicle calls: animation=%llu suspension=%llu idle=%llu "
                "faults=%llu handles=%llu stores=%llu requests=%llu fields=%llu writes=%llu "
                "resolves=%llu resolve_fields=%llu returns=%llu policy=%llu remap=%llu layout=%llu\n",
                animation, suspension, idle, faults, handles, stores, requests, fields, writes,
                resolves, resolve_fields, returns, policy, remap, layout);
    }
};
inline Totals *counts() {
    static const bool enabled = std::getenv("HALO2_NATIVE_FRAME_TICK_STATS") != nullptr;
    if (!enabled) return nullptr;
    thread_local Totals value;
    return &value;
}
inline bool decline(unsigned long long Totals::*reason) {
    if (auto *c = counts()) ++(c->*reason);
    return false;
}

// These are the instruction sites skipped in the caller, in canonical
// order. Only the suspension's 0/1 flag is an immediate. F1C97 pushes
// ECX, which points into the current caller's request.
inline bool matches(const State &s, const Call &call, Word entry) {
    static const bool original = std::getenv("HALO2_REFERENCE_FRAME_VEHICLE_CALLS") ||
                                 std::getenv("HALO2_CENSUS_NATIVE_BRIDGES");
    if (original) return false;
    const auto *map = s.services.instruction.target<PhysicsInstructionRemapTu15>();
    if (!map || s.gp[5] != call.handle || call.resume != Word(call.operation) + 0xf25u)
        return decline(&Totals::remap);
    // F2345 allocates 1984h and F2359..F2374 save four registers.
    if (entry < 0x1994u || s.gp[4] != entry - 0x1994u) return decline(&Totals::layout);
    switch (call.operation) {
    case Operation::animation: {
        constexpr Word sites[]{0xf1c97u,0xf1c98u,0xf1c99u,0xf1c9bu,0xf1ca0u};
        if (call.target != 0x113d30u || !map->covers(sites,0xf20u)) return decline(&Totals::remap);
        if (call.argument != s.gp[1] || call.argument != s.gp[4] + 0x20u) return decline(&Totals::layout);
        return true;
    }
    case Operation::suspension: {
        constexpr Word sites[]{0xf1730u,0xf1732u,0xf1733u,0xf1738u};
        if (call.target != 0xf8bd0u || call.argument != 1 || !map->covers(sites,0xf20u))
            return decline(&Totals::remap);
        return true;
    }
    case Operation::idle: {
        constexpr Word sites[]{0xf164au,0xf164cu,0xf164du,0xf1652u};
        if (call.target != 0xf8bd0u || call.argument != 0 || !map->covers(sites,0xf20u))
            return decline(&Totals::remap);
        return true;
    }
    }
    return decline(&Totals::remap);
}
} // namespace halo2::native_frame_vehicle_calls
