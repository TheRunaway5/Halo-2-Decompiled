#pragma once

#include "gameplay/weapons/native_tu15_projectile_abi.hpp"
#include "physics/runtime/native_tu15_two_bone_solve.hpp"
#include "physics/runtime/physics_world_runtime_internal.hpp"

namespace halo2::native_projectile_birth {

namespace detail {
using physics_world_runtime_detail::WorldState;
using namespace physics_step_detail;
using namespace native_world_leaves_detail;

class Frame {
    WorldState &state;
    decltype(WorldState::gp) &gp = state.gp;
    decltype(WorldState::flags) &flags = state.flags;
    decltype(WorldState::xmm) &xmm = state.xmm;

    std::uint32_t stack(unsigned offset) const { return gp[esp] + offset; }
    void at(std::uint32_t pc) { state.instruction_literal(pc); }
    std::uint32_t read(std::uint32_t pc, std::uint32_t address, unsigned width = 4) {
        at(pc);
        return r(state.memory, address, width);
    }
    __m128 scalar(std::uint32_t pc, std::uint32_t address) { return _mm_set_ss(f(read(pc, address))); }
    void write(std::uint32_t pc, std::uint32_t address, unsigned width, std::uint32_t value) {
        at(pc);
        w(state.memory, state.observe, pc, address, width, value);
    }

public:
    explicit Frame(WorldState &state) : state(state) {}

    // Publish the returned object, its initial damage scale and its firing
    // context before the enclosing owner publishes the first movement tick.
    bool initialize() {
        at(0x10a2c9u); gp[edi] = gp[eax];
        at(0x10a2cbu); flags.minus(gp[edi], 0xffffffffu, 4);
        write(0x10a2ceu, stack(0x5cu), 4, gp[edi]);
        at(0x10a2d2u);
        if (flags.zf) return false;

        gp[ecx] = read(0x10a2d8u, 0x4ecbd0u);
        gp[edx] = read(0x10a2deu, gp[ecx] + 0x44u);
        xmm[1] = scalar(0x10a2e1u, gp[ebp] + 0x64u);
        xmm[0] = scalar(0x10a2e6u, stack(0x58u));
        xmm[2] = scalar(0x10a2ecu, 0x46a0d0u);
        at(0x10a2f4u); gp[eax] = flags.logic(gp[eax] & 0xffffu, 4);
        at(0x10a2f9u); gp[eax] *= 3u;
        at(0x10a2fcu); gp[eax] = native_projectile_abi::shift_index<2>(state, gp[eax]);
        gp[esi] = read(0x10a2ffu, gp[edx] + gp[eax] + 8u);
        state.set(edx, read(0x10a303u, stack(0x98u), 2), 2, 0);
        at(0x10a30bu); xmm[1] = native_tu15_leaves::ordered_mul_ss(xmm[1], xmm[0]);
        at(0x10a30fu); xmm[2] = native_tu15_leaves::ordered_difference_ss(xmm[2], xmm[0]);
        xmm[0] = scalar(0x10a313u, stack(0x64u));
        flags.scalar_compare(xmm[0], scalar(0x10a319u, 0x46a0e8u), false);
        at(0x10a320u); xmm[1] = ordered_add_ss(xmm[1], xmm[2]);
        write(0x10a324u, gp[esi] + 0x188u, 4, u(_mm_cvtss_f32(xmm[1])));
        write(0x10a32cu, gp[esi] + 0x1a8u, 2, state.reg(edx, 2, 0));
        at(0x10a333u);
        if (!flags.cf && !flags.zf) {
            at(0x10a335u);
            const auto address = gp[esi] + 0x12cu;
            w(state.memory, state.observe, 0x10a335u, address, 4, flags.logic(r(state.memory, address, 4) | 0x100u, 4));
        }
        gp[edx] = read(0x10a33fu, gp[ecx] + 0x44u);
        gp[edx] = read(0x10a342u, gp[edx] + gp[eax] + 8u);
        gp[ebx] = read(0x10a346u, stack(0x40u));
        write(0x10a34au, gp[edx] + 0x144u, 4, gp[ebx]);
        gp[ebx] = read(0x10a350u, stack(0x44u));
        write(0x10a354u, gp[edx] + 0x148u, 4, gp[ebx]);
        state.set(edx, read(0x10a35au, stack(0x12u), 1), 1, 0);
        at(0x10a35eu); flags.logic(state.reg(edx, 1, 0), 1);
        at(0x10a360u);
        if (!flags.zf) return true;

        gp[ecx] = read(0x10a362u, gp[ecx] + 0x44u);
        gp[eax] = read(0x10a365u, gp[ecx] + gp[eax] + 8u);
        gp[ecx] = read(0x10a369u, gp[eax] + 0x12cu);
        at(0x10a36fu); gp[eax] = flags.plus(gp[eax], 0x12cu, 4);
        at(0x10a374u); gp[ecx] = flags.logic(gp[ecx] & 0xfffffffdu, 4);
        write(0x10a377u, gp[eax], 4, gp[ecx]);
        return true;
    }

