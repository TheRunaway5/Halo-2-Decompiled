#pragma once

#include "physics/vehicles/native_tu15_vehicle_wheel_stage.hpp"

namespace halo2::native_vehicle_motion_return_20fb5b_detail {
using namespace native_vehicle_wheel_stage_detail;

inline constexpr std::uint32_t returned = 1u;
inline constexpr std::uint32_t sites[]{
    0x20b25bu, 0x20b25fu, 0x20b261u, 0x20b262u, 0x20b263u, 0x20b264u, 0x20b265u,
    0x20b267u, 0x20b26bu, 0x20b26eu, 0x20b270u, 0x20b272u, 0x20b276u, 0x20b27du,
    0x20b27fu, 0x20b281u, 0x20b283u, 0x20b28au, 0x20b28fu, 0x20b293u, 0x20b295u,
    0x20b29au, 0x20b2a0u, 0x20b2a3u, 0x20b2a5u, 0x20b2abu,
};

#if (defined(__i386__) || defined(__x86_64__)) && !defined(_MSC_VER)
inline void restore_callee_registers(MotionState &state, Provider &io) {
    auto &g = state.gp;
    auto &stack = g[4];
    struct Saved { unsigned reg; std::uint32_t site; };
    constexpr Saved saved[]{{7,0x20b261u}, {6,0x20b262u}, {5,0x20b263u}, {3,0x20b264u}};
    for (const auto &slot : saved) {
        g[slot.reg] = io.word(slot.site, stack);
        stack += 4u;
    }
}

inline bool has_support(MotionState &state, Provider &io) {
    auto &g = state.gp;
    auto &flags = state.flags;
    const auto &stack = g[4];
    g[1] = io.word(0x20b267u,stack+0x10u);
    g[0] = io.word(0x20b26bu,g[1]+0x44u);
    io.at(0x20b26eu);
    flags.logic(g[0],4);
    io.at(0x20b270u);
    if (flags.zf) return false;

    g[0] = io.word(0x20b272u,stack+0x24u);
    g[2] = io.word(0x20b276u,stack+0x80u);
    io.at(0x20b27du);
    g[0] = flags.right(g[0],1u,4,true);
    io.at(0x20b27fu);
    flags.minus(g[2],g[0],4);
    io.at(0x20b281u);
    if (flags.zf || flags.sf != flags.of) return false;

    g[2] = io.word(0x20b283u,stack+0x590u);
    state.xmm[0] = io.scalar(0x20b28au,g[2]+0x2cu);
    const auto limit = io.scalar(0x20b28fu,g[1]+0x18u);
    flags.scalar_compare(state.xmm[0],limit,false);
    io.at(0x20b293u);
    return !flags.cf && !flags.zf;
}

inline void release_frame(MotionState &state, Provider &io, bool result) {
    auto &g = state.gp;
    if (result) {
        io.at(0x20b295u);
        g[0] = 1u;
    } else {
        io.at(0x20b2a3u);
        g[0] = state.flags.logic(0u,4);
    }
    io.at(result ? 0x20b29au : 0x20b2a5u);
    g[4] = state.flags.plus(g[4],0x58cu,4);
    (void)io.word(result ? 0x20b2a0u : 0x20b2abu,g[4]);
    g[4] += 16u; // Return address and three stack arguments.
}
#endif

inline std::uint32_t bridge(MotionState &state) {
#if (defined(__i386__) || defined(__x86_64__)) && !defined(_MSC_VER)
    static const bool reference = [] {
        const auto *value = std::getenv("HALO2_REFERENCE_VEHICLE_MOTION_RETURN_20FB5B");
        return value && *value;
    }();
    if (!reference) return run_stage_with_exit(state,sites,[](MotionState &live,Provider &io) {
        live.set(0,io.word(0x20b25bu,live.gp[4]+0x1bu,1),1,0);
        io.at(0x20b25fu);
        live.flags.logic(live.gp[0]&0xffu,1);
        restore_callee_registers(live,io);
        io.at(0x20b265u);
        const bool result = live.flags.zf && has_support(live,io);
        release_frame(live,io,result);
        return returned;
    });
#else
    (void)state;
#endif
    return 0;
}

} // namespace halo2::native_vehicle_motion_return_20fb5b_detail
