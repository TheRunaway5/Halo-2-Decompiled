#pragma once

#include "gameplay/objects/native_tu15_object_record_ratio_ordered.hpp"
#include "physics/runtime/native_tu15_two_bone_solve.hpp"
#include "physics/runtime/physics_world_runtime_internal.hpp"

namespace halo2::native_projectile_ray_query {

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
    std::uint32_t read(std::uint32_t pc, std::uint32_t address) {
        at(pc);
        return r(state.memory, address, 4);
    }
    __m128 scalar(std::uint32_t pc, std::uint32_t address) { return _mm_set_ss(f(read(pc, address))); }
    void push(std::uint32_t pc, std::uint32_t value) {
        at(pc);
        native_two_bone_solve::push_word(state, pc, value);
    }
    void write_delta(std::uint32_t pc, unsigned offset) {
        at(pc);
        w(state.memory, state.observe, pc, stack(offset), 4, u(_mm_cvtss_f32(xmm[0])));
    }

public:
    explicit Frame(WorldState &state) : state(state) {}

    void prepare() {
        at(0x101030u); gp[esp] = flags.minus(gp[esp], 0x34u, 4);
        gp[edx] = read(0x101033u, 0x4ecbd0u);
        gp[edx] = read(0x101039u, gp[edx] + 0x44u);
        xmm[0] = scalar(0x10103cu, gp[edi]);
        push(0x101040u, gp[ebx]);
        at(0x101041u); gp[eax] = gp[ecx];
        at(0x101043u); gp[eax] = flags.logic(gp[eax] & 0xffffu, 4);
        at(0x101048u); gp[eax] *= 3u;
        gp[ebx] = read(0x10104bu, gp[edx] + gp[eax] * 4u + 8u);
        gp[eax] = read(0x10104fu, gp[ebx]);
        gp[edx] = read(0x101051u, 0x4f0414u);
        xmm[0] = native_tu15_leaves::ordered_difference_ss(xmm[0], scalar(0x101057u, gp[ebx] + 0x64u));
        push(0x10105cu, gp[ebp]);
        at(0x10105du); gp[eax] = flags.logic(gp[eax] & 0xffffu, 4);
        push(0x101062u, gp[esi]);
        at(0x101063u); gp[eax] = native_object_record_ratio_detail::shift_eax_for_image<4>(state, gp[eax]);
        gp[ebp] = read(0x101066u, gp[edx] + gp[eax] + 8u);
        gp[edx] = read(0x10106au, stack(0x44u));
        gp[eax] = read(0x10106eu, gp[ebx] + 0x140u);
        push(0x101074u, gp[edx]);
        push(0x101075u, gp[ecx]);
        at(0x101076u); gp[esi] = gp[ebx] + 0x64u;
        push(0x101079u, gp[eax]);
        write_delta(0x10107au, 0x34u);
        xmm[0] = scalar(0x101080u, gp[edi] + 4u);
        xmm[0] = native_tu15_leaves::ordered_difference_ss(xmm[0], scalar(0x101085u, gp[esi] + 4u));
        at(0x10108au); gp[eax] = stack(0x34u);
        push(0x10108eu, gp[eax]);
        write_delta(0x10108fu, 0x3cu);
        xmm[0] = scalar(0x101095u, gp[edi] + 8u);
        xmm[0] = native_tu15_leaves::ordered_difference_ss(xmm[0], scalar(0x10109au, gp[esi] + 8u));
        push(0x10109fu, gp[esi]);
        push(0x1010a0u, 0x2480000fu);
        write_delta(0x1010a5u, 0x48u);
    }

    std::uint32_t route() {
        at(0x1010b0u); flags.logic(state.reg(eax, 1, 0), 1);
        at(0x1010b2u);
        if (!flags.zf) return 0x1010b4u;
        xmm[0] = scalar(0x1010bfu, 0x46a0ecu);
        flags.scalar_compare(xmm[0], scalar(0x1010c7u, gp[ebp] + 0xc8u), false);
        at(0x1010ceu);
        if (!flags.cf && !flags.zf) return 0x101319u;
        const auto owner = read(0x1010d4u, gp[ebx] + 0xc4u);
        flags.minus(owner, 0xffffffffu, 4);
        at(0x1010dbu);
        return flags.zf ? 0x101319u : 0x1010e1u;
    }

    template<bool Hit>
    void finish() {
        constexpr auto start = Hit ? 0x1010b4u : 0x101319u;
        at(start); gp[esi] = state.pop();
        at(start + 1u); gp[ebp] = state.pop();
        at(start + 2u);
        if constexpr (Hit) state.set(eax, 1u, 1, 0);
        else state.set(eax, flags.logic(0u, 1), 1, 0);
        at(start + 4u); gp[ebx] = state.pop();
        at(start + 5u); gp[esp] = flags.plus(gp[esp], 0x34u, 4);
        at(start + 8u); (void)state.pop(); gp[esp] += 4u;
    }
};
} // namespace detail

inline void prepare(physics_world_runtime_detail::WorldState &state) { detail::Frame(state).prepare(); }
inline std::uint32_t route(physics_world_runtime_detail::WorldState &state) { return detail::Frame(state).route(); }

template<bool Hit>
void finish(physics_world_runtime_detail::WorldState &state) { detail::Frame(state).finish<Hit>(); }

template<class State, class Ray>
void invoke_primary(State &state, Ray ray) {
    state.instruction_literal(0x1010abu);
    native_two_bone_solve::push_word(state, 0x1010abu, 0x1010b0u);
    ray(state);
}

} // namespace halo2::native_projectile_ray_query
