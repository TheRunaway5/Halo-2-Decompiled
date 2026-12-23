#pragma once

#include "gameplay/objects/native_tu15_object_record_ratio_ordered.hpp"
#include "physics/runtime/native_tu15_collision_ray_arguments.hpp"
#include "physics/runtime/native_tu15_two_bone_solve.hpp"
#include "physics/runtime/physics_world_runtime_internal.hpp"

namespace halo2::native_projectile_ray_query {
using native_collision_ray_detail::Arguments;
using native_collision_ray_detail::PreparedArguments;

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

    Arguments prepare() {
        Arguments request{};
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
        request.result = gp[edx];
        push(0x101074u, request.result);
        request.ignore_second = gp[ecx];
        push(0x101075u, request.ignore_second);
        at(0x101076u); gp[esi] = gp[ebx] + 0x64u;
        request.ignore_first = gp[eax];
        push(0x101079u, request.ignore_first);
        write_delta(0x10107au, 0x34u);
        xmm[0] = scalar(0x101080u, gp[edi] + 4u);
        xmm[0] = native_tu15_leaves::ordered_difference_ss(xmm[0], scalar(0x101085u, gp[esi] + 4u));
        at(0x10108au); gp[eax] = stack(0x34u);
        request.displacement = gp[eax];
        push(0x10108eu, request.displacement);
        write_delta(0x10108fu, 0x3cu);
        xmm[0] = scalar(0x101095u, gp[edi] + 8u);
        xmm[0] = native_tu15_leaves::ordered_difference_ss(xmm[0], scalar(0x10109au, gp[esi] + 8u));
        request.origin = gp[esi];
        push(0x10109fu, request.origin);
        request.mask = 0x2480000fu;
        push(0x1010a0u, request.mask);
        write_delta(0x1010a5u, 0x48u);
        request.entry_esp = gp[esp] - 4u;
        return request;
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

inline Arguments prepare(physics_world_runtime_detail::WorldState &state) { return detail::Frame(state).prepare(); }
inline std::uint32_t route(physics_world_runtime_detail::WorldState &state) { return detail::Frame(state).route(); }

template<bool Hit>
void finish(physics_world_runtime_detail::WorldState &state) { detail::Frame(state).finish<Hit>(); }

template<class State, class Ray>
void invoke_primary(State &state, Ray ray) {
    state.instruction_literal(0x1010abu);
    native_two_bone_solve::push_word(state, 0x1010abu, 0x1010b0u);
    ray(state);
}

// 1010AB is an ordinary CALL with a visible return word. Keep the full
// instruction service and scalar argument reads for traced or untrusted
// entries. Only an ordinary write can use the callback-free fast path.
template<class State, class Ray>
void invoke_prepared(State &state, const Arguments &request, Ray ray) {
    constexpr std::uint32_t site = 0x1010abu, next = 0x1010b0u;
    std::uint32_t *cursor{};
    const auto admitted = [&] {
        if (state.image != SourcePhysicsContactImage::TitleUpdate15 || state.active_mmx) return false;
        if (!state.services.instruction) return !state.observe;
        if (!state.instruction_cursor) return native_census_detail::uncursored(state, site, site);
        const auto *policy = state.live_instruction_cursor();
        return policy && State::has_literal_service_sites(*policy) &&
               native_object_tick_detail::admitted(state, site, site, cursor, false);
    };
    if (!admitted()) return invoke_primary(state, ray);
    if (cursor) *cursor = site;
    const auto address = state.gp[4] - 4u;
    if (std::endian::native == std::endian::little && !state.observe &&
        state.memory.try_callback_free_write(address, std::as_bytes(std::span{&next, 1}))) {
        state.gp[4] = address;
    } else {
        native_two_bone_solve::push_word(state, site, next);
        // A store observer may have armed a trace or replaced its cursor.
        if (!admitted()) return ray(state);
    }
    PreparedArguments::deliver(state, request, ray);
}

} // namespace halo2::native_projectile_ray_query
