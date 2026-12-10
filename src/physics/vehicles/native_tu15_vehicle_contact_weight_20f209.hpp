#pragma once

#include "physics/vehicles/native_tu15_vehicle_contact_surface_20f187.hpp"
#include "physics/vehicles/native_tu15_vehicle_wheel_response_20e6c3.hpp"

namespace halo2::native_vehicle_contact_weight_20f209_detail {
using namespace native_vehicle_wheel_stage_detail;
using native_vehicle_contact_surface_20f187_detail::with_contact;
using native_vehicle_contact_surface_20f187_detail::without_contact;

inline constexpr std::uint32_t high_slip = 0x20a9d7u;
inline constexpr std::uint32_t regular_slip = 0x20aaa8u;
inline constexpr std::uint32_t sites[]{
    0x20a909u, 0x20a910u, 0x20a917u, 0x20a91eu, 0x20a925u, 0x20a92cu, 0x20a92eu,
    0x20a935u, 0x20a93cu, 0x20a93eu, 0x20a940u, 0x20a944u, 0x20a94au, 0x20a94cu,
    0x20a952u, 0x20a956u, 0x20a95bu, 0x20a960u, 0x20a965u, 0x20a96du, 0x20a971u,
    0x20a974u, 0x20a977u, 0x20a979u, 0x20a97cu, 0x20a97eu, 0x20a983u, 0x20a988u,
    0x20a990u, 0x20a995u, 0x20a999u, 0x20a99cu, 0x20a99eu, 0x20a9a1u, 0x20a9a3u,
    0x20a9a8u, 0x20a9adu, 0x20a9b5u, 0x20a9bau, 0x20a9beu, 0x20a9c1u, 0x20a9c4u,
    0x20a9c8u, 0x20a9d1u,
};

#if (defined(__i386__) || defined(__x86_64__)) && !defined(_MSC_VER)
using native_tu15_leaves::ordered_difference_ss;
using native_vehicle_wheel_response_20e6c3_detail::ordered_divide_ss;

inline void choose_slip_vector(MotionState &state, Provider &io, std::uint32_t entry) {
    const auto &stack = state.gp[4];
    auto &fp = state.fp;
    auto &x = state.xmm;
    if (entry==without_contact) {
        x[3] = io.scalar(0x20a94cu, stack+0x28u);
        io.at(0x20a952u);
        state.gp[0] = stack+0x60u;
        return;
    }

    const auto load = [&](std::uint32_t pc, std::uint32_t offset) {
        return ext(f(io.word(pc, stack+offset)));
    };
    fp.push(load(0x20a909u,0x8cu));
    io.at(0x20a910u);
    state.gp[0] = stack+0x84u;
    fp.st(0) = mul(fp.st(0),load(0x20a917u,0x8cu));
    struct Axis { std::uint32_t offset, load, square, accumulate; };
    constexpr Axis axes[]{
        {0x88u,0x20a91eu,0x20a925u,0x20a92cu},
        {0x84u,0x20a92eu,0x20a935u,0x20a93cu},
    };
    for (const auto &axis : axes) {
        fp.push(load(axis.load,axis.offset));
        fp.st(0) = mul(fp.st(0),load(axis.square,axis.offset));
        io.at(axis.accumulate);
        fp.st(1) = add(fp.st(1),fp.st(0));
        fp.pop();
    }
    io.at(0x20a93eu);
    fp.st(0) = root(fp.st(0));
    io.at(0x20a940u);
    spill_x87_float<true>(state,[&](auto bits) { io.store_word(0x20a940u,stack+0x28u,bits); });
    x[3] = io.scalar(0x20a944u,stack+0x28u);
    io.at(0x20a94au);
}

template<std::uint32_t First, std::uint32_t Second, std::uint32_t Numerator,
         std::uint32_t Denominator, std::uint32_t Divide>
void reload_weight(MotionState &state, Provider &io) {
    auto &x = state.xmm;
    const auto &material = state.gp[1];
    const auto &wheel = state.gp[7];
    x[2] = io.scalar(First,material+0x14u);
    x[4] = io.scalar(Second,material+0x14u);
    x[2] = ordered_difference_ss(x[2],io.scalar(Numerator,wheel+0xa8u));
    x[4] = ordered_difference_ss(x[4],io.scalar(Denominator,material+0x18u));
    io.at(Divide);
    x[2] = ordered_divide_ss(x[2],x[4]);
}

inline void clamp_weight(MotionState &state, Provider &io) {
    auto &x = state.xmm;
    auto &flags = state.flags;
    const auto &material = state.gp[1];
    const auto &wheel = state.gp[7];
    x[2] = io.scalar(0x20a956u,material+0x14u);
    x[0] = io.scalar(0x20a95bu,material+0x14u);
    x[0] = ordered_difference_ss(x[0],io.scalar(0x20a960u,material+0x18u));
    x[2] = ordered_difference_ss(x[2],io.scalar(0x20a965u,wheel+0xa8u));
    io.at(0x20a96du);
    x[2] = ordered_divide_ss(x[2],x[0]);
    io.at(0x20a971u);
    x[0] = _mm_setzero_ps();
    io.at(0x20a974u);
    flags.scalar_compare(x[0],x[2],false);
    io.at(0x20a977u);
    if (!flags.cf && !flags.zf) {
        io.at(0x20a979u);
        x[2] = x[0];
        io.at(0x20a97cu);
        return;
    }
    reload_weight<0x20a97eu,0x20a983u,0x20a988u,0x20a990u,0x20a995u>(state,io);
    io.at(0x20a999u);
    flags.scalar_compare(x[2],x[1],false);
    io.at(0x20a99cu);
    if (!flags.cf && !flags.zf) {
        io.at(0x20a99eu);
        x[2] = x[1];
        io.at(0x20a9a1u);
        return;
    }
    reload_weight<0x20a9a3u,0x20a9a8u,0x20a9adu,0x20a9b5u,0x20a9bau>(state,io);
}
#endif

inline std::uint32_t bridge(MotionState &state,std::uint32_t entry) {
#if (defined(__i386__) || defined(__x86_64__)) && !defined(_MSC_VER)
    static const bool reference = [] {
        const auto *value = std::getenv("HALO2_REFERENCE_VEHICLE_CONTACT_WEIGHT_20F209");
        return value && *value;
    }();
    if (!reference) return run_stage_with_exit(state,sites,[&](MotionState &live,Provider &io) {
        choose_slip_vector(live,io,entry);
        clamp_weight(live,io);
        auto &x = live.xmm;
        io.at(0x20a9beu);
        live.flags.scalar_compare(x[3],x[5],false);
        io.at(0x20a9c1u);
        x[4] = x[1];
        io.at(0x20a9c4u);
        x[4] = ordered_difference_ss(x[4],x[2]);
        io.store(0x20a9c8u,live.gp[4]+0x98u,x[4]);
        io.at(0x20a9d1u);
        return live.flags.cf||live.flags.zf ? regular_slip : high_slip;
    });
#else
    (void)state;
    (void)entry;
#endif
    return 0;
}

} // namespace halo2::native_vehicle_contact_weight_20f209_detail