    void set_source_weapon() {
        gp[edx] = read(0x10a387u, stack(0x60u));
        gp[eax] = read(0x10a38bu, gp[edx]);
        at(0x10a38du); gp[ecx] = gp[edi];
        write(0x10a38fu, gp[esi] + 0x1a4u, 4, gp[eax]);
    }
};
} // namespace detail

inline bool initialize(physics_world_runtime_detail::WorldState &state) { return detail::Frame(state).initialize(); }
inline void set_source_weapon(physics_world_runtime_detail::WorldState &state) { detail::Frame(state).set_source_weapon(); }

template<class State, class Factory>
bool invoke_factory(State &state, Factory factory) {
    if constexpr (requires { typename State::FrameFiring; }) {
        if (const auto result = State::FrameFiring::template requested<true>(state, factory)) return *result;
    }
    auto &gp = state.gp;
    state.instruction_literal(0x10a2b0u);
    state.set(0, physics_step_detail::r(state.memory, gp[4] + 0x25u, 1), 1, 0);
    state.instruction_literal(0x10a2b4u);
    state.flags.logic(state.reg(0, 1, 0), 1);
    state.instruction_literal(0x10a2b6u);
    if (state.flags.zf) return false;

    state.instruction_literal(0x10a2bcu);
    gp[1] = gp[4] + 0x104u;
    state.instruction_literal(0x10a2c3u);
    native_two_bone_solve::push_word(state, 0x10a2c3u, gp[1]);
    state.instruction_literal(0x10a2c4u);
    native_two_bone_solve::push_word(state, 0x10a2c4u, 0x10a2c9u);
    factory(state);
    return true;
}

template<class State, class Activation>
void activate_if_requested(State &state, Activation activate) {
    if constexpr (requires { typename State::FrameFiring; }) {
        if (State::FrameFiring::template requested<false>(state, activate)) return;
    }
    state.instruction_literal(0x10a379u);
    state.set(0, physics_step_detail::r(state.memory, state.gp[4] + 0x13u, 1), 1, 0);
    state.instruction_literal(0x10a37du);
    state.flags.logic(state.reg(0, 1, 0), 1);
    state.instruction_literal(0x10a37fu);
    if (state.flags.zf) return;
    state.instruction_literal(0x10a381u);
    native_two_bone_solve::push_word(state, 0x10a381u, state.gp[7]);
    state.instruction_literal(0x10a382u);
    native_two_bone_solve::push_word(state, 0x10a382u, 0x10a387u);
    activate(state);
}

template<class State, class Launch>
void launch(State &state, Launch launch_projectile) {
    if constexpr (requires { typename State::FrameFiring; }) {
        if (State::FrameFiring::deferred_motion(state)) return;
    }
    state.instruction_literal(0x10a395u);
    native_two_bone_solve::push_word(state, 0x10a395u, 0x10a39au);
    launch_projectile(state);
}

} // namespace halo2::native_projectile_birth
