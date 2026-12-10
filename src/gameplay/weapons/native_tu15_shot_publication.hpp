#pragma once

#include "physics/runtime/native_tu15_two_bone_solve.hpp"
#include "physics/runtime/physics_world_runtime_internal.hpp"

namespace halo2::native_tu15_shot_publication {

// The authored firing-effect row has three parallel effect and damage slots.
// Frame admission selects empty, the misfire check selects misfire, and the
// ordinary shot carries the normalized heat input used by its effect.
inline void select_effect_variant(physics_world_runtime_detail::WorldState &state) {
    using physics_step_detail::f;
    using physics_step_detail::r;
    using physics_step_detail::u;
    using physics_step_detail::w;
    enum Register : unsigned { eax, ecx, edx, ebx, esp, ebp, esi, edi };
    enum Variant : unsigned { firing, misfire, empty };
    auto &g = state.gp;
    auto &flags = state.flags;
    auto &x = state.xmm;
    const auto frame = g[esp];
    const auto weapon = g[ebp];
    const auto barrel = g[edi] + weapon + 0x1a4u;
    auto at = [&](std::uint32_t pc) { state.instruction_literal(pc); };
    auto read = [&](std::uint32_t pc, std::uint32_t address, unsigned width = 4) {
        at(pc);
        return r(state.memory, address, width);
    };
    auto scalar = [&](std::uint32_t pc, std::uint32_t address) { return _mm_set_ss(f(read(pc, address))); };
    auto write = [&](std::uint32_t pc, std::uint32_t address, std::uint32_t bits, unsigned width = 4) {
        at(pc);
        w(state.memory, state.observe, pc, address, width, bits);
    };
    auto bits = [](auto vector) { return u(_mm_cvtss_f32(vector)); };

    const auto shot_prepared = read(0x108510u, frame + 0x13u, 1);
    state.set(eax, shot_prepared, 1);
    at(0x108514u); flags.logic(shot_prepared, 1);
    at(0x108516u);
    if (!shot_prepared) {
        const auto barrel_flags = read(0x108518u, barrel + 4u, 1);
        auto next_flags = flags;
        const auto blocked = next_flags.logic(barrel_flags | 0xc0u, 1);
        if (state.observe) {
            const SourcePhysicsContactRecordObserver observer = [&](const auto &entry) {
                flags = next_flags;
                state.observe(entry);
            };
            w(state.memory, observer, 0x108518u, barrel + 4u, 1, blocked);
        } else {
            w(state.memory, {}, 0x108518u, barrel + 4u, 1, blocked);
            flags = next_flags;
        }
        at(0x108520u); g[edi] = barrel + 4u;
        at(0x108527u); g[ebx] = empty;
        write(0x10852cu, frame + 0x28u, bits(x[3]));
        write(0x108532u, frame + 0x20u, bits(x[2]));
        at(0x108538u);
    } else {
        const auto shot_misfired = read(0x10853au, frame + 0x12u, 1);
        state.set(eax, shot_misfired, 1);
        at(0x10853eu); flags.logic(shot_misfired, 1);
        x[0] = scalar(0x108540u, barrel + 0x10u);
        write(0x108549u, frame + 0x28u, bits(x[0]));
        at(0x10854fu);
        if (shot_misfired) {
            at(0x108551u); g[ebx] = misfire;
            write(0x108556u, frame + 0x20u, bits(x[2]));
            at(0x10855cu);
        } else {
            const auto definition = g[edx];
            x[0] = scalar(0x10855eu, definition + 0x154u);
            at(0x108566u); g[ebx] = flags.logic(firing, 4);
            at(0x108568u); flags.scalar_compare(x[0], x[2], true);
            at(0x10856bu); state.set(eax, flags.bits() | 2u, 1, 8);
            at(0x10856cu); flags.logic(state.reg(eax, 1, 8) & 0x44u, 1);
            at(0x10856fu);
            if (flags.pf) {
                x[0] = scalar(0x108579u, weapon + 0x180u);
                x[0] = _mm_div_ss(x[0], scalar(0x108581u, definition + 0x154u));
                write(0x108589u, frame + 0x20u, bits(x[0]));
            } else {
                write(0x108571u, frame + 0x20u, bits(x[2]));
                at(0x108577u);
            }
        }
    }

    at(0x10858fu); g[eax] = g[ebx];
    const auto authored_row = g[ecx] + g[eax] * 8u;
    g[edx] = read(0x108592u, authored_row + 8u);
    g[eax] = read(0x108596u, authored_row + 0x20u);
    write(0x10859au, frame + 0x38u, g[edx]);
    write(0x10859eu, frame + 0x3cu, g[eax]);
}

// 1085AE commits the already-prepared shot to the selected weapon and barrel.
// The event code in EAX is consumed by the following original fire-event owner.
inline void publish(physics_world_runtime_detail::WorldState &state) {
    using physics_step_detail::f;
    using physics_step_detail::r;
    using physics_step_detail::si;
    using physics_step_detail::u;
    using physics_step_detail::w;
    enum Register : unsigned { eax, ecx, edx, ebx, esp, ebp };
    auto &g = state.gp;
    auto &flags = state.flags;
    auto &x = state.xmm;
    const auto frame = g[esp];
    auto at = [&](std::uint32_t pc) { state.instruction_literal(pc); };
    auto read = [&](std::uint32_t pc, std::uint32_t address, unsigned width = 4) {
        at(pc);
        return r(state.memory, address, width);
    };
    auto write = [&](std::uint32_t pc, std::uint32_t address, unsigned width, std::uint32_t value) {
        at(pc);
        w(state.memory, state.observe, pc, address, width, value);
    };

    const auto extra_shots = read(0x1085aeu, frame + 0x30u);
    g[ecx] = extra_shots;
    at(0x1085b2u); flags.logic(extra_shots, 4);
    const auto barrel_offset = read(0x1085b4u, frame + 0x18u);
    g[eax] = barrel_offset;
    const auto barrel = g[ebp] + barrel_offset + 0x1a4u;
    at(0x1085b8u);
    if (extra_shots != 0) {
        const auto accumulated = read(0x1085bau, barrel + 0x24u);
        x[1] = _mm_set_ss(f(accumulated));
        at(0x1085c3u); x[0] = _mm_cvtsi32_ss(x[0], si(extra_shots));
        at(0x1085c7u); x[1] = _mm_sub_ss(x[1], x[0]);
        write(0x1085cbu, barrel + 0x24u, 4, u(_mm_cvtss_f32(x[1])));
    }
    write(0x1085d4u, barrel + 0x2cu, 2, std::uint16_t(extra_shots));
    at(0x1085dcu); g[edx] = extra_shots + 1u;
    const auto shot_count = read(0x1085dfu, barrel + 6u, 2);
    auto next_flags = flags;
    const auto next_count = next_flags.plus(shot_count, std::uint16_t(g[edx]), 2);
    if (state.observe) {
        const SourcePhysicsContactRecordObserver observer = [&](const auto &entry) {
            flags = next_flags;
            state.observe(entry);
        };
        w(state.memory, observer, 0x1085dfu, barrel + 6u, 2, next_count);
    } else {
        w(state.memory, {}, 0x1085dfu, barrel + 6u, 2, next_count);
        flags = next_flags;
    }
    state.set(ecx, read(0x1085e7u, barrel + 0x2eu, 1), 1);
    at(0x1085eeu); g[eax] = barrel + 0x2eu;
    at(0x1085f5u); state.set(ecx, flags.increment(state.reg(ecx, 1), 1, false), 1);
    write(0x1085f7u, g[eax], 1, state.reg(ecx, 1));

    constexpr std::uint32_t game_clock = 0x51df54u;
    g[eax] = read(0x1085f9u, game_clock);
    const auto firing_tick = read(0x1085feu, g[eax] + 8u);
    g[ecx] = firing_tick;
    const bool alternate_event = (g[eax] = read(0x108601u, frame + 0x12u, 1)) != 0;
    at(0x108605u); flags.logic(g[eax], 1);
    write(0x108607u, g[ebp] + 0x248u, 4, firing_tick);
    at(0x10860du);
    if (alternate_event) {
        at(0x10860fu); g[eax] = flags.logic(0, 4);
        flags.minus(read(0x108611u, frame + 0x1c78u, 2), 0, 2);
        at(0x108619u); g[eax] = !flags.zf;
        at(0x10861cu); g[eax] = flags.plus(g[eax], 3u, 4);
        at(0x10861fu);
    } else {
        at(0x108621u); g[eax] = flags.logic(0, 4);
        flags.minus(read(0x108623u, frame + 0x1c78u, 2), 0, 2);
        at(0x10862bu); g[eax] = !flags.zf;
        at(0x10862eu); g[eax] = flags.increment(g[eax], 4, false);
    }
}

template<class State, class Notify>
void activate_barrel_feedback(State &state, Notify notify) {
    using physics_step_detail::f;
    using physics_step_detail::r;
    using physics_step_detail::u;
    using physics_step_detail::w;
    enum Register : unsigned { eax, ecx, edx, ebx, esp, ebp, esi, edi };
    auto &g = state.gp;
    auto &flags = state.flags;
    auto &x = state.xmm;
    auto at = [&](std::uint32_t pc) { state.instruction_literal(pc); };
    auto read = [&](std::uint32_t pc, std::uint32_t address) {
        at(pc);
        return r(state.memory, address, 4);
    };
    auto scalar = [&](std::uint32_t pc, std::uint32_t address) { return _mm_set_ss(f(read(pc, address))); };
    auto store = [&](std::uint32_t pc, std::uint32_t address, __m128 value) {
        at(pc);
        w(state.memory, state.observe, pc, address, 4, u(_mm_cvtss_f32(value)));
    };
    auto local = [&](std::uint32_t offset) { return g[esp] + offset; };

    const auto weapon = read(0x10862fu, local(0x1c74u));
    g[edi] = weapon;
    at(0x108636u); native_two_bone_solve::push_word(state, 0x108636u, g[eax]);
    at(0x108637u); g[ebx] = weapon;
    at(0x108639u); native_two_bone_solve::push_word(state, 0x108639u, 0x10863eu);
    notify(state);

    constexpr std::uint32_t object_pool = 0x4ecbd0u, tags = 0x4f0414u;
    constexpr std::uint32_t source_one = 0x46a0d0u;
    g[ebx] = read(0x10863eu, object_pool);
    g[edx] = read(0x108644u, g[ebx] + 0x44u);
    g[eax] = read(0x108647u, local(0x4cu));
    const auto body = read(0x10864bu, g[edx] + g[eax] + 8u);
    g[ecx] = body;
    g[edx] = read(0x10864fu, body);
    g[eax] = read(0x108651u, tags);
    at(0x108656u); x[0] = _mm_setzero_ps();
    at(0x108659u); g[edx] = flags.logic(g[edx] & 0xffffu, 4);
    at(0x10865fu); g[edx] = flags.shift(g[edx], 4u, 4);
    g[edx] = read(0x108662u, g[eax] + g[edx] + 8u);
    g[eax] = read(0x108666u, g[edx] + 0x2d4u);
    g[edx] = read(0x10866cu, local(0x40u));
    x[1] = scalar(0x108670u, g[eax] + g[edx] + 0x9cu);
    at(0x108679u); g[eax] = flags.plus(g[eax], g[edx], 4);
    at(0x10867bu); flags.scalar_compare(x[1], x[0], false);
    at(0x10867eu);
    bool eject = !(flags.cf || flags.zf);
    if (eject) {
        g[eax] = read(0x108680u, g[eax]);
        at(0x108682u); g[eax] = flags.right(g[eax], 4, 4, false);
        at(0x108685u); flags.logic(g[eax] & 1u, 1);
        at(0x108687u); eject = flags.zf;
    }
    if (eject) {
        g[edx] = read(0x108689u, local(0x18u));
        x[1] = scalar(0x10868du, source_one);
        store(0x108695u, body + g[edx] + 0x1b8u, x[1]);
        at(0x10869eu);
    } else {
        x[1] = scalar(0x1086a0u, source_one);
    }
    x[2] = scalar(0x1086a8u, g[esi] + 0xa0u);
    at(0x1086b0u); flags.scalar_compare(x[2], x[0], false);
    at(0x1086b3u);
    if (!(flags.cf || flags.zf)) {
        g[eax] = read(0x1086b5u, local(0x18u));
        store(0x1086b9u, g[ebp] + g[eax] + 0x1bcu, x[1]);
    }
}

template<class State, class Dispatch>
void notify_weapon_owner(State &state, Dispatch dispatch) {
    using physics_step_detail::f;
    using physics_step_detail::r;
    enum Register : unsigned { eax, ecx, edx, ebx, esp, edi = 7 };
    auto &g = state.gp;
    auto &flags = state.flags;
    auto at = [&](std::uint32_t pc) { state.instruction_literal(pc); };
    auto read = [&](std::uint32_t pc, std::uint32_t address) {
        at(pc);
        return r(state.memory, address, 4);
    };
    auto push = [&](std::uint32_t pc, std::uint32_t bits) {
        at(pc);
        native_two_bone_solve::push_word(state, pc, bits);
    };
    auto call = [&](std::uint32_t pc, std::uint32_t owner, std::uint32_t continuation) {
        push(pc, continuation);
        dispatch(state, owner, pc);
    };
    constexpr std::uint32_t no_datum = 0xffffffffu;
    constexpr std::uint32_t player_datum_offset = 0x13cu;
    auto local = [&](std::uint32_t offset) { return g[esp] + offset; };

    g[ecx] = read(0x1086c2u, 0x4f3218u);
    flags.minus(read(0x1086c8u, g[ecx] + 8u), 2u, 4);
    at(0x1086ccu);
    if (flags.zf) {
        at(0x1086ceu); g[eax] = g[edi];
        call(0x1086d0u, 0x107080u, 0x1086d5u);
        at(0x1086d5u); flags.minus(g[eax], no_datum, 4);
        at(0x1086d8u);
        if (!flags.zf) {
            at(0x1086dau); g[eax] = flags.logic(g[eax] & 0xffffu, 4);
            at(0x1086dfu); g[edx] = g[eax] * 3u;
            g[eax] = read(0x1086e2u, g[ebx] + 0x44u);
            g[eax] = read(0x1086e5u, g[eax] + g[edx] * 4u + 8u);
            g[eax] = read(0x1086e9u, g[eax] + player_datum_offset);
            at(0x1086efu); flags.minus(g[eax], no_datum, 4);
            at(0x1086f2u);
            if (!flags.zf) {
                at(0x1086f4u); state.set(ecx, 1, 1);
                call(0x1086f6u, 0x165370u, 0x1086fbu);
            }
        }
    }

    const auto owner = read(0x1086fbu, local(0x24u));
    g[edi] = owner;
    at(0x1086ffu); flags.minus(owner, no_datum, 4);
    at(0x108702u);
    if (flags.zf) return;
    g[edx] = read(0x108704u, g[ebx] + 0x44u);
    at(0x108707u); g[eax] = owner;
    at(0x108709u); g[eax] = flags.logic(g[eax] & 0xffffu, 4);
    at(0x10870eu); g[ecx] = g[eax] * 3u;
    g[eax] = read(0x108711u, g[edx] + g[ecx] * 4u + 8u);
    flags.minus(read(0x108715u, g[eax] + player_datum_offset), no_datum, 4);
    at(0x10871cu);
    if (flags.zf) return;
    const auto definition = read(0x10871eu, local(0x14u));
    g[eax] = definition;
    g[ecx] = read(0x108722u, definition + 0x280u);
    g[edx] = read(0x108728u, definition + 0x27cu);
    push(0x10872eu, g[ecx]);
    push(0x10872fu, g[edx]);
    at(0x108730u); g[eax] = owner;
    call(0x108732u, 0xd33a0u, 0x108737u);
    state.xmm[1] = _mm_set_ss(f(read(0x108737u, 0x46a0d0u)));
}

template<class State, class Age>
void record_heat(State &state, Age age_weapon) {
    using physics_step_detail::f;
    using physics_step_detail::r;
    using physics_step_detail::u;
    using physics_step_detail::w;
    enum Register : unsigned { eax, ecx, edx, ebx, esp, ebp, esi };
    auto &g = state.gp;
    auto &flags = state.flags;
    auto &x = state.xmm;
    auto at = [&](std::uint32_t pc) { state.instruction_literal(pc); };
    auto read = [&](std::uint32_t pc, std::uint32_t address, unsigned width = 4) {
        at(pc);
        return r(state.memory, address, width);
    };
    auto scalar = [&](std::uint32_t pc, std::uint32_t address) { return _mm_set_ss(f(read(pc, address))); };
    auto write_heat = [&](std::uint32_t pc, std::uint32_t bits) {
        at(pc);
        w(state.memory, state.observe, pc, g[ebp] + 0x180u, 4, bits);
    };
    auto bits = [](auto value) { return u(_mm_cvtss_f32(value)); };
    auto too_hot = [&] { return !(flags.cf || flags.zf); };

    state.set(eax, read(0x10873fu, g[ebp] + 0x12cu, 1), 1);
    x[0] = scalar(0x108745u, g[esi] + 0xa4u);
    x[0] = native_world_leaves_detail::ordered_add_ss(x[0], scalar(0x10874du, g[ebp] + 0x180u));
    at(0x108755u); state.set(eax, flags.right(state.reg(eax, 1), 3u, 1, false), 1);
    at(0x108758u); flags.logic(g[eax] & 1u, 1);
    const bool threshold_clamp = flags.zf;
    const auto definition = read(0x10875au, g[esp] + 0x14u);
    g[eax] = definition;
    write_heat(0x10875eu, bits(x[0]));
    at(0x108766u);
    bool clamped = false;
    if (threshold_clamp) {
        flags.scalar_compare(x[0], scalar(0x108768u, definition + 0x154u), false);
        at(0x10876fu);
        if (too_hot()) {
            g[ecx] = read(0x108771u, definition + 0x154u);
            write_heat(0x108777u, g[ecx]);
            at(0x10877du);
            clamped = true;
        }
    }
    if (!clamped) {
        at(0x10877fu); flags.scalar_compare(x[0], x[1], false);
        at(0x108782u);
        if (too_hot()) write_heat(0x108784u, bits(x[1]));
    }

    g[edx] = read(0x10878cu, definition + 0x12cu);
    at(0x108792u); g[edx] = flags.right(g[edx], 26u, 4, false);
    at(0x108795u); flags.logic(g[edx] & 1u, 1);
    at(0x108798u);
    if (flags.zf) {
        g[ebx] = read(0x10879au, g[esp] + 0x1c74u);
        x[0] = scalar(0x1087a1u, g[esi] + 0xa8u);
        at(0x1087a9u); native_two_bone_solve::push_word(state, 0x1087a9u, 0x1087aeu);
        age_weapon(state);
    }
}

} // namespace halo2::native_tu15_shot_publication
