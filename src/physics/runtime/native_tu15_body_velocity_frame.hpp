#pragma once

#include "halo2/physics_velocity_observation.hpp"
#include "physics/runtime/native_tu15_phantom_island.hpp"
#include "physics/runtime/native_tu15_world_leaves.hpp"
#include "physics/vehicles/physics_vehicle_motion_math_internal.hpp"

namespace halo2::native_body_velocity_frame_detail {
using namespace physics_vehicle_motion_math_detail;
using native_world_leaves_detail::ordered_add_ss;

enum Register : unsigned { eax, ecx, edx, ebx, esp, ebp, esi, edi };

template<class State> struct VelocityFrame {
    State &state;
    std::array<std::uint32_t, 8> &gp = state.gp;
    __m128 (&x)[8] = state.xmm;
    const std::uint32_t &stack = gp[esp];

    void at(std::uint32_t site) { state.instruction_literal(site); }
    std::uint32_t word(std::uint32_t site, std::uint32_t address, unsigned width = 4) {
        at(site);
        return r(state.memory, address, width);
    }
    __m128 scalar(std::uint32_t site, std::uint32_t address) { return _mm_set_ss(f(word(site, address))); }
    void store(std::uint32_t site, std::uint32_t address, std::uint32_t value) {
        at(site);
        w(state.memory, state.observe, site, address, 4, value);
    }
    void push(std::uint32_t site, std::uint32_t value) {
        at(site);
        state.push(site, value);
    }
    void pop(std::uint32_t site, Register reg) {
        at(site);
        gp[reg] = state.pop();
    }
    void ret(std::uint32_t site, unsigned arguments = 0) {
        at(site);
        state.pop();
        gp[esp] += arguments;
    }
    void test(std::uint32_t site, std::uint32_t value, unsigned width = 4) {
        at(site);
        state.flags.logic(value, width);
    }

    // Read the live linear velocity. A disabled body reads the original
    // default vector and keeps its intermediate stack spills.
    void read_current_velocity() {
        at(0x1d92c0u);
        gp[esp] = state.flags.minus(stack, 0xcu, 4);
        push(0x1d92c3u, gp[ebx]);
        at(0x1d92c4u);
        gp[eax] = gp[ecx] * 3u;
        push(0x1d92c7u, gp[edi]);
        gp[edi] = word(0x1d92c8u, gp[esi] + 0x70u);
        at(0x1d92cbu);
        gp[eax] = state.flags.shift(gp[eax], 5u, 4);
        gp[eax] = word(0x1d92ceu, gp[eax] + gp[edi] + 0x40u);
        state.set(ebx, word(0x1d92d2u, gp[eax] + 0x40u, 1), 1);
        test(0x1d92d5u, state.reg(ebx, 1), 1);
        at(0x1d92d7u);
        if (state.flags.zf) {
            gp[eax] = word(0x1d92d9u, gp[eax] + 0x3cu);
            x[2] = scalar(0x1d92dcu, gp[eax] + 0x40u);
            x[1] = scalar(0x1d92e1u, gp[eax] + 0x44u);
            x[0] = scalar(0x1d92e6u, gp[eax] + 0x48u);
            at(0x1d92ebu);
            gp[eax] = state.flags.plus(gp[eax], 0x40u, 4);
            at(0x1d92eeu);
            return;
        }
        gp[eax] = word(0x1d92f0u, 0x474d04u);
        gp[edi] = word(0x1d92f5u, gp[eax]);
        store(0x1d92f7u, stack + 8u, gp[edi]);
        gp[edi] = word(0x1d92fbu, gp[eax] + 4u);
        gp[eax] = word(0x1d92feu, gp[eax] + 8u);
        x[2] = scalar(0x1d9301u, stack + 8u);
        store(0x1d9307u, stack + 0xcu, gp[edi]);
        x[1] = scalar(0x1d930bu, stack + 0xcu);
        store(0x1d9311u, stack + 0x10u, gp[eax]);
        x[0] = scalar(0x1d9315u, stack + 0x10u);
    }

    void add_delta() {
        x[3] = scalar(0x1d931bu, gp[edx]);
        at(0x1d931fu);
        x[3] = ordered_add_ss(x[3], x[2]);
        x[2] = scalar(0x1d9323u, gp[edx] + 4u);
        at(0x1d9328u);
        x[2] = ordered_add_ss(x[2], x[1]);
        x[1] = scalar(0x1d932cu, gp[edx] + 8u);
        at(0x1d9331u);
        x[1] = ordered_add_ss(x[1], x[0]);
        push(0x1d9335u, gp[esi]);
        at(0x1d9336u);
        gp[eax] = stack + 0xcu;
        store(0x1d933au, stack + 0xcu, u(_mm_cvtss_f32(x[3])));
        store(0x1d9340u, stack + 0x10u, u(_mm_cvtss_f32(x[2])));
        store(0x1d9346u, stack + 0x14u, u(_mm_cvtss_f32(x[1])));
    }

    bool open_destination() {
        push(0x1d9080u, gp[ebp]);
        at(0x1d9081u);
        gp[ebp] = stack;
        at(0x1d9083u);
        gp[esp] = state.flags.logic(stack & 0xfffffff0u, 4);
        at(0x1d9086u);
        gp[esp] = state.flags.minus(stack, 0x1cu, 4);
        gp[edx] = word(0x1d9089u, gp[ebp] + 8u);
        gp[edx] = word(0x1d908cu, gp[edx] + 0x70u);
        at(0x1d908fu);
        gp[ecx] *= 3u;
        at(0x1d9092u);
        gp[ecx] = state.flags.shift(gp[ecx], 5u, 4);
        push(0x1d9095u, gp[esi]);
        gp[esi] = word(0x1d9096u, gp[ecx] + gp[edx] + 0x40u);
        state.set(ecx, word(0x1d909au, gp[esi] + 0x40u, 1), 1);
        test(0x1d909du, state.reg(ecx, 1), 1);
        at(0x1d909fu);
        return state.flags.zf;
    }

    void stage_vector() {
        x[0] = scalar(0x1d90a1u, gp[eax]);
        store(0x1d90a5u, stack + 0x10u, u(_mm_cvtss_f32(x[0])));
        x[0] = scalar(0x1d90abu, gp[eax] + 4u);
        store(0x1d90b0u, stack + 0x14u, u(_mm_cvtss_f32(x[0])));
        x[0] = scalar(0x1d90b6u, gp[eax] + 8u);
        at(0x1d90bbu);
        gp[eax] = stack + 0xfu;
        store(0x1d90bfu, stack + 0x18u, u(_mm_cvtss_f32(x[0])));
        at(0x1d90c5u);
        x[0] = _mm_setzero_ps();
        push(0x1d90c8u, gp[eax]);
        at(0x1d90c9u);
        gp[ecx] = gp[esi];
        store(0x1d90cbu, stack + 0x20u, 0);
    }

    void assign_vector() {
        gp[ecx] = word(0x1d90e9u, gp[esi] + 0x3cu);
        gp[edx] = word(0x1d90ecu, gp[ecx]);
        at(0x1d90eeu);
        gp[eax] = stack + 0x10u;
        push(0x1d90f2u, gp[eax]);
        const auto owner = word(0x1d90f3u, gp[edx] + 0x50u);
        state.push(0x1d90f3u, 0x1d90f6u);
        state.required(0x1d90f3u, owner, false);
    }
};

using Frame = VelocityFrame<MathState>;

inline void query_island(MathState &state) {
    if (!native_phantom_island_detail::query_body(state))
        native_phantom_island_detail::query_body_frame(state, 0, [&](auto site) { state.instruction_literal(site); });
}

inline void finish_wake(Frame &f) {
    f.pop(0x315cd9u, esi);
    f.ret(0x315cdau);
}

inline void wake_island_after_queue_update(MathState &state) {
    Frame f{state};
    auto &gp = f.gp;
    gp[eax] = f.word(0x315cc0u, gp[esi] + 0x44u);
    state.set(ecx, f.word(0x315cc3u, gp[eax] + 0x29u, 1), 1);
    f.test(0x315cc6u, state.reg(ecx, 1), 1);
    f.at(0x315cc8u);
    if (state.flags.zf) {
        state.flags.minus(f.word(0x315ccau, gp[eax] + 0x24u), 0xffffffffu, 4);
        f.at(0x315cceu);
        if (!state.flags.zf) {
            gp[ecx] = f.word(0x315cd0u, gp[esi] + 8u);
            f.push(0x315cd3u, gp[eax]);
            f.push(0x315cd4u, 0x315cd9u);
            state.required(0x315cd4u, 0x316d40u, false);
        }
    }
    finish_wake(f);
}

inline void wake_body(MathState &state) {
    Frame f{state};
    auto &gp = f.gp;
    f.push(0x315cb0u, gp[esi]);
    f.at(0x315cb1u);
    gp[esi] = gp[ecx];
    gp[ecx] = f.word(0x315cb3u, gp[esi] + 8u);
    f.test(0x315cb6u, gp[ecx]);
    f.at(0x315cb8u);
    if (state.flags.zf) {
        finish_wake(f);
        return;
    }
    f.push(0x315cbau, gp[esi]);
    f.push(0x315cbbu, 0x315cc0u);
    state.required(0x315cbbu, 0x3165d0u, false);
    wake_island_after_queue_update(state);
}

inline void set_motion_linear(MathState &state) {
    Frame f{state};
    auto &gp = f.gp;
    gp[eax] = f.word(0x3239f0u, f.stack + 4u);
    f.at(0x3239f4u);
    if (gp[eax] & 15u) throw std::runtime_error("Motion velocity source requires aligned MOVAPS");
    state.xmm[0] = v(state.memory, gp[eax]);
    f.at(0x3239f7u);
    const auto destination = gp[ecx] + 0x40u;
    if (destination & 15u) throw std::runtime_error("Motion velocity destination requires aligned MOVAPS");
    if (state.observe) {
        SourceVelocityObservationScope observed_frame(gp);
        vw(state.memory, state.observe, 0x3239f7u, destination, state.xmm[0]);
    } else {
        vw(state.memory, state.observe, 0x3239f7u, destination, state.xmm[0]);
    }
    f.ret(0x3239fbu, 4);
}

inline void set_body_linear(MathState &state) {
    Frame f{state};
    auto &gp = f.gp;
    if (f.open_destination()) {
        f.stage_vector();
        f.push(0x1d90d1u, 0x1d90d6u);
        query_island(state);
        state.flags.minus(f.word(0x1d90d6u, gp[eax], 1), 0, 1);
        f.at(0x1d90d9u);
        if (state.flags.zf) {
            gp[eax] = f.word(0x1d90dbu, gp[esi] + 0x44u);
            f.test(0x1d90deu, gp[eax]);
            f.at(0x1d90e0u);
            if (!state.flags.zf) {
                f.at(0x1d90e2u);
                gp[ecx] = gp[esi];
                f.push(0x1d90e4u, 0x1d90e9u);
                wake_body(state);
            }
        }
        f.assign_vector();
    }
    f.pop(0x1d90f6u, esi);
    f.at(0x1d90f7u);
    gp[esp] = gp[ebp];
    f.pop(0x1d90f9u, ebp);
    f.ret(0x1d90fau, 4);
}

// The SceneDevice world and the phantom-force owner share the caller but
// have different dispatch tables for the actual body and island mutation.
template<class State, class Assign> void add_body_linear_with(State &state, Assign assign) {
    VelocityFrame<State> f{state};
    f.read_current_velocity();
    f.add_delta();
    f.push(0x1d934cu, 0x1d9351u);
    assign(state);
    f.pop(0x1d9351u, edi);
    f.pop(0x1d9352u, ebx);
    f.at(0x1d9353u);
    f.gp[esp] = state.flags.plus(f.stack, 0xcu, 4);
    f.ret(0x1d9356u);
}
inline void add_body_linear(MathState &state) {
    add_body_linear_with(state, set_body_linear);
}
} // namespace halo2::native_body_velocity_frame_detail
