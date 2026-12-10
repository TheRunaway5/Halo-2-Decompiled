#pragma once

#include "physics/vehicles/native_tu15_vehicle_wheel_stage.hpp"

namespace halo2::native_vehicle_contact_surface_20f187_detail {
using namespace native_vehicle_wheel_stage_detail;

inline constexpr std::uint32_t with_contact = 0x20a909u;
inline constexpr std::uint32_t without_contact = 0x20a94cu;
inline constexpr std::uint32_t sites[]{
    0x20a887u, 0x20a88bu, 0x20a891u, 0x20a893u, 0x20a897u, 0x20a89bu, 0x20a89fu,
    0x20a8a1u, 0x20a8a5u, 0x20a8a9u, 0x20a8abu, 0x20a8adu, 0x20a8b1u, 0x20a8b7u,
    0x20a8b9u, 0x20a8bfu, 0x20a8c1u, 0x20a8c3u, 0x20a8c5u, 0x20a8c7u, 0x20a8c9u,
    0x20a8cbu, 0x20a8cdu, 0x20a8d2u, 0x20a8d4u, 0x20a8d9u, 0x20a8dbu, 0x20a8e1u,
    0x20a8e3u, 0x20a8e8u, 0x20a8eau, 0x20a8efu, 0x20a8f1u, 0x20a8f3u, 0x20a8f8u,
    0x20a8fau, 0x20a8ffu, 0x20a901u, 0x20a907u,
};

template<bool Pop, std::uint32_t Site, unsigned Base, std::uint32_t Offset>
void store_length_reference(MotionState &state) {
    spill_x87_float<Pop>(state, [&](std::uint32_t bits) {
        w(state.memory, state.observe, Site, state.gp[Base] + Offset, 4, bits);
    });
}

#if (defined(__i386__) || defined(__x86_64__)) && !defined(_MSC_VER)
inline void publish_slip_speed(MotionState &state, Provider &io) {
    auto &fp = state.fp;
    const auto &stack = state.gp[4];
    const auto &wheel = state.gp[7];
    const auto load = [&](std::uint32_t pc, std::uint32_t offset) {
        return ext(f(io.word(pc, stack + offset)));
    };
    fp.push(load(0x20a887u, 0x68u));
    state.set(0, io.word(0x20a88bu, wheel + 0x82u, 1), 1, 0);
    io.at(0x20a891u);
    state.flags.logic(state.gp[0] & 0xffu, 1);
    fp.st(0) = mul(fp.st(0), load(0x20a893u, 0x68u));

    struct Axis { std::uint32_t offset, load, square, accumulate; };
    constexpr Axis axes[]{
        {0x64u, 0x20a897u, 0x20a89bu, 0x20a89fu},
        {0x60u, 0x20a8a1u, 0x20a8a5u, 0x20a8a9u},
    };
    for (const auto &axis : axes) {
        fp.push(load(axis.load, axis.offset));
        fp.st(0) = mul(fp.st(0), load(axis.square, axis.offset));
        io.at(axis.accumulate);
        fp.st(1) = add(fp.st(1), fp.st(0));
        fp.pop();
    }
    io.at(0x20a8abu);
    fp.st(0) = root(fp.st(0));
    io.at(0x20a8adu);
    spill_x87_float<false>(state, [&](auto bits) { io.store_word(0x20a8adu, stack + 0x28u, bits); });
    io.at(0x20a8b1u);
    spill_x87_float<true>(state, [&](auto bits) { io.store_word(0x20a8b1u, wheel + 0x90u, bits); });
}

inline void combine_contact_flags(MotionState &state, Provider &io) {
    auto &flags = state.flags;
    io.at(0x20a8b7u);
    if (flags.zf) {
        state.set(2, io.word(0x20a8b9u, state.gp[7] + 0x83u, 1), 1, 0);
        io.at(0x20a8bfu);
        flags.logic(state.gp[2] & 0xffu, 1);
        io.at(0x20a8c1u);
        if (flags.zf) {
            io.at(0x20a8c3u);
            state.set(2, flags.logic(0u, 1), 1, 0);
            io.at(0x20a8c5u);
            return;
        }
    }
    io.at(0x20a8c7u);
    state.set(2, 1u, 1, 0);
}

inline std::uint32_t select_surface_coefficients(MotionState &state, Provider &io) {
    auto &g = state.gp;
    auto &x = state.xmm;
    auto &flags = state.flags;
    const auto primary_contact = [&](std::uint32_t test, std::uint32_t branch) {
        io.at(test);
        flags.logic(g[0] & 0xffu, 1);
        io.at(branch);
        return !flags.zf;
    };
    if (primary_contact(0x20a8c9u, 0x20a8cbu)) {
        x[0] = io.scalar(0x20a8cdu, g[6] + 0x1cu);
        io.at(0x20a8d2u);
    } else {
        x[0] = io.scalar(0x20a8d4u, g[1] + 0x10u);
    }

    io.at(0x20a8d9u);
    flags.logic(g[0] & 0xffu, 1);
    io.store(0x20a8dbu, g[4] + 0x40u, x[0]);
    io.at(0x20a8e1u);
    if (!flags.zf) {
        x[5] = io.scalar(0x20a8e3u, g[6] + 0x24u);
        io.at(0x20a8e8u);
    } else {
        x[5] = io.scalar(0x20a8eau, g[6] + 0x18u);
    }

    if (primary_contact(0x20a8efu, 0x20a8f1u)) {
        x[0] = io.scalar(0x20a8f3u, g[6] + 0x20u);
        io.at(0x20a8f8u);
    } else {
        x[0] = io.scalar(0x20a8fau, g[1] + 4u);
    }
    io.at(0x20a8ffu);
    flags.logic(g[2] & 0xffu, 1);
    io.store(0x20a901u, g[4] + 0x3cu, x[0]);
    io.at(0x20a907u);
    return flags.zf ? without_contact : with_contact;
}
#endif

inline std::uint32_t bridge(MotionState &state) {
#if (defined(__i386__) || defined(__x86_64__)) && !defined(_MSC_VER)
    static const bool reference = [] {
        const auto *value = std::getenv("HALO2_REFERENCE_VEHICLE_CONTACT_SURFACE_20F187");
        return value && *value;
    }();
    if (!reference) return run_stage_with_exit(state, sites, [](MotionState &live, Provider &io) {
        publish_slip_speed(live, io);
        combine_contact_flags(live, io);
        return select_surface_coefficients(live, io);
    });
#else
    (void)state;
#endif
    return 0;
}

} // namespace halo2::native_vehicle_contact_surface_20f187_detail
