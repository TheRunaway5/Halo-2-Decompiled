#pragma once

#include "physics/vehicles/native_tu15_vehicle_wheel_response_20e6c3.hpp"

namespace halo2::native_vehicle_slip_impulse_20f2d7_detail {
using namespace native_vehicle_wheel_stage_detail;

inline constexpr std::uint32_t projected_normal = 0x20aafcu;
inline constexpr std::uint32_t sites[]{
    0x20a9d7u, 0x20a9dbu, 0x20a9ddu, 0x20a9e3u, 0x20a9e6u, 0x20a9e9u, 0x20a9edu,
    0x20a9efu, 0x20a9f3u, 0x20a9f7u, 0x20a9fbu, 0x20a9ffu, 0x20aa03u, 0x20aa07u,
    0x20aa0bu, 0x20aa0du, 0x20aa11u, 0x20aa15u, 0x20aa17u, 0x20aa19u, 0x20aa1du,
    0x20aa1fu, 0x20aa25u, 0x20aa27u, 0x20aa29u, 0x20aa2bu, 0x20aa31u, 0x20aa34u,
    0x20aa3au, 0x20aa3du, 0x20aa43u, 0x20aa49u, 0x20aa4cu, 0x20aa4eu, 0x20aa54u,
    0x20aa5au, 0x20aa60u, 0x20aa65u, 0x20aa6bu, 0x20aa6fu, 0x20aa77u, 0x20aa7bu,
    0x20aa7eu, 0x20aa82u, 0x20aa85u, 0x20aa89u, 0x20aa8du, 0x20aa93u, 0x20aa99u,
    0x20aa9fu, 0x20aaa6u,
};

template<bool Pop, std::uint32_t Site, std::uint32_t Offset>
void store_length_reference(MotionState &state) {
    spill_x87_float<Pop>(state,[&](auto bits) {
        w(state.memory,state.observe,Site,state.gp[4]+Offset,4,bits);
    });
}

inline void absolute_axis_length(MotionState &state) {
    state.fp.st(0)=std::fabs(state.fp.st(0));
    state.fp.status &= ~0x200u;
}

#if (defined(__i386__) || defined(__x86_64__)) && !defined(_MSC_VER)
using native_tu15_leaves::ordered_difference_ss;
using native_tu15_leaves::ordered_mul_ss;
using native_vehicle_wheel_response_20e6c3_detail::ordered_divide_ss;

inline void prepare_impulse_axis(MotionState &state,Provider &io) {
    auto &g = state.gp;
    auto &fp = state.fp;
    const auto &stack = g[4];
    fp.push(ext(f(io.word(0x20a9d7u,stack+0x40u))));
    g[1] = io.word(0x20a9dbu,g[0]);
    fp.st(0) = mul(fp.st(0),ext(f(io.word(0x20a9ddu,0x46a194u))));
    g[2] = io.word(0x20a9e3u,g[0]+4u);
    g[0] = io.word(0x20a9e6u,g[0]+8u);
    io.store_word(0x20a9e9u,stack+0x74u,g[0]);
    io.at(0x20a9edu);
    fp.st(0) = root(fp.st(0));
    io.store_word(0x20a9efu,stack+0x70u,g[2]);
    io.store_word(0x20a9f3u,stack+0x6cu,g[1]);
    io.at(0x20a9f7u);
    spill_x87_float<true>(state,[&](auto bits) { io.store_word(0x20a9f7u,stack+0x28u,bits); });

    const auto load = [&](std::uint32_t pc,std::uint32_t offset) {
        return ext(f(io.word(pc,stack+offset)));
    };
    fp.push(load(0x20a9fbu,0x74u));
    fp.st(0) = mul(fp.st(0),load(0x20a9ffu,0x74u));
    struct Axis { std::uint32_t offset, load, square, accumulate; };
    constexpr Axis axes[]{
        {0x70u,0x20aa03u,0x20aa07u,0x20aa0bu},
        {0x6cu,0x20aa0du,0x20aa11u,0x20aa15u},
    };
    for (const auto &axis : axes) {
        fp.push(load(axis.load,axis.offset));
        fp.st(0) = mul(fp.st(0),load(axis.square,axis.offset));
        io.at(axis.accumulate);
        fp.st(1) = add(fp.st(1),fp.st(0));
        fp.pop();
    }
    io.at(0x20aa17u);
    fp.st(0) = root(fp.st(0));
    io.at(0x20aa19u);
    spill_x87_float<false>(state,[&](auto bits) { io.store_word(0x20aa19u,stack+0x14u,bits); });
    io.at(0x20aa1du);
    absolute_axis_length(state);
    fp.push(ext(f(io.word(0x20aa1fu,0x46a0ecu))));
    io.at(0x20aa25u);
    state.compare_and_pop(fp.st(1));
    io.at(0x20aa27u);
    fp.status &= ~0x200u;
    fp.pop();
}

inline void choose_impulse_axis(MotionState &state,Provider &io) {
    auto &x = state.xmm;
    const auto &stack = state.gp[4];
    io.at(0x20aa29u);
    if (!state.flags.cf && !state.flags.zf) {
        x[5] = io.scalar(0x20aa4eu,stack+0x74u);
        x[2] = io.scalar(0x20aa54u,stack+0x70u);
        x[3] = io.scalar(0x20aa5au,stack+0x6cu);
        return;
    }
    x[1] = ordered_divide_ss(x[1],io.scalar(0x20aa2bu,stack+0x14u));
    io.at(0x20aa31u);
    x[3] = x[1];
    x[3] = ordered_mul_ss(x[3],io.scalar(0x20aa34u,stack+0x6cu));
    io.at(0x20aa3au);
    x[2] = x[1];
    x[1] = ordered_mul_ss(x[1],io.scalar(0x20aa3du,stack+0x74u));
    x[2] = ordered_mul_ss(x[2],io.scalar(0x20aa43u,stack+0x70u));
    io.at(0x20aa49u);
    x[5] = x[1];
    io.at(0x20aa4cu);
}

inline void apply_impulse(MotionState &state,Provider &io) {
    auto &x = state.xmm;
    const auto &stack = state.gp[4];
    const auto &wheel = state.gp[7];
    x[1] = io.scalar(0x20aa60u,state.gp[6]+8u);
    x[1] = ordered_mul_ss(x[1],io.scalar(0x20aa65u,stack+0x28u));
    io.at(0x20aa6bu);
    x[1] = ordered_mul_ss(x[1],x[4]);
    x[1] = ordered_mul_ss(x[1],io.scalar(0x20aa6fu,wheel+0x88u));
    io.at(0x20aa77u);
    x[0] = ordered_difference_ss(x[0],x[1]);
    io.at(0x20aa7bu);
    x[1] = x[0];
    io.at(0x20aa7eu);
    x[1] = ordered_mul_ss(x[1],x[3]);
    io.at(0x20aa82u);
    x[3] = x[0];
    io.at(0x20aa85u);
    x[3] = ordered_mul_ss(x[3],x[2]);
    io.at(0x20aa89u);
    x[0] = ordered_mul_ss(x[0],x[5]);
    io.store(0x20aa8du,stack+0x54u,x[1]);
    io.store(0x20aa93u,stack+0x58u,x[3]);
    io.store(0x20aa99u,stack+0x5cu,x[0]);
    io.store_word(0x20aa9fu,wheel+0x81u,1u,1);
    io.at(0x20aaa6u);
}
#endif

inline std::uint32_t bridge(MotionState &state) {
#if (defined(__i386__) || defined(__x86_64__)) && !defined(_MSC_VER)
    static const bool reference = [] {
        const auto *value = std::getenv("HALO2_REFERENCE_VEHICLE_SLIP_IMPULSE_20F2D7");
        return value && *value;
    }();
    if (!reference) return run_stage(state,sites,projected_normal,[](MotionState &live,Provider &io) {
        prepare_impulse_axis(live,io);
        choose_impulse_axis(live,io);
        apply_impulse(live,io);
    });
#else
    (void)state;
#endif
    return 0;
}

} // namespace halo2::native_vehicle_slip_impulse_20f2d7_detail
