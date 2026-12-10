#pragma once

#include "gameplay/weapons/native_tu15_weapon_reload.hpp"

namespace halo2::native_tu15_observed_bsp_segment {
using namespace native_tu15_weapon_reload;

inline constexpr unsigned context_bytes = 0x28u;
inline constexpr std::uint32_t full_fraction = 0x46a0d0u;

template<class State, class Traverse>
void setup(State &state, Traverse traverse) {
    Frame frame{state};
    auto &flags = frame.flags;
    auto &result = frame.gp[eax], &context_value = frame.gp[ecx], &descriptor = frame.gp[edx];
    auto &stack = frame.gp[esp];
    auto &x = state.xmm;
    const auto store_scalar = [&](std::uint32_t pc, std::uint32_t address, unsigned lane) {
        frame.store(pc, address, 4, u(_mm_cvtss_f32(x[lane])));
    };

    frame.at(0x1e68e0u);
    stack = flags.minus(stack, context_bytes, 4);
    frame.at(0x1e68e3u);
    x[2] = _mm_xor_ps(x[2], x[2]);
    frame.at(0x1e68e6u);
    flags.scalar_compare(x[2], x[0], false);
    frame.store(0x1e68e9u, stack, 4, context_value);
    state.set(ecx, frame.read(0x1e68ecu, stack + 0x2cu, 2), 2);
    frame.store(0x1e68f1u, stack + 4u, 4, descriptor);
    descriptor = frame.read(0x1e68f5u, stack + 0x30u);
    frame.store(0x1e68f9u, stack + 8u, 2, context_value & 0xffffu);
    context_value = frame.read(0x1e68feu, stack + 0x34u);
    frame.store(0x1e6902u, stack + 0xcu, 4, descriptor);
    descriptor = frame.read(0x1e6906u, stack + 0x38u);
    frame.store(0x1e690au, stack + 0x10u, 4, context_value);
    frame.store(0x1e690eu, stack + 0x14u, 4, descriptor);
    frame.store(0x1e6912u, stack + 0x18u, 4, result);
    frame.at(0x1e6916u);
    x[1] = x[2];
    frame.at(0x1e6919u);
    if (flags.cf || flags.zf) {
        frame.at(0x1e691bu);
        x[1] = x[0];
    }
    frame.at(0x1e691eu);
    context_value = flags.logic(0u, 4);
    store_scalar(0x1e6920u, result, 1);
    frame.store(0x1e6924u, result + 0x18u, 4, context_value);
    frame.at(0x1e6927u);
    result = flags.logic(0xffffffffu, 4);
    frame.at(0x1e692au);
    flags.scalar_compare(x[2], x[0], false);
    frame.store(0x1e692du, stack + 0x1cu, 4, result);
    frame.store(0x1e6931u, stack + 0x20u, 1, context_value & 0xffu);
    frame.store(0x1e6935u, stack + 0x24u, 4, result);

    frame.at(0x1e6939u);
    constexpr unsigned maximum_slot = 0x2cu;
    if (!flags.cf && !flags.zf) {
        store_scalar(0x1e693bu, stack + maximum_slot, 2);
        frame.at(0x1e6941u);
    } else {
        x[1] = _mm_set_ss(f(frame.read(0x1e6943u, full_fraction)));
        frame.at(0x1e694bu);
        flags.scalar_compare(x[0], x[1], false);
        store_scalar(0x1e694eu, stack + maximum_slot, 1);
        frame.at(0x1e6954u);
        if (flags.cf || flags.zf) store_scalar(0x1e6956u, stack + maximum_slot, 0);
    }
    result = frame.read(0x1e695cu, stack + maximum_slot);
    frame.push(0x1e6960u, result);
    frame.push(0x1e6961u, context_value);
    frame.push(0x1e6962u, context_value);
    frame.at(0x1e6963u);
    context_value = stack + 0xcu;
    frame.push(0x1e6967u, context_value);
    frame.child(0x1e6968u, 0x1e696du, traverse);
    frame.at(0x1e696du);
    stack = flags.plus(stack, context_bytes, 4);
    frame.finish(0x1e6970u, 16u);
}

template<class State>
void map_object_types(State &state) {
    Frame frame{state};
    auto &flags = frame.flags;
    auto &result = frame.gp[eax];
    const auto mask = frame.gp[ecx];

    frame.at(0x16e360u);
    result = mask;
    frame.at(0x16e362u);
    result = flags.logic(result & 0x80000u, 4);
    frame.at(0x16e367u);
    result = flags.logic(result | 0x40000u, 4);
    frame.at(0x16e36cu);
    result = flags.right(result, 18u, 4, false);
    constexpr std::array<std::uint32_t,5> input_bits{0x40000u,0x40000000u,0x100000u,0x400000u,0x200000u};
    constexpr std::array<std::array<std::uint32_t,5>,5> sites{{
        {0x16e36fu,0x16e375u,0x16e377u,0x16e37au,0x16e37cu},
        {0x16e381u,0x16e387u,0x16e389u,0x16e38cu,0x16e38eu},
        {0x16e393u,0x16e399u,0x16e39bu,0x16e39eu,0x16e3a0u},
        {0x16e3a5u,0x16e3abu,0x16e3adu,0x16e3b0u,0x16e3b2u},
        {0x16e3b7u,0x16e3bdu,0x16e3bfu,0x16e3c2u,0x16e3c3u},
    }};
    for (unsigned i = 0; i < input_bits.size(); ++i) {
        const auto [test, branch, set, advance, clear] = sites[i];
        const auto bit = 4u << i;
        frame.at(test);
        flags.logic(mask & input_bits[i], 4);
        frame.at(branch);
        if (flags.zf) {
            frame.at(clear);
            result = flags.logic(result & (0xffffu & ~bit), 4);
            if (i == 4u) frame.finish(0x16e3c8u, 0u);
        } else {
            frame.at(set);
            result = flags.logic(result | bit, 4);
            if (i == 4u) frame.finish(advance, 0u);
            else frame.at(advance);
        }
    }
}

// The live instance query returns immediately for a BSP cluster with no
// instanced collision tree. Pop its source frame on that route and leave the
// populated-tree continuation at the original boundary.
template<class State>
bool has_instanced_collision_tree(State &state) {
    Frame frame{state};
    auto &flags = frame.flags;
    auto &[cluster, bsp, return_byte, saved_register, stack, base, origin, displacement] = frame.gp;
    constexpr std::uint32_t bsp_global = 0x4ecc18u;
    constexpr unsigned clusters_offset = 0xa0u, cluster_stride = 0xb0u;
    constexpr unsigned instance_tree_count = 0xa8u, scratch_bytes = 0x10cu;

    frame.push(0x24dc90u, base);
    frame.at(0x24dc91u);
    base = stack;
    frame.at(0x24dc93u);
    stack = flags.logic(stack & 0xfffffff0u, 4);
    frame.at(0x24dc96u);
    stack = flags.minus(stack, scratch_bytes, 4);
    bsp = frame.read(0x24dc9cu, bsp_global);
    frame.at(0x24dca2u);
    cluster = flags.product(cluster, cluster_stride);
    cluster = flags.plus(cluster, frame.read(0x24dca8u, bsp + clusters_offset), 4);
    frame.push(0x24dcaeu, saved_register);
    frame.at(0x24dcafu);
    saved_register = flags.logic(0u, 4);
    frame.at(0x24dcb1u);
    state.set(edx, flags.logic(0u, 1), 1);
    flags.minus(frame.read(0x24dcb3u, cluster + instance_tree_count), saved_register, 4);
    frame.store(0x24dcb9u, stack + 0x13u, 1, return_byte & 0xffu);
    frame.at(0x24dcbdu);
    if (!flags.zf && flags.sf == flags.of) return true;

    frame.at(0x24deb1u);
    state.set(eax, return_byte & 0xffu, 1);
    frame.pop(0x24deb3u, ebx);
    frame.at(0x24deb4u);
    stack = base;
    frame.pop(0x24deb6u, ebp);
    frame.finish(0x24deb7u, 12u);
    return false;
}

template<class State, class Initialize, class Cast, class Destroy, class Dispose>
void query_instanced_geometry(State &state, Initialize initialize, Cast cast, Destroy destroy, Dispose dispose) {
    Frame frame{state};
    auto &flags = frame.flags;
    auto &[scratch, argument, filter, collector_clear, stack, base, origin, displacement] = frame.gp;
    auto &x = state.xmm;
    // The addresses stay fixed as the shape and cast arguments are pushed.
    const auto address = [area = stack](unsigned offset) { return area + offset; };
    const auto collection = address(0x14u), shape = address(0x6cu), collector = address(0x28u);
    const auto body = address(0x48u), ray = address(0x80u), transform = address(0xb0u);
    const auto scalar = [&](std::uint32_t pc, std::uint32_t location) {
        return _mm_set_ss(f(frame.read(pc, location)));
    };
    const auto store_scalar = [&](std::uint32_t pc, std::uint32_t location, unsigned lane) {
        frame.store(pc, location, 4, u(_mm_cvtss_f32(x[lane])));
    };
    const auto clear_vector = [&](std::uint32_t pc, std::uint32_t location) {
        frame.at(pc);
        physics_step_detail::vw(state.memory, state.observe, pc, location, x[0]);
    };
    const auto set_argument = [&](std::uint32_t pc, std::uint32_t value) {
        frame.at(pc);
        argument = value;
    };

    frame.store(0x24dcc3u, collection + 16u, 4, scratch);
    scratch = frame.read(0x24dcc7u, scratch + 0xacu);
    frame.store(0x24dccdu, collection + 12u, 4, argument);
    frame.push(0x24dcd1u, scratch);
    set_argument(0x24dcd2u, collection);
    frame.push(0x24dcd6u, argument);
    set_argument(0x24dcd7u, shape);
    frame.store(0x24dcdbu, collection + 6u, 2, 1u);
    frame.store(0x24dce2u, collection + 8u, 4, collector_clear);
    frame.store(0x24dce6u, collection, 4, 0x466284u);
    frame.child(0x24dceeu, 0x24dcf3u, initialize);

    auto &scalar_out = x[1], &endpoint_y = x[2], &endpoint_z = x[3], &origin_component = x[4];
    scalar_out = scalar(0x24dcf3u, 0x46a520u);
    argument = frame.read(0x24dcfbu, base + 8u);
    origin_component = scalar(0x24dcfeu, origin);
    endpoint_y = scalar(0x24dd02u, displacement + 4u);
    endpoint_z = scalar(0x24dd07u, displacement + 8u);
    endpoint_y = _mm_add_ss(endpoint_y, scalar(0x24dd0cu, origin + 4u));
    endpoint_z = _mm_add_ss(endpoint_z, scalar(0x24dd11u, origin + 8u));
    frame.at(0x24dd16u);
    x[0] = _mm_setzero_ps();
    frame.at(0x24dd19u);
    scratch = transform;
    frame.store(0x24dd20u, body + 8u, 4, scratch);
    scratch = frame.read(0x24dd24u, base + 16u);
    clear_vector(0x24dd27u, transform);
    store_scalar(0x24dd2fu, transform + 12u, 1);
    clear_vector(0x24dd38u, transform + 16u);
    store_scalar(0x24dd40u, transform + 28u, 1);
    scalar_out = scalar(0x24dd49u, scratch + 4u);
    frame.at(0x24dd4eu);
    filter = shape;
    frame.store(0x24dd52u, body, 4, filter);
    filter = frame.read(0x24dd56u, base + 12u);
    frame.store(0x24dd59u, collector + 28u, 4, scratch);
    store_scalar(0x24dd5du, ray, 4);
    origin_component = scalar(0x24dd66u, origin + 4u);
    frame.store(0x24dd6bu, collector + 8u, 4, argument);
    store_scalar(0x24dd6fu, collector + 4u, 1);
    scalar_out = scalar(0x24dd75u, origin);
    scalar_out = _mm_add_ss(scalar_out, scalar(0x24dd79u, displacement));

    frame.at(0x24dd7du);
    scratch = collector;
    frame.push(0x24dd81u, scratch);
    store_scalar(0x24dd82u, ray + 4u, 4);
    origin_component = scalar(0x24dd8bu, origin + 8u);
    set_argument(0x24dd90u, body);
    frame.store(0x24dd94u, collector + 12u, 4, filter);
    frame.push(0x24dd98u, argument);
    frame.at(0x24dd99u);
    filter = ray;
    store_scalar(0x24dda0u, ray + 8u, 4);
    frame.at(0x24dda9u);
    origin_component = _mm_setzero_ps();
    store_scalar(0x24ddacu, ray + 16u, 1);
    scalar_out = scalar(0x24ddb5u, full_fraction);
    clear_vector(0x24ddbdu, transform + 32u);
    clear_vector(0x24ddc5u, transform + 48u);
    clear_vector(0x24ddcdu, transform + 64u);
    frame.push(0x24ddd5u, filter);
    set_argument(0x24ddd6u, shape);
    constexpr std::array<std::pair<std::uint32_t,unsigned>,7> body_stores{{
        {0x24dde1u,12u}, {0x24dde5u,4u},
        {0x24ddedu,16u}, {0x24ddf1u,24u}, {0x24ddf5u,20u},
        {0x24ddf9u,28u}, {0x24ddfdu,32u}
    }};
    frame.store(0x24dddau, ray + 36u, 4, collector_clear);
    for (const auto &[pc, offset] : body_stores)
        frame.store(pc, body + offset, 4, offset == 4u ? 0xffffffffu : collector_clear);
    frame.store(0x24de01u, collector, 4, 0x4662c0u);
    frame.store(0x24de09u, collector + 16u, 4, origin);
    frame.store(0x24de0du, collector + 20u, 4, displacement);
    frame.store(0x24de11u, collector + 24u, 1, collector_clear & 0xffu);
    frame.store(0x24de15u, collection + 4u, 2, collector_clear & 0xffffu);
    frame.store(0x24de1au, shape + 4u, 2, collector_clear & 0xffffu);
    store_scalar(0x24de1fu, ray + 12u, 4);
    store_scalar(0x24de28u, ray + 20u, 2);
    store_scalar(0x24de31u, ray + 24u, 3);
    store_scalar(0x24de3au, ray + 28u, 4);
    store_scalar(0x24de43u, transform + 32u, 1);
    store_scalar(0x24de4cu, transform + 52u, 1);
    store_scalar(0x24de55u, transform + 72u, 1);
    clear_vector(0x24de5eu, transform + 80u);
    frame.child(0x24de66u, 0x24de6bu, cast);

    flags.minus(frame.read(0x24de6bu, stack + 0x40u, 1), collector_clear & 0xffu, 1);
    frame.at(0x24de6fu);
    if (!flags.zf) frame.store(0x24de71u, stack + 0x13u, 1, 1u);
    set_argument(0x24de76u, stack + 0x6cu);
    frame.store(0x24de7au, stack + 0x28u, 4, 0x45f8b8u);
    frame.child(0x24de82u, 0x24de87u, destroy);

    scratch = frame.read(0x24de87u, stack + 0x18u);
    frame.at(0x24de8bu);
    flags.logic((scratch >> 8u) & 0xffu, 1);
    frame.store(0x24de8du, stack + 0x14u, 4, 0x45eddcu);
    frame.at(0x24de95u);
    if (flags.sf) {
        frame.at(0x24de97u);
        const auto mode_address = stack + 0x19u;
        const auto mode = r(state.memory, mode_address, 1);
        w(state.memory, state.observe, 0x24de97u, mode_address, 1, flags.logic(mode & 0x7fu, 1));
        frame.push(0x24de9cu, collector_clear);
        set_argument(0x24de9du, stack + 0x18u);
        frame.child(0x24dea1u, 0x24dea6u, dispose);
    }
    state.set(eax, frame.read(0x24dea6u, stack + 0x13u, 1), 1);
    frame.pop(0x24deaau, ebx);
    frame.at(0x24deabu);
    stack = base;
    frame.pop(0x24deadu, ebp);
    frame.finish(0x24deaeu, 12u);
}

} // namespace halo2::native_tu15_observed_bsp_segment
