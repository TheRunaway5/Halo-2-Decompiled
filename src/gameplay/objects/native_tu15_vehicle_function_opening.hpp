#pragma once

#include "halo2/source_effect_compiled_symbols_tu15.hpp"
#include "physics/runtime/native_tu15_census_admission.hpp"
#include "physics/runtime/physics_world_runtime_internal.hpp"

#include <cstdlib>

namespace halo2::native_vehicle_function_opening {

inline constexpr std::uint32_t entry = 0xf9270u;
inline constexpr std::uint32_t last_site = 0xf9300u;

enum Register : unsigned { eax, ecx, edx, ebx, esp, ebp, esi, edi };

template<class State>
struct Frame {
    State &state;
    bool report;
    decltype(State::gp) &gp = state.gp;

    void before(std::uint32_t site) const {
        if (report && (state.services.instruction || state.instruction_cursor))
            state.instruction_literal(site);
    }

    std::uint32_t read(std::uint32_t address) const {
        return physics_step_detail::r(state.memory, address);
    }

    void save(std::uint32_t site, Register reg) const {
        before(site);
        state.push(site, gp[reg]);
    }

    void load_vehicle() {
        before(entry);
        gp[edx] = read(gp[esp] + 4u);
        before(0xf9274u);
        gp[ecx] = read(0x4ecbd0u);
        before(0xf927au);
        gp[ecx] = read(gp[ecx] + 0x44u);
        before(0xf927du);
        state.xmm[2] = _mm_setzero_ps();

        before(0xf9280u);
        gp[esp] = state.flags.minus(gp[esp], 0x18u, 4);
        save(0xf9283u, ebx);
        before(0xf9284u);
        gp[eax] = gp[edx];
        before(0xf9286u);
        gp[eax] = state.flags.logic(gp[eax] & 0xffffu, 4);
        save(0xf928bu, ebp);
        before(0xf928cu);
        gp[eax] *= 3u;
        save(0xf928fu, esi);
        before(0xf9290u);
        gp[esi] = read(gp[ecx] + gp[eax] * 4u + 8u);
    }

    void load_definition_and_key() {
        before(0xf9294u);
        gp[ecx] = read(gp[esi]);
        before(0xf9296u);
        gp[eax] = read(0x4f0414u);
        before(0xf929bu);
        gp[ecx] = state.flags.logic(gp[ecx] & 0xffffu, 4);
        save(0xf92a1u, edi);
        before(0xf92a2u);
        gp[edi] = read(gp[esp] + 0x30u);
        before(0xf92a6u);
        gp[ecx] = state.flags.shift(gp[ecx], 4u, 4);
        before(0xf92a9u);
        gp[ebp] = read(gp[eax] + gp[ecx] + 8u);
        before(0xf92adu);
        gp[ebx] = (gp[ebx] & 0xffffff00u) | state.flags.logic(0u, 1);
    }

    void compare(std::uint32_t site, std::uint32_t original_key, bool remap = true) const {
        before(site);
        const auto key = remap
            ? source_object_function_compiled_symbol_tu15(state.memory, site, original_key)
            : original_key;
        state.flags.minus(gp[edi], key, 4);
    }

    bool greater(std::uint32_t site) const {
        before(site);
        return !state.flags.zf && state.flags.sf == state.flags.of;
    }

    bool equal(std::uint32_t site) const {
        before(site);
        return state.flags.zf;
    }

    std::uint32_t select_branch() {
        compare(0xf92afu, 0xe00057cu);
        before(0xf92b5u);
        state.xmm[1] = state.xmm[2];
        if (greater(0xf92b8u)) return 0xf9948u;
        if (equal(0xf92beu)) return 0xf98e0u;

        compare(0xf92c4u, 0xb000587u);
        if (greater(0xf92cau)) return 0xf94b7u;
        if (equal(0xf92d0u)) return 0xf9484u;

        compare(0xf92d6u, 0x900000eu, false);
        if (greater(0xf92dcu)) return 0xf93b6u;
        if (equal(0xf92e2u)) return 0xf939fu;

        compare(0xf92e8u, 0x5000596u);
        if (greater(0xf92eeu)) return 0xf9361u;
        if (equal(0xf92f0u)) return 0xf9354u;

        compare(0xf92f2u, 0x4000580u);
        if (equal(0xf92f8u)) return 0xf932au;
        compare(0xf92fau, 0x5000581u);
        return equal(last_site) ? 0xf9306u : 0xf9d89u;
    }
};

template<class State>
std::uint32_t run(State &state) {
    static const bool reference = [] {
        const auto *value = std::getenv("HALO2_REFERENCE_VEHICLE_FUNCTION_OPENING");
        return value && *value;
    }();
    if (reference || state.image != SourcePhysicsContactImage::TitleUpdate15)
        return 0;

    const bool report = !native_census_detail::uncursored(state, entry, last_site)
        || native_census_detail::count_native_reports();
    Frame<State> frame{state, report};
    frame.load_vehicle();
    frame.load_definition_and_key();
    return frame.select_branch();
}

} // namespace halo2::native_vehicle_function_opening
