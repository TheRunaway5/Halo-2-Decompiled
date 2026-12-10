#pragma once

#include "gameplay/weapons/native_tu15_weapon_reload.hpp"

#include <cstdlib>

namespace halo2::native_tu15_observed_collision_ray_cluster_hit {
using namespace native_tu15_weapon_reload;
using native_tu15_leaves::ordered_difference_ss;

inline bool reference_mode() {
    static const bool selected = [] {
        const auto *value = std::getenv("HALO2_REFERENCE_OBSERVED_COLLISION_RAY_CLUSTER_HIT");
        return value && *value && *value != '0';
    }();
    return selected;
}

// EAX and ECX carry the plane and its model record from the sign test.
// Publish the hit only when the crossing is closer than the current result.
template<class State>
bool publish(State &state) {
    Frame frame{state};
    auto &flags = frame.flags;
    auto &[plane, model, flip, payload, stack, result, index, destination] = frame.gp;
    auto &x = state.xmm;
    constexpr unsigned absolute_dot = 0x18u, distance = 0x30u, dot = 0x34u;
    constexpr unsigned fraction = 4u, material = 0x24u, result_plane = 0x28u;
    const auto scalar = [&](std::uint32_t pc, std::uint32_t address) {
        return _mm_set_ss(f(frame.read(pc, address)));
    };
    const auto store_scalar = [&](std::uint32_t pc, std::uint32_t address, __m128 value) {
        frame.store(pc, address, 4, u(_mm_cvtss_f32(value)));
    };
    const auto load = [&](std::uint32_t pc, std::uint32_t address) {
        state.fp.push(native_two_bone_solve::x87::load(frame.read(pc, address)));
    };
    const auto absolute = [&](std::uint32_t pc) {
        frame.at(pc);
        state.fp.st(0) = std::fabs(state.fp.st(0));
        state.fp.status &= ~0x200u;
    };

    load(0x16c9b8u, stack + dot);
    absolute(0x16c9bcu);
    frame.at(0x16c9beu);
    native_two_bone_solve::x87::store_pop(state, 0x16c9beu, stack + absolute_dot);
    load(0x16c9c2u, stack + distance);
    absolute(0x16c9c6u);
    load(0x16c9c8u, stack + absolute_dot);
    frame.at(0x16c9ccu);
    state.compare_and_pop(state.fp.st(1));
    frame.at(0x16c9ceu);
    state.fp.pop();
    frame.at(0x16c9d0u);
    if (flags.cf || flags.zf) return false;

    x[2] = scalar(0x16c9d6u, stack + absolute_dot);
    flags.scalar_compare(x[2], scalar(0x16c9dcu, 0x46a0ecu), false);
    frame.at(0x16c9e3u);
    if (flags.cf) return false;

    frame.at(0x16c9e9u);
    x[2] = x[0];
    frame.at(0x16c9ecu);
    x[2] = _mm_div_ss(x[2], x[1]);
    frame.at(0x16c9f0u);
    x[1] = x[3];
    frame.at(0x16c9f3u);
    x[1] = ordered_difference_ss(x[1], x[2]);
    x[2] = scalar(0x16c9f7u, result + fraction);
    frame.at(0x16c9fcu);
    flags.scalar_compare(x[2], x[1], false);
    frame.at(0x16c9ffu);
    if (flags.cf || flags.zf) return false;

    frame.at(0x16ca05u);
    flags.scalar_compare(x[3], x[0], false);
    frame.at(0x16ca08u);
    if (flags.cf || flags.zf) {
        frame.at(0x16ca0eu);
        state.set(edx, flags.logic(0u, 1), 1);
    } else {
        frame.at(0x16ca0au);
        state.set(edx, 1u, 1);
        frame.at(0x16ca0cu);
    }
    frame.at(0x16ca10u);
    flags.logic(flip & 0xffu, 1);
    frame.store(0x16ca12u, result, 4, 2u);
    store_scalar(0x16ca19u, result + fraction, x[1]);
    state.set(ecx, frame.read(0x16ca1eu, model + 2u, 2), 2);
    frame.store(0x16ca22u, result + material, 2, model & 0xffffu);
    payload = frame.read(0x16ca26u, plane);
    frame.at(0x16ca28u);
    model = result + result_plane;
    frame.at(0x16ca2bu);
    destination = model;
    frame.store(0x16ca2du, destination, 4, payload);
    payload = frame.read(0x16ca2fu, plane + 4u);
    frame.store(0x16ca32u, destination + 4u, 4, payload);
    payload = frame.read(0x16ca35u, plane + 8u);
    frame.store(0x16ca38u, destination + 8u, 4, payload);
    plane = frame.read(0x16ca3bu, plane + 12u);
    frame.store(0x16ca3eu, destination + 12u, 4, plane);

    frame.at(0x16ca41u);
    if (!flags.zf) {
        constexpr std::array<std::array<std::uint32_t, 3>, 4> negate_sites{{
            {0x16ca43u, 0x16ca46u, 0x16ca4au}, {0x16ca4eu, 0x16ca51u, 0x16ca56u},
            {0x16ca5bu, 0x16ca5eu, 0x16ca63u}, {0x16ca68u, 0x16ca6bu, 0x16ca70u},
        }};
        for (unsigned i = 0; i < negate_sites.size(); ++i) {
            const auto [copy, subtract, store] = negate_sites[i];
            frame.at(copy);
            x[0] = x[3];
            x[0] = ordered_difference_ss(x[0], scalar(subtract, model + i * 4u));
            store_scalar(store, model + i * 4u, x[0]);
        }
    }
    payload = frame.read(0x16ca75u, stack + 0x458u);
    frame.at(0x16ca7cu);
    plane = flags.logic(0xffffffffu, 4);
    frame.store(0x16ca7fu, result + 0x38u, 4, index);
    frame.store(0x16ca82u, result + 0x3cu, 4, plane);
    frame.store(0x16ca85u, result + 0x40u, 4, plane);
    frame.store(0x16ca88u, stack + 0x13u, 1, 1u);
    frame.at(0x16ca8du);
    return true;
}
} // namespace halo2::native_tu15_observed_collision_ray_cluster_hit
