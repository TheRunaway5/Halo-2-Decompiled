#pragma once

#include "gameplay/weapons/native_tu15_weapon_reload.hpp"

#include <cstdlib>

namespace halo2::native_tu15_observed_collision_ray_cluster_plane {
using namespace native_tu15_weapon_reload;
using native_tu15_leaves::ordered_difference_ss;
using native_tu15_leaves::ordered_mul_ss;

enum class Result { skip_model, reject_plane, test_fraction };

inline bool reference_mode() {
    static const bool selected = [] {
        const auto *value = std::getenv("HALO2_REFERENCE_OBSERVED_COLLISION_RAY_CLUSTER_PLANE");
        return value && *value && *value != '0';
    }();
    return selected;
}

template<class State>
Result test(State &state) {
    Frame frame{state};
    auto &flags = frame.flags;
    auto &[plane, model, origin, origin_positive, stack, hit, index, displacement] = frame.gp;
    auto &x = state.xmm;
    constexpr unsigned model_table = 0x68u;
    constexpr unsigned model_stride = 24u;
    constexpr unsigned material = 2u;
    constexpr unsigned normal = 4u;
    const auto scalar = [&](std::uint32_t pc, std::uint32_t address) {
        return _mm_set_ss(f(frame.read(pc, address)));
    };

    frame.at(0x16c908u);
    flags.logic(plane & 0xffu, 1);
    frame.at(0x16c90au);
    if (!flags.sf) return Result::skip_model;

    model = frame.read(0x16c910u, model + model_table);
    frame.at(0x16c913u);
    plane = flags.logic(plane & 0x7fu, 4);
    frame.at(0x16c916u);
    index = plane;
    frame.at(0x16c918u);
    plane = index * (model_stride / 8u);
    flags.minus(frame.read(0x16c91bu, model + plane * 8u + material, 2), 0xffffu, 2);
    frame.at(0x16c921u);
    model += plane * 8u;
    frame.at(0x16c924u);
    if (flags.zf) return Result::skip_model;

    // Preserve the original operand order and the two caller-frame spills.
    origin = frame.read(0x16c92au, stack + 0x45cu);
    x[0] = scalar(0x16c931u, model + normal + 8u);
    x[0] = ordered_mul_ss(x[0], scalar(0x16c936u, origin + 8u));
    x[1] = scalar(0x16c93bu, model + normal + 4u);
    x[1] = ordered_mul_ss(x[1], scalar(0x16c940u, origin + 4u));
    displacement = frame.read(0x16c945u, stack + 0x460u);
    x[2] = scalar(0x16c94cu, model + normal + 4u);
    x[2] = ordered_mul_ss(x[2], scalar(0x16c951u, displacement + 4u));
    frame.at(0x16c956u);
    plane = model + normal;
    frame.at(0x16c959u);
    x[0] = ordered_add_ss(x[0], x[1]);
    x[1] = scalar(0x16c95du, origin);
    x[1] = ordered_mul_ss(x[1], scalar(0x16c961u, plane));
    frame.at(0x16c965u);
    x[0] = ordered_add_ss(x[0], x[1]);
    x[1] = scalar(0x16c969u, plane + 8u);
    x[1] = ordered_mul_ss(x[1], scalar(0x16c96eu, displacement + 8u));
    x[0] = ordered_difference_ss(x[0], scalar(0x16c973u, plane + 12u));
    frame.at(0x16c978u);
    flags.scalar_compare(x[0], x[3], false);
    frame.at(0x16c97bu);
    x[1] = ordered_add_ss(x[1], x[2]);
    x[2] = scalar(0x16c97fu, displacement);
    x[2] = ordered_mul_ss(x[2], scalar(0x16c983u, plane));
    frame.at(0x16c987u);
    x[1] = ordered_add_ss(x[1], x[2]);
    frame.store(0x16c98bu, stack + 0x30u, 4, u(_mm_cvtss_f32(x[0])));
    frame.store(0x16c991u, stack + 0x34u, 4, u(_mm_cvtss_f32(x[1])));

    frame.at(0x16c997u);
    if (flags.cf || flags.zf) {
        frame.at(0x16c9a0u);
        origin_positive = flags.logic(0u, 4);
    } else {
        frame.at(0x16c999u);
        origin_positive = 1u;
        frame.at(0x16c99eu);
    }
    frame.at(0x16c9a2u);
    flags.scalar_compare(x[1], x[3], false);
    frame.at(0x16c9a5u);
    if (flags.cf || flags.zf) {
        frame.at(0x16c9aeu);
        origin = flags.logic(0u, 4);
    } else {
        frame.at(0x16c9a7u);
        origin = 1u;
        frame.at(0x16c9acu);
    }
    frame.at(0x16c9b0u);
    flags.minus(origin_positive, origin, 4);
    frame.at(0x16c9b2u);
    return flags.zf ? Result::reject_plane : Result::test_fraction;
}
} // namespace halo2::native_tu15_observed_collision_ray_cluster_plane
