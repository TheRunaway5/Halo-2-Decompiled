#pragma once

#include "physics/runtime/native_tu15_two_bone_solve.hpp"
#include "physics/vehicles/native_tu15_vehicle_wheel_stage.hpp"

namespace halo2::native_vehicle_alternate_tangent_20f09a_detail {
using namespace native_vehicle_wheel_stage_detail;

inline constexpr std::uint32_t continuation = 0x20a887u;
inline constexpr std::uint32_t positive_scale = 0x46a0d0u;
inline constexpr std::uint32_t negative_scale = 0x46a0dcu;
inline constexpr std::uint32_t zero = 0x46a0e8u;
inline constexpr std::uint32_t sites[]{
    0x20a79au, 0x20a79du, 0x20a7a6u, 0x20a7a9u, 0x20a7adu, 0x20a7b1u, 0x20a7b4u,
    0x20a7b8u, 0x20a7bcu, 0x20a7bfu, 0x20a7c3u, 0x20a7ccu, 0x20a7cfu, 0x20a7d3u,
    0x20a7d7u, 0x20a7dbu, 0x20a7e4u, 0x20a7e8u, 0x20a7ecu, 0x20a7f5u, 0x20a7feu,
    0x20a804u, 0x20a808u, 0x20a80cu, 0x20a810u, 0x20a814u, 0x20a81bu, 0x20a823u,
    0x20a829u, 0x20a82fu, 0x20a835u, 0x20a837u, 0x20a83du, 0x20a83fu, 0x20a847u,
    0x20a84du, 0x20a854u, 0x20a85bu, 0x20a862u, 0x20a869u, 0x20a86bu, 0x20a872u,
    0x20a879u, 0x20a87bu, 0x20a87du, 0x20a881u,
};

inline bool uses_tu15_x87(const MotionState &state) {
#if (defined(__i386__) || defined(__x86_64__)) && !defined(_MSC_VER)
    return state.image == SourcePhysicsContactImage::TitleUpdate15;
#else
    (void)state;
    return false;
#endif
}

inline void load_component(MotionState &state, std::uint32_t bits) {
#if (defined(__i386__) || defined(__x86_64__)) && !defined(_MSC_VER)
    if (uses_tu15_x87(state)) {
        state.fp.push(native_live_support::x87::load_single(bits));
        return;
    }
#endif
    state.fp.push(ext(f(bits)));
}

inline void multiply_component(MotionState &state, std::uint32_t bits) {
    auto &top = state.fp.st(0);
#if (defined(__i386__) || defined(__x86_64__)) && !defined(_MSC_VER)
    if (uses_tu15_x87(state)) {
        long double value;
        std::uint16_t status;
        asm volatile("fldt %2\n\tfmuls %3\n\tfnstsw %1\n\tfstpt %0"
            : "=m"(value), "=m"(status) : "m"(top), "m"(bits) : "st");
        top = value;
        state.fp.status = std::uint16_t((state.fp.status & ~0x200u) | (status & 0x200u));
        return;
    }
#endif
    top = mul(top, ext(f(bits)));
}

inline void add_component(MotionState &state) {
    auto &fp = state.fp;
    const auto &right = fp.st(0);
    auto &left = fp.st(1);
#if (defined(__i386__) || defined(__x86_64__)) && !defined(_MSC_VER)
    if (uses_tu15_x87(state)) {
        long double value;
        std::uint16_t status;
        asm volatile("fldt %2\n\tfldt %3\n\tfaddp %%st,%%st(1)\n\tfnstsw %1\n\tfstpt %0"
            : "=m"(value), "=m"(status) : "m"(left), "m"(right) : "st", "st(1)");
        left = value;
        fp.status = std::uint16_t((fp.status & ~0x200u) | (status & 0x200u));
    } else
#endif
    {
        left = add(left, right);
    }
    fp.pop();
}

inline void root_length(MotionState &state) {
    if (uses_tu15_x87(state)) native_two_bone_solve::x87::square_root(state);
    else state.fp.st(0) = root(state.fp.st(0));
}

inline void publish_length(MotionState &state) {
    constexpr auto site = 0x20a881u;
    const auto address = state.gp[7] + 0x8cu;
    if (uses_tu15_x87(state)) native_two_bone_solve::x87::store_pop(state, site, address);
    else {
        w(state.memory, state.observe, site, address, 4, u(spill(state.fp.st(0))));
        state.fp.pop();
    }
}

inline __m128 multiply_reference(MotionState &state, __m128 left, __m128 right) {
    return uses_tu15_x87(state) ? native_tu15_leaves::ordered_mul_ss(left, right) : _mm_mul_ss(left, right);
}

inline __m128 add_reference(MotionState &state, __m128 left, __m128 right) {
    return uses_tu15_x87(state) ? native_world_leaves_detail::ordered_add_ss(left, right) : _mm_add_ss(left, right);
}

inline __m128 subtract_reference(MotionState &state, __m128 left, __m128 right) {
    return uses_tu15_x87(state) ? native_tu15_leaves::ordered_difference_ss(left, right) : _mm_sub_ss(left, right);
}

#if (defined(__i386__) || defined(__x86_64__)) && !defined(_MSC_VER)
inline void project_tangent(MotionState &state, Provider &io) {
    using native_tu15_leaves::ordered_difference_ss;
    using native_tu15_leaves::ordered_mul_ss;
    using native_world_leaves_detail::ordered_add_ss;
    auto &x = state.xmm;
    const auto &stack = state.gp[4];

    io.at(0x20a79au);
    x[0] = x[5];
    x[0] = ordered_mul_ss(x[0], io.scalar(0x20a79du, stack + 0x80u));
    io.at(0x20a7a6u);
    x[1] = x[4];
    io.at(0x20a7a9u);
    x[1] = ordered_mul_ss(x[1], x[7]);
    io.at(0x20a7adu);
    x[0] = ordered_add_ss(x[0], x[1]);
    io.at(0x20a7b1u);
    x[1] = x[3];
    io.at(0x20a7b4u);
    x[1] = ordered_mul_ss(x[1], x[6]);
    io.at(0x20a7b8u);
    x[0] = ordered_add_ss(x[0], x[1]);
    io.at(0x20a7bcu);
    x[2] = x[0];
    io.at(0x20a7bfu);
    x[2] = ordered_mul_ss(x[2], x[7]);
    x[7] = io.scalar(0x20a7c3u, stack + 0x80u);
    io.at(0x20a7ccu);
    x[1] = x[6];
    io.at(0x20a7cfu);
    x[1] = ordered_mul_ss(x[1], x[0]);
    io.at(0x20a7d3u);
    x[0] = ordered_mul_ss(x[0], x[7]);
    io.at(0x20a7d7u);
    x[5] = ordered_difference_ss(x[5], x[0]);
    io.store(0x20a7dbu, stack + 0xa4u, x[0]);
    io.at(0x20a7e4u);
    x[3] = ordered_difference_ss(x[3], x[1]);
    io.at(0x20a7e8u);
    x[4] = ordered_difference_ss(x[4], x[2]);
    io.store(0x20a7ecu, stack + 0x9cu, x[1]);
    io.store(0x20a7f5u, stack + 0xa0u, x[2]);
    x[2] = ordered_mul_ss(x[2], io.scalar(0x20a7feu, stack + 0x7cu));
    io.at(0x20a804u);
    x[0] = ordered_mul_ss(x[0], x[7]);
    io.at(0x20a808u);
    x[1] = ordered_mul_ss(x[1], x[6]);
    io.at(0x20a80cu);
    x[0] = ordered_add_ss(x[0], x[2]);
    io.at(0x20a810u);
    x[0] = ordered_add_ss(x[0], x[1]);
    state.flags.scalar_compare(x[0], io.scalar(0x20a814u, zero), false);
    x[1] = io.scalar(0x20a81bu, positive_scale);
    io.store(0x20a823u, stack + 0x60u, x[3]);
    io.store(0x20a829u, stack + 0x64u, x[4]);
    io.store(0x20a82fu, stack + 0x68u, x[5]);
    io.at(0x20a835u);
    if (state.flags.cf || state.flags.zf) {
        x[0] = io.scalar(0x20a83fu, negative_scale);
        io.store(0x20a847u, stack + 0x38u, x[0]);
    } else {
        io.store(0x20a837u, stack + 0x38u, x[1]);
        io.at(0x20a83du);
    }
}

inline void project_length(MotionState &state, Provider &io) {
    const auto &stack = state.gp[4];
    struct Component { std::uint32_t offset, load, multiply, sum; };
    constexpr Component components[]{
        {0xa4u, 0x20a84du, 0x20a854u, 0},
        {0xa0u, 0x20a85bu, 0x20a862u, 0x20a869u},
        {0x9cu, 0x20a86bu, 0x20a872u, 0x20a879u},
    };
    for (const auto &component : components) {
        load_component(state, io.word(component.load, stack + component.offset));
        multiply_component(state, io.word(component.multiply, stack + component.offset));
        if (component.sum) {
            io.at(component.sum);
            add_component(state);
        }
    }
    io.at(0x20a87bu);
    root_length(state);
    multiply_component(state, io.word(0x20a87du, stack + 0x38u));
    io.at(0x20a881u);
    publish_length(state);
}
#endif

inline std::uint32_t bridge(MotionState &state) {
#if (defined(__i386__) || defined(__x86_64__)) && !defined(_MSC_VER)
    static const bool reference = [] {
        const auto *value = std::getenv("HALO2_REFERENCE_VEHICLE_ALTERNATE_TANGENT_20F09A");
        return value && *value;
    }();
    if (!reference && state.fp.count <= 6u)
        return run_stage(state, sites, continuation, [](MotionState &live, Provider &io) {
            project_tangent(live, io);
            project_length(live, io);
        });
#else
    (void)state;
#endif
    return 0;
}

} // namespace halo2::native_vehicle_alternate_tangent_20f09a_detail
