#pragma once

#include "physics/runtime/native_tu15_two_bone_solve.hpp"
#include "physics/runtime/physics_world_runtime_internal.hpp"

namespace halo2::native_tu15_shot_completion {

template<class State, class Dispatch>
struct Completion {
    enum Register : unsigned { eax, ecx, edx, ebx, esp, ebp, esi, edi };
    static constexpr std::uint32_t no_datum = 0xffffffffu;

    State &state;
    Dispatch dispatch;
    decltype(state.gp) &g = state.gp;
    decltype(state.xmm) &x = state.xmm;
    decltype(state.flags) &flags = state.flags;

    std::uint32_t local(std::uint32_t offset) const { return g[esp] + offset; }
    void at(std::uint32_t pc) { state.instruction_literal(pc); }
    std::uint32_t read(std::uint32_t pc, std::uint32_t address, unsigned width = 4) {
        at(pc);
        return physics_step_detail::r(state.memory, address, width);
    }
    void write(std::uint32_t pc, std::uint32_t address, std::uint32_t value, unsigned width = 4) {
        at(pc);
        physics_step_detail::w(state.memory, state.observe, pc, address, width, value);
    }
    __m128 scalar(std::uint32_t pc, std::uint32_t address) {
        return _mm_set_ss(physics_step_detail::f(read(pc, address)));
    }
    void push(std::uint32_t pc, std::uint32_t value) {
        at(pc);
        native_two_bone_solve::push_word(state, pc, value);
    }
    void call(std::uint32_t pc, std::uint32_t continuation, std::uint32_t target) {
        push(pc, continuation);
        dispatch(state, target, pc);
    }

    void enter() {
        at(0x108080u); g[eax] = 0x1c60u;
        call(0x108085u, 0x10808au, 0x32a660u);
    }

    void mark_prepared() {
        at(0x108331u); g[eax] = g[ebx];
        write(0x108333u, local(0x13u), 1u, 1);
        call(0x108338u, 0x10833du, 0xb1f00u);
    }

    void notify_game_mode() {
        push(0xb1f00u, g[esi]);
        at(0xb1f01u); g[esi] = g[eax];
        g[eax] = read(0xb1f03u, 0x4f3218u);
        g[eax] = std::int8_t(read(0xb1f08u, g[eax] + 0xcu, 1));
        at(0xb1f0cu); flags.minus(g[eax], 4u, 4);
        at(0xb1f0fu);
        if (flags.sf == flags.of) {
            at(0xb1f11u); flags.minus(g[eax], 5u, 4);
            at(0xb1f14u);
            if (flags.zf || flags.sf != flags.of) {
                at(0xb1f16u); g[eax] = flags.minus(g[eax], 2u, 4);
                at(0xb1f19u);
                if (!flags.zf) {
                    at(0xb1f1bu); g[eax] = flags.minus(g[eax], 2u, 4);
                    at(0xb1f1eu);
                    if (!flags.zf) mark_local_weapon_used();
                }
            }
        }
        at(0xb1f72u); g[esi] = state.pop();
        at(0xb1f73u); state.pop();
    }

    bool shot_prepared() {
        const auto prepared = read(0x1085a2u, local(0x13u), 1);
        state.set(eax, prepared, 1);
        at(0x1085a6u); flags.logic(prepared, 1);
        at(0x1085a8u);
        return prepared != 0;
    }

    void finish_fire_state() {
        g[ecx] = read(0x1087aeu, local(0x1c74u));
        at(0x1087b5u); g[eax] = flags.logic(0u, 4);
        flags.minus(read(0x1087b7u, local(0x1c78u), 2), 0u, 2);
        push(0x1087bfu, 0u);
        at(0x1087c1u); g[eax] = !flags.zf;
        at(0x1087c4u); g[eax] = flags.increment(g[eax], 4, false);
        push(0x1087c5u, g[eax]);
        push(0x1087c6u, g[ecx]);
        call(0x1087c7u, 0x1087ccu, 0x10a980u);

        const auto misfired = read(0x1087ccu, local(0x12u), 1);
        state.set(eax, misfired, 1);
        at(0x1087d0u); flags.logic(misfired, 1);
        at(0x1087d2u);
        if (!misfired) {
            g[edx] = read(0x1087d4u, local(0x18u));
            set_byte_flags(0x1087d8u, g[ebp] + g[edx] + 0x1a8u, 2u);
            set_byte_flags(0x1087e0u, g[ebp] + 0x16cu, 1u);
            at(0x1087e7u); g[eax] = g[ebp] + g[edx] + 0x1a8u;
            g[eax] = std::int16_t(read(0x1087eeu, g[esi] + 0x36u, 2));
            push(0x1087f2u, 1u);
            at(0x1087f4u); g[ecx] = g[edi];
            call(0x1087f6u, 0x1087fbu, 0xc1c60u);
        }

        at(0x1087fbu); flags.minus(g[edi], no_datum, 4);
        at(0x1087feu);
        if (!flags.zf) {
            g[ebx] = read(0x108800u, local(0x3cu));
            at(0x108804u); flags.minus(g[ebx], no_datum, 4);
            at(0x108807u);
            if (!flags.zf) {
                at(0x108809u); g[ecx] = g[edi];
                call(0x10880bu, 0x108810u, 0xc95e0u);
                at(0x108810u); flags.minus(g[eax], no_datum, 4);
                push(0x108813u, g[ebx]);
                at(0x108814u);
                if (!flags.zf) g[edi] = g[eax];
                call(0x108817u, 0x10881cu, 0xd2920u);
                g[edi] = read(0x10881cu, local(0x24u));
            }
        }

        g[eax] = read(0x108820u, local(0x14u));
        flags.minus(read(0x108824u, g[eax] + 0x292u, 2), 3u, 2);
        at(0x10882cu);
        if (flags.zf) {
            flags.minus(read(0x10882eu, local(0x1c78u), 2), 1u, 2);
            at(0x108837u);
            if (flags.zf) set_byte_flags(0x108839u, g[ebp] + 0x16cu, 8u);
        }
    }

    void apply_owner_feedback() {
        at(0x108840u); flags.minus(g[edi], no_datum, 4);
        at(0x108843u);
        if (flags.zf) return;

        if (has_owner_effect()) trigger_owner_effect();
        push(0x1088e1u, 1u);
        at(0x1088e3u); g[eax] = g[edi];
        call(0x1088e5u, 0x1088eau, 0xcabc0u);
    }

    void publish_target_effect() {
        g[ecx] = read(0xd2920u, 0x4ecbd0u);
        g[edx] = read(0xd2926u, g[ecx] + 0x44u);
        at(0xd2929u); g[esp] = flags.minus(g[esp], 0xa0u, 4);
        at(0xd292fu); g[eax] = g[edi];
        at(0xd2931u); g[eax] = flags.logic(g[eax] & 0xffffu, 4);
        push(0xd2936u, g[ebp]);
        g[ebp] = read(0xd2937u, local(0xa8u));
        at(0xd293eu); g[eax] *= 3u;
        push(0xd2941u, g[esi]);
        g[esi] = read(0xd2942u, g[edx] + g[eax] * 4u + 8u);
        g[eax] = read(0xd2946u, 0x4f3218u);
        flags.minus(read(0xd294bu, g[eax] + 0xcu, 1), 4u, 1);
        at(0xd294fu);
        if (flags.zf) {
            if (publish_player_target_effect()) return;
        } else {
            publish_local_target_effect();
        }
        finish_target_effect(0xd2ac2u, 0xd2ac4u, 0xd2acau);
    }

    void publish_owner_state() {
        g[eax] = read(0x1d23e0u, 0x5020a8u);
        state.set(ecx, read(0x1d23e5u, g[eax] + 1u, 1), 1);
        at(0x1d23e8u); g[esp] = flags.minus(g[esp], 0x20u, 4);
        at(0x1d23ebu); flags.logic(g[ecx], 1);
        at(0x1d23edu);
        if (!flags.zf && admits_owner_state()) {
            if (advance_owner_state()) return;
            at(0x1d24feu); g[esi] = state.pop();
            at(0x1d24ffu); g[ebp] = state.pop();
        }
        at(0x1d2500u); g[esp] = flags.plus(g[esp], 0x20u, 4);
        at(0x1d2503u); state.pop();
    }

    void notify_owner_fired() {
        push(0xc1c60u, g[ecx]);
        push(0xc1c61u, g[ebx]);
        push(0xc1c62u, g[edi]);
        at(0xc1c63u); g[edi] = g[ecx];
        at(0xc1c65u); flags.minus(g[edi], no_datum, 4);
        at(0xc1c68u); g[ebx] = g[eax];
        at(0xc1c6au);
        if (!flags.zf) {
            g[ecx] = read(0xc1c6cu, 0x4ecbd0u);
            g[edx] = read(0xc1c72u, g[ecx] + 0x44u);
            at(0xc1c75u); g[eax] = g[edi];
            at(0xc1c77u); g[eax] = flags.logic(g[eax] & 0xffffu, 4);
            at(0xc1c7cu); g[eax] *= 3u;
            at(0xc1c7fu); g[ecx] = 1u;
            write(0xc1c84u, local(8u), 1u);
            state.set(ecx, read(0xc1c88u, g[edx] + 4u * g[eax] + 3u, 1), 1);
            g[eax] = read(0xc1c8cu, local(8u));
            at(0xc1c90u); g[eax] = flags.shift(g[eax], state.reg(ecx, 1), 4);
            at(0xc1c92u); flags.logic(g[eax] & 3u, 1);
            at(0xc1c94u);
            if (!flags.zf) {
                g[edx] = read(0xc1c96u, local(0x10u));
                call(0xc1c9au, 0xc1c9fu, 0x1d23e0u);
            }
        }
        at(0xc1c9fu); g[edi] = state.pop();
        at(0xc1ca0u); flags.minus(g[ebx], 2u, 4);
        at(0xc1ca3u); g[ebx] = state.pop();
        at(0xc1ca4u);
        if (flags.zf) {
            g[ecx] = read(0xc1ca6u, 0x51df54u);
            g[edx] = read(0xc1cacu, g[ecx] + 8u);
            g[eax] = read(0xc1cafu, 0x4eabc4u);
            write(0xc1cb4u, g[eax] + 0x14u, g[edx]);
        }
        at(0xc1cb7u); g[ecx] = state.pop();
        at(0xc1cb8u); state.pop(); g[esp] += 4u;
    }

    void resolve_effect_owner() {
        constexpr std::uint32_t parent_offset = 0x24cu;
        g[edx] = read(0xc95e0u, 0x4ecbd0u);
        g[edx] = read(0xc95e6u, g[edx] + 0x44u);
        at(0xc95e9u); g[ecx] = flags.logic(g[ecx] & 0xffffu, 4);
        at(0xc95efu); g[ecx] *= 3u;
        g[ecx] = read(0xc95f2u, g[edx] + 4u * g[ecx] + 8u);
        at(0xc95f6u); g[ecx] = flags.plus(g[ecx], parent_offset, 4);
        push(0xc95fcu, g[esi]);
        g[esi] = read(0xc95fdu, g[ecx]);
        at(0xc95ffu); g[eax] = flags.logic(no_datum, 4);
        at(0xc9602u); flags.minus(g[esi], no_datum, 4);
        at(0xc9605u);
        if (!flags.zf) {
            at(0xc9607u);
            do {
                g[eax] = read(0xc9610u, g[ecx]);
                at(0xc9612u); g[ecx] = g[eax];
                at(0xc9614u); g[ecx] = flags.logic(g[ecx] & 0xffffu, 4);
                at(0xc961au); g[ecx] *= 3u;
                g[ecx] = read(0xc961du, g[edx] + 4u * g[ecx] + 8u);
                g[esi] = read(0xc9621u, g[ecx] + parent_offset);
                at(0xc9627u); g[ecx] = flags.plus(g[ecx], parent_offset, 4);
                at(0xc962du); flags.minus(g[esi], no_datum, 4);
                at(0xc9630u);
            } while (!flags.zf);
        }
        at(0xc9632u); g[esi] = state.pop();
        at(0xc9633u); state.pop();
    }

    void resolve_overheat() {
        using namespace physics_step_detail;
        const auto definition = read(0x1088eau, local(0x14u));
        g[edx] = definition;
        x[0] = scalar(0x1088eeu, g[ebp] + 0x180u);
        flags.scalar_compare(x[0], scalar(0x1088f6u, definition + 0x158u), false);
        at(0x1088fdu);
        if (!(flags.cf || flags.zf)) {
            const auto random_seed = read(0x1088ffu, 0x4f3cd8u);
            g[ecx] = random_seed;
            g[eax] = read(0x108905u, random_seed);
            at(0x108907u); g[eax] = flags.product(g[eax], 0x19660du);
            at(0x10890du); g[eax] = flags.plus(g[eax], 0x3c6ef35fu, 4);
            write(0x108912u, random_seed, g[eax]);
            at(0x108914u); g[eax] = flags.right(g[eax], 16u, 4, false);
            at(0x108917u); flags.logic(g[eax], 4);
            write(0x108919u, local(0x40u), g[eax]);
            state.fp.push(static_cast<long double>(si(read(0x10891du, local(0x40u)))));
            state.fp.status &= ~0x200u;
            at(0x108921u);
            if (flags.sf != flags.of)
                state.fp.st(0) = add(state.fp.st(0), ext(f(read(0x108923u, 0x46a0c8u))));
            state.fp.st(0) = mul(state.fp.st(0), ext(f(read(0x108929u, 0x46a160u))));
            state.fp.push(ext(f(read(0x10892fu, definition + 0x15cu))));
            state.fp.status &= ~0x200u;
            at(0x108935u); state.compare_and_pop(state.fp.st(1));
            at(0x108937u); state.fp.status &= ~0x200u; state.fp.pop();
            at(0x108939u);
            if (!(flags.cf || flags.zf)) {
                g[edi] = read(0x10893bu, local(0x1c74u));
                at(0x108942u); g[esi] = g[edi];
                call(0x108944u, 0x108949u, 0x109100u);
                g[esi] = read(0x108949u, local(0x50u));
                at(0x10894du);
                return;
            }
        }
        g[edi] = read(0x10894fu, local(0x1c74u));
    }

    void advance_weapon_age() {
        g[edx] = read(0x106e80u, 0x4ecbd0u);
        g[ecx] = read(0x106e86u, g[edx] + 0x44u);
        at(0x106e89u); g[eax] = g[ebx];
        at(0x106e8bu); g[eax] = flags.logic(g[eax] & 0xffffu, 4);
        at(0x106e90u); g[eax] *= 3u;
        push(0x106e93u, g[esi]);
        g[esi] = read(0x106e94u, g[ecx] + 4u * g[eax] + 8u);
        g[eax] = read(0x106e98u, g[esi]);
        g[ecx] = read(0x106e9au, 0x4f0414u);
        at(0x106ea0u); g[eax] = flags.logic(g[eax] & 0xffffu, 4);
        at(0x106ea5u); g[eax] = flags.shift(g[eax], 4u, 4);
        push(0x106ea8u, g[edi]);
        g[edi] = read(0x106ea9u, g[eax] + g[ecx] + 8u);
        state.set(ecx, read(0x106eadu, g[esi] + 0x12cu, 1), 1);
        at(0x106eb3u); state.set(eax, flags.logic(0u, 1), 1);
        at(0x106eb5u); flags.logic(g[ecx] & 1u, 1);
        at(0x106eb8u);
        if (!flags.zf) check_owner_age_policy();
        state.set(ecx, read(0x106ee6u, g[esi] + 0x12cu, 1), 1);
        at(0x106eecu); state.set(ecx, flags.right(state.reg(ecx, 1), 3u, 1, false), 1);
        at(0x106eefu); flags.logic(g[ecx] & 1u, 1);
        at(0x106ef2u);
        if (!flags.zf) apply_age_increment();
        at(0x106f46u); g[edi] = state.pop();
        at(0x106f47u); g[esi] = state.pop();
        at(0x106f48u); state.pop();
    }

    void detonate_weapon() {
        g[eax] = read(0x109100u, 0x4f3218u);
        flags.minus(read(0x109105u, g[eax] + 0xcu, 1), 4u, 1);
        at(0x109109u);
        if (!flags.zf) {
            g[edx] = read(0x10910bu, 0x4ecbd0u);
            at(0x109111u); g[eax] = g[esi];
            at(0x109113u); g[eax] = flags.logic(g[eax] & 0xffffu, 4);
            at(0x109118u); g[ecx] = g[eax] * 3u;
            g[eax] = read(0x10911bu, g[edx] + 0x44u);
            g[ecx] = read(0x10911eu, g[eax] + 4u * g[ecx] + 8u);
            g[edx] = read(0x109122u, g[ecx]);
            g[eax] = read(0x109124u, 0x4f0414u);
            at(0x109129u); g[edx] = flags.logic(g[edx] & 0xffffu, 4);
            push(0x10912fu, 0u);
            at(0x109131u); g[edx] = flags.shift(g[edx], 4u, 4);
            g[ecx] = read(0x109134u, g[edx] + g[eax] + 8u);
            g[eax] = read(0x109138u, g[ecx] + 0x180u);
            push(0x10913eu, 0u);
            push(0x109140u, no_datum);
            at(0x109142u); g[ecx] = g[esi];
            call(0x109144u, 0x109149u, 0x108a70u);
            push(0x109149u, g[esi]);
            call(0x10914au, 0x10914fu, 0xba570u);
        }
        at(0x10914fu); state.pop();
    }

    bool needs_marker_fanout() {
        g[eax] = read(0x108956u, local(0x18u));
        write(0x10895au, g[ebp] + g[eax] + 0x1a4u, 0u, 1);
        g[ecx] = read(0x108962u, g[esi]);
        at(0x108964u); g[ecx] = flags.right(g[ecx], 12u, 4, false);
        at(0x108967u); flags.logic(g[ecx] & 1u, 1);
        at(0x10896au);
        return !flags.zf;
    }

    void select_firing_marker() {
        at(0x106be0u); g[eax] = flags.logic(0u, 4);
        at(0x106be2u); flags.logic(g[ecx], 4);
        at(0x106be4u);
        if (flags.sf == flags.of) {
            at(0x106be6u); flags.minus(g[ecx], 2u, 4);
            at(0x106be9u);
            if (flags.sf != flags.of) read_barrel_marker();
        }
        at(0x106c4fu); state.pop();
    }

    void publish_marker_effect() {
        g[ecx] = read(0x108970u, local(0x48u));
        at(0x108974u); g[edx] = g[edi];
        call(0x108976u, 0x10897bu, 0x106be0u);
        at(0x10897bu); g[esi] = g[eax];
        at(0x10897du); g[eax] = g[edi];
        call(0x10897fu, 0x108984u, 0x106f90u);
        push(0x108984u, 64u);
        push(0x108986u, g[esi]);
        push(0x108987u, g[eax]);
        at(0x108988u); state.set(ecx, flags.logic(0u, 1), 1);
        at(0x10898au); g[ebx] = local(0x7cu);
        call(0x10898eu, 0x108993u, 0xbad60u);
        at(0x108993u); g[ecx] = std::int16_t(g[eax]);
        at(0x108996u); flags.minus(g[ecx], 1u, 4);
        at(0x108999u);
        if (flags.sf != flags.of) {
            leave(0x108a58u);
            return;
        }

        g[edx] = read(0x10899fu, local(0x18u));
        g[eax] = read(0x1089a3u, g[ebp] + g[edx] + 0x1d2u, 1);
        at(0x1089abu); g[edx] = 0u;
        at(0x1089acu); state.quotient(g[ecx], true);
        at(0x1089aeu); g[eax] = g[edi];
        at(0x1089b0u); g[ebx] = g[edx];
        call(0x1089b2u, 0x1089b7u, 0x106f90u);
        at(0x1089b7u); g[ecx] = g[ebx];
        at(0x1089b9u); g[ecx] = flags.product(g[ecx], 0x70u);
        write(0x1089bcu, local(0x6cu), g[esi]);

        at(0x1089c0u); g[edx] = local(0xd0u + g[ecx]);
        g[esi] = read(0x1089c7u, g[edx]);
        write(0x1089c9u, local(0x54u), g[esi]);
        g[esi] = read(0x1089cdu, g[edx] + 4u);
        g[edx] = read(0x1089d0u, g[edx] + 8u);
        write(0x1089d3u, local(0x5cu), g[edx]);
        x[0] = scalar(0x1089d7u, local(0x28u));
        at(0x1089ddu); g[edx] = local(0xacu + g[ecx]);
        g[ecx] = std::int16_t(read(0x1089e4u, local(0x70u + g[ecx]), 2));
        push(0x1089e9u, 0u);
        write(0x1089ebu, local(0x5cu), g[esi]);
        g[esi] = read(0x1089efu, g[edx]);
        push(0x1089f1u, 0u);
        write(0x1089f3u, local(0x68u), g[esi]);
        g[esi] = read(0x1089f7u, g[edx] + 4u);
        g[edx] = read(0x1089fau, g[edx] + 8u);
        push(0x1089fdu, 0u);
        write(0x1089ffu, local(0x74u), g[edx]);
        g[edx] = read(0x108a03u, local(0x2cu));
        push(0x108a07u, g[edx]);
        at(0x108a08u); g[edx] = local(0x64u);
        push(0x108a0cu, g[edx]);
        g[edx] = read(0x108a0du, local(0x4cu));
        push(0x108a11u, 1u);
        push(0x108a13u, g[ecx]);
        push(0x108a14u, g[eax]);
        push(0x108a15u, g[edx]);
        at(0x108a16u); g[edx] = flags.logic(0u, 4);
        write(0x108a18u, local(0x88u), g[esi]);
        call(0x108a1fu, 0x108a24u, 0x179800u);
        leave(0x108a24u);
    }

    void publish_firing_effect() {
        g[ecx] = read(0x108a31u, local(0x28u));
        const auto runtime_barrel = g[ebp] + g[eax] + 0x1d4u;
        g[edx] = read(0x108a35u, runtime_barrel);
        at(0x108a3cu); g[ebp] = runtime_barrel;
        g[eax] = read(0x108a43u, local(0x20u));
        push(0x108a47u, g[eax]);
        g[eax] = read(0x108a48u, local(0x3cu));
        push(0x108a4cu, g[ecx]);
        push(0x108a4du, g[edx]);
        at(0x108a4eu); g[ecx] = g[edi];
        call(0x108a50u, 0x108a55u, 0x108a70u);
        write(0x108a55u, g[ebp], g[eax]);
    }

    void leave(std::uint32_t site) {
        at(site++); g[edi] = state.pop();
        at(site++); g[esi] = state.pop();
        at(site++); g[ebp] = state.pop();
        at(site++); g[ebx] = state.pop();
        at(site); g[esp] = flags.plus(g[esp], 0x1c60u, 4);
        at(site + 6u); state.pop(); g[esp] += 8u;
    }

private:
    bool admits_owner_state() {
        at(0x1d23f3u); flags.minus(g[edi], no_datum, 4);
        at(0x1d23f6u);
        if (flags.zf) return false;
        at(0x1d23fcu); flags.logic(g[ebx], 4);
        at(0x1d23feu);
        return !flags.zf && flags.sf == flags.of;
    }

    bool advance_owner_state() {
        at(0x1d2404u); g[eax] = g[edi];
        at(0x1d2406u); g[eax] = flags.logic(g[eax] & 0xffffu, 4);
        at(0x1d240bu); g[ecx] = g[eax] * 3u;
        g[eax] = read(0x1d240eu, 0x4ecbd0u);
        g[eax] = read(0x1d2413u, g[eax] + 0x44u);
        g[eax] = read(0x1d2416u, g[eax] + g[ecx] * 4u + 8u);
        push(0x1d241au, g[ebp]);
        g[ebp] = std::int16_t(read(0x1d241bu, g[eax] + 0x13au, 2));
        at(0x1d2422u); flags.minus(g[edx], g[ebp], 4);
        push(0x1d2424u, g[esi]);
        g[esi] = read(0x1d2425u, 0x51df54u);
        g[ecx] = read(0x1d242bu, g[esi] + 8u);
        at(0x1d242eu);
        if ((flags.zf || flags.sf != flags.of) && !owner_state_interval_elapsed()) return false;

        at(0x1d2458u); g[esi] = flags.logic(0u, 4);
        write(0x1d245au, local(0x14u), 0u);
        write(0x1d245eu, local(0x18u), 0u);
        write(0x1d2462u, local(0x1cu), 0u);
        write(0x1d2466u, g[eax] + 0x144u, g[ecx]);
        state.set(ecx, read(0x1d246cu, g[eax] + 0xaau, 1), 1);
        at(0x1d2472u); flags.minus(g[ecx], 1u, 1);
        write(0x1d2475u, local(0x20u), 0u);
        write(0x1d2479u, local(0x10u), g[edx], 2);
        write(0x1d247eu, local(0x12u), g[ebx], 2);
        write(0x1d2483u, local(0x24u), 0u);
        write(0x1d2487u, g[eax] + 0x13au, g[edx], 2);
        at(0x1d248eu);
        if (flags.zf) return notify_owner_state_children();

        at(0x1d24e4u); flags.logic(g[ecx], 1);
        at(0x1d24e6u);
        if (flags.zf) {
            g[edx] = read(0x1d24e8u, g[eax] + 0x12cu);
            at(0x1d24eeu); g[ecx] = local(0x10u);
            push(0x1d24f2u, g[ecx]);
            push(0x1d24f3u, 1u);
            push(0x1d24f5u, 3u);
            push(0x1d24f7u, g[edi]);
            push(0x1d24f8u, g[edx]);
            call(0x1d24f9u, 0x1d24feu, 0x203d80u);
        }
        return false;
    }

    bool owner_state_interval_elapsed() {
        using physics_step_detail::ext;
        using physics_step_detail::f;
        using physics_step_detail::u;
        g[esi] = std::int16_t(read(0x1d2430u, g[esi] + 2u, 2));
        at(0x1d2434u); x[0] = _mm_cvtsi32_ss(x[0], physics_step_detail::si(g[esi]));
        write(0x1d2438u, local(8u), u(_mm_cvtss_f32(x[0])));
        auto &fp = state.fp;
        fp.push(ext(f(read(0x1d243eu, local(8u)))));
        fp.status &= ~0x200u;
        at(0x1d2442u);
        physics_step_detail::w(state.memory, state.observe, 0x1d2442u, local(0xcu), 4,
                               physics_contact_runtime_detail::integer_spill(fp.st(0), fp.status));
        fp.pop();
        g[esi] = read(0x1d2446u, g[eax] + 0x144u);
        g[esi] = flags.plus(g[esi], read(0x1d244cu, local(0xcu)), 4);
        at(0x1d2450u); flags.minus(g[ecx], g[esi], 4);
        at(0x1d2452u);
        return !flags.zf && flags.sf == flags.of;
    }

    bool notify_owner_state_children() {
        g[ecx] = read(0x1d2490u, g[eax] + 0x10u);
        at(0x1d2493u); flags.minus(g[ecx], no_datum, 4);
        at(0x1d2496u);
        if (flags.zf) return false;
        at(0x1d2498u);
        do {
            at(0x1d24a0u); g[eax] = g[ecx];
            at(0x1d24a2u); g[eax] = flags.logic(g[eax] & 0xffffu, 4);
            at(0x1d24a7u); g[edx] = g[eax] * 3u;
            g[eax] = read(0x1d24aau, 0x4ecbd0u);
            g[eax] = read(0x1d24afu, g[eax] + 0x44u);
            g[esi] = read(0x1d24b2u, g[eax] + g[edx] * 4u + 8u);
            state.set(eax, read(0x1d24b6u, g[esi] + 0xaau, 1), 1);
            at(0x1d24bcu); flags.logic(g[eax], 1);
            at(0x1d24beu);
            if (flags.zf) {
                g[eax] = read(0x1d24c0u, g[esi] + 0x12cu);
                at(0x1d24c6u); g[edx] = local(0x10u);
                push(0x1d24cau, g[edx]);
                push(0x1d24cbu, 1u);
                push(0x1d24cdu, 3u);
                push(0x1d24cfu, g[ecx]);
                push(0x1d24d0u, g[eax]);
                call(0x1d24d1u, 0x1d24d6u, 0x203d80u);
            }
            g[ecx] = read(0x1d24d6u, g[esi] + 0xcu);
            at(0x1d24d9u); flags.minus(g[ecx], no_datum, 4);
            at(0x1d24dcu);
        } while (!flags.zf);
        at(0x1d24deu); g[esi] = state.pop();
        at(0x1d24dfu); g[ebp] = state.pop();
        at(0x1d24e0u); g[esp] = flags.plus(g[esp], 0x20u, 4);
        at(0x1d24e3u); state.pop();
        return true;
    }

    void finish_target_effect(std::uint32_t pop, std::uint32_t release, std::uint32_t ret) {
        at(pop); g[esi] = state.pop();
        at(pop + 1u); g[ebp] = state.pop();
        at(release); g[esp] = flags.plus(g[esp], 0xa0u, 4);
        at(ret); state.pop(); g[esp] += 4u;
    }

    bool publish_player_target_effect() {
        using physics_step_detail::u;
        push(0xd2955u, 3u);
        at(0xd2957u); g[eax] = g[edi];
        call(0xd2959u, 0xd295eu, 0xbcdf0u);
        at(0xd295eu); flags.logic(g[eax], 4);
        at(0xd2960u);
        if (flags.zf) return false;
        g[eax] = read(0xd2966u, g[eax] + 0x13cu);
        at(0xd296cu); flags.minus(g[eax], no_datum, 4);
        at(0xd296fu);
        if (flags.zf) return false;
        push(0xd2975u, 3u);
        at(0xd2977u); g[eax] = g[edi];
        call(0xd2979u, 0xd297eu, 0xbcdf0u);
        at(0xd297eu); g[ecx] = flags.logic(no_datum, 4);
        at(0xd2981u); flags.logic(g[eax], 4);
        at(0xd2983u);
        if (!flags.zf) g[ecx] = read(0xd2985u, g[eax] + 0x13cu);
        g[edx] = read(0xd298bu, 0x4f54f4u);
        g[eax] = read(0xd2991u, g[edx] + 0x44u);
        at(0xd2994u); g[ecx] = flags.logic(g[ecx] & 0xffffu, 4);
        at(0xd299au); g[ecx] = flags.product(g[ecx], 0x21cu);
        g[eax] = std::int16_t(read(0xd29a0u, g[eax] + g[ecx] + 0x28u, 2));
        at(0xd29a5u); flags.minus(g[eax], no_datum, 4);
        at(0xd29a8u);
        if (flags.zf) return false;

        at(0xd29aeu); x[0] = _mm_setzero_ps();
        at(0xd29b1u); g[ecx] = flags.logic(0u, 4);
        write(0xd29b3u, local(0xcu), g[ecx]);
        push(0xd29b7u, g[ecx]);
        push(0xd29b8u, 0x3f800000u);
        push(0xd29bdu, 0x3f800000u);
        write(0xd29c2u, local(0x1cu), g[ecx]);
        at(0xd29c6u); g[edx] = local(0x14u);
        push(0xd29cau, g[edx]);
        at(0xd29cbu); g[ecx] = local(0x24u);
        at(0xd29cfu); x[1] = x[0];
        x[1] = _mm_sub_ss(x[1], scalar(0xd29d2u, g[esi] + 0x168u));
        push(0xd29dau, g[ecx]);
        write(0xd29dbu, local(0x1cu), u(_mm_cvtss_f32(x[1])));
        at(0xd29e1u); x[1] = x[0];
        x[1] = _mm_sub_ss(x[1], scalar(0xd29e4u, g[esi] + 0x16cu));
        x[0] = _mm_sub_ss(x[0], scalar(0xd29ecu, g[esi] + 0x170u));
        push(0xd29f4u, g[ebp]);
        push(0xd29f5u, g[eax]);
        write(0xd29f6u, local(0x30u), no_datum);
        write(0xd29feu, local(0x34u), no_datum);
        write(0xd2a06u, local(0x38u), 0xffffu, 2);
        write(0xd2a0du, local(0x3au), 0u, 2);
        write(0xd2a14u, local(0x28u), u(_mm_cvtss_f32(x[1])));
        write(0xd2a1au, local(0x2cu), u(_mm_cvtss_f32(x[0])));
        call(0xd2a20u, 0xd2a25u, 0x156840u);
        finish_target_effect(0xd2a25u, 0xd2a27u, 0xd2a2du);
        return true;
    }

    void publish_local_target_effect() {
        using physics_step_detail::u;
        push(0xd2a30u, g[ebp]);
        at(0xd2a31u); g[edx] = local(0x24u);
        write(0xd2a35u, local(0xa0u), 0xffffu, 2);
        call(0xd2a3fu, 0xd2a44u, 0xd8bb0u);
        g[ecx] = read(0xd2a44u, local(0x24u));
        at(0xd2a48u); x[0] = _mm_setzero_ps();
        at(0xd2a4bu); g[ecx] = flags.logic(g[ecx] | 8u, 4);
        at(0xd2a4eu); g[eax] = g[esi] + 0x30u;
        write(0xd2a51u, local(0x24u), g[ecx]);
        at(0xd2a55u); g[edx] = g[eax];
        g[ecx] = read(0xd2a57u, g[edx]);
        push(0xd2a59u, 0u);
        write(0xd2a5bu, local(0x54u), g[ecx]);
        g[ecx] = read(0xd2a5fu, g[edx] + 4u);
        g[edx] = read(0xd2a62u, g[edx] + 8u);
        push(0xd2a65u, no_datum);
        push(0xd2a67u, no_datum);
        write(0xd2a69u, local(0x60u), g[ecx]);
        g[ecx] = read(0xd2a6du, g[eax]);
        at(0xd2a6fu); x[1] = x[0];
        x[1] = _mm_sub_ss(x[1], scalar(0xd2a72u, g[esi] + 0x168u));
        push(0xd2a7au, no_datum);
        write(0xd2a7cu, local(0x6cu), u(_mm_cvtss_f32(x[1])));
        write(0xd2a82u, local(0x68u), g[edx]);
        g[edx] = read(0xd2a86u, g[eax] + 4u);
        g[eax] = read(0xd2a89u, g[eax] + 8u);
        write(0xd2a8cu, local(0x54u), g[ecx]);
        at(0xd2a90u); x[1] = x[0];
        x[1] = _mm_sub_ss(x[1], scalar(0xd2a93u, g[esi] + 0x16cu));
        x[0] = _mm_sub_ss(x[0], scalar(0xd2a9bu, g[esi] + 0x170u));
        push(0xd2aa3u, g[edi]);
        at(0xd2aa4u); g[ecx] = local(0x34u);
        push(0xd2aa8u, g[ecx]);
        write(0xd2aa9u, local(0x78u), u(_mm_cvtss_f32(x[1])));
        write(0xd2aafu, local(0x7cu), u(_mm_cvtss_f32(x[0])));
        write(0xd2ab5u, local(0x60u), g[edx]);
        write(0xd2ab9u, local(0x64u), g[eax]);
        call(0xd2abdu, 0xd2ac2u, 0xda0d0u);
    }

    void read_barrel_marker() {
        at(0x106bebu); g[edx] = flags.logic(g[edx] & 0xffffu, 4);
        at(0x106bf1u); g[eax] = g[edx];
        g[edx] = read(0x106bf3u, 0x4ecbd0u);
        g[edx] = read(0x106bf9u, g[edx] + 0x44u);
        at(0x106bfcu); g[eax] *= 3u;
        g[eax] = read(0x106bffu, g[edx] + 4u * g[eax] + 8u);
        g[edx] = read(0x106c03u, g[eax]);
        g[eax] = read(0x106c05u, 0x4f0414u);
        at(0x106c0au); g[edx] = flags.logic(g[edx] & 0xffffu, 4);
        at(0x106c10u); g[edx] = flags.shift(g[edx], 4u, 4);
        g[edx] = read(0x106c13u, g[eax] + g[edx] + 8u);

        at(0x106c17u); g[eax] = g[ecx];
        at(0x106c19u); g[eax] = flags.minus(0u, g[eax], 4);
        at(0x106c1bu); g[eax] = flags.borrow(g[eax], g[eax], 4);
        at(0x106c1du); g[eax] = flags.logic(g[eax] & 0x2000001u, 4);
        push(0x106c22u, g[esi]);
        g[esi] = read(0x106c23u, g[edx] + 0x2d0u);
        at(0x106c29u); g[eax] = flags.plus(g[eax], 0xf0000dbu, 4);
        at(0x106c2eu); flags.minus(g[ecx], g[esi], 4);
        at(0x106c30u);
        if (flags.sf != flags.of) {
            g[esi] = read(0x106c32u, g[edx] + 0x2d4u);
            at(0x106c38u); g[ecx] = flags.product(g[ecx], 0xecu);
            at(0x106c3eu); g[ecx] = flags.plus(g[ecx], g[esi], 4);
            g[ecx] = read(0x106c40u, g[ecx] + 0x30u);
            at(0x106c43u); flags.logic(g[ecx], 4);
            at(0x106c45u);
            if (!flags.zf) {
                at(0x106c47u); flags.minus(g[ecx], no_datum, 4);
                at(0x106c4au);
                if (!flags.zf) {
                    at(0x106c4cu); g[eax] = g[ecx];
                }
            }
        }
        at(0x106c4eu); g[esi] = state.pop();
    }

    void check_owner_age_policy() {
        g[ecx] = read(0x106ebau, g[esi] + 0x154u);
        at(0x106ec0u); flags.minus(g[ecx], no_datum, 4);
        at(0x106ec3u);
        if (flags.zf) return;
        g[edx] = read(0x106ec5u, g[edx] + 0x44u);
        at(0x106ec8u); g[ecx] = flags.logic(g[ecx] & 0xffffu, 4);
        at(0x106eceu); g[ecx] *= 3u;
        g[ecx] = read(0x106ed1u, g[edx] + 4u * g[ecx] + 8u);
        g[ecx] = read(0x106ed5u, g[ecx] + 0x13cu);
        at(0x106edbu); flags.minus(g[ecx], no_datum, 4);
        at(0x106edeu);
        if (!flags.zf) {
            push(0x106ee0u, g[ecx]);
            call(0x106ee1u, 0x106ee6u, 0x15c7f0u);
        }
    }

    void apply_age_increment() {
        using physics_step_detail::u;
        x[1] = scalar(0x106ef4u, 0x46a0d0u);
        flags.scalar_compare(x[1], scalar(0x106efcu, g[esi] + 0x184u), false);
        at(0x106f03u);
        if (flags.cf || flags.zf) return;
        at(0x106f05u); flags.logic(g[eax] & 0xffu, 1);
        at(0x106f07u);
        if (!flags.zf) return;

        x[0] = native_world_leaves_detail::ordered_add_ss(x[0], scalar(0x106f09u, g[esi] + 0x184u));
        at(0x106f11u); flags.scalar_compare(x[0], x[1], false);
        write(0x106f14u, g[esi] + 0x184u, u(_mm_cvtss_f32(x[0])));
        at(0x106f1cu);
        if (flags.cf) return;
        push(0x106f1eu, 0u);
        push(0x106f20u, 0u);
        write(0x106f22u, g[esi] + 0x184u, u(_mm_cvtss_f32(x[1])));
        g[eax] = read(0x106f2au, g[edi] + 0x2fcu);
        push(0x106f30u, no_datum);
        at(0x106f32u); g[ecx] = g[ebx];
        call(0x106f34u, 0x106f39u, 0x108a70u);
        g[eax] = read(0x106f39u, g[edi] + 0x304u);
        at(0x106f3fu); flags.minus(g[eax], no_datum, 4);
        at(0x106f42u);
        if (!flags.zf) write(0x106f44u, g[esi], g[eax]);
    }

    void mark_local_weapon_used() {
        g[edx] = read(0xb1f20u, 0x4ecbd0u);
        at(0xb1f26u); g[eax] = g[esi];
        at(0xb1f28u); g[eax] = flags.logic(g[eax] & 0xffffu, 4);
        at(0xb1f2du); g[ecx] = g[eax] * 3u;
        g[eax] = read(0xb1f30u, g[edx] + 0x44u);
        g[eax] = read(0xb1f33u, g[eax] + 4u * g[ecx] + 8u);
        state.set(ecx, read(0xb1f37u, g[eax] + 0x12cu, 1), 1);
        push(0xb1f3du, g[edi]);
        at(0xb1f3eu); g[edi] = flags.logic(no_datum, 4);
        at(0xb1f41u); flags.logic(g[ecx] & 1u, 1);
        at(0xb1f44u);
        if (!flags.zf) g[edi] = read(0xb1f46u, g[eax] + 0x154u);
        call(0xb1f4cu, 0xb1f51u, 0x107020u);
        at(0xb1f51u); flags.minus(g[edi], no_datum, 4);
        at(0xb1f54u);
        if (!flags.zf) {
            at(0xb1f56u); flags.logic(g[eax], 4);
            at(0xb1f58u);
            if (flags.sf == flags.of) {
                at(0xb1f5au); flags.minus(g[eax], 4u, 4);
                at(0xb1f5du);
                if (flags.sf != flags.of) {
                    at(0xb1f5fu); g[ecx] = g[eax] + 18u;
                    at(0xb1f62u); g[edx] = 1u;
                    at(0xb1f67u); g[edx] = flags.shift(1u, state.reg(ecx, 1), 4);
                    at(0xb1f69u); g[eax] = g[edi];
                    push(0xb1f6bu, g[edx]);
                    call(0xb1f6cu, 0xb1f71u, 0xb1c30u);
                }
            }
        }
        at(0xb1f71u); g[edi] = state.pop();
    }

    bool has_owner_effect() {
        push(0x108849u, 3u);
        at(0x10884bu); g[eax] = g[edi];
        call(0x10884du, 0x108852u, 0xbcdf0u);
        at(0x108852u); flags.logic(g[eax], 4);
        at(0x108854u);
        if (flags.zf) return false;
        flags.minus(read(0x10885au, g[eax] + 0x13cu), no_datum, 4);
        at(0x108861u);
        if (flags.zf) return false;

        push(0x108863u, 3u);
        at(0x108865u); g[eax] = g[edi];
        call(0x108867u, 0x10886cu, 0xbcdf0u);
        at(0x10886cu); g[ecx] = flags.logic(no_datum, 4);
        at(0x10886fu); flags.logic(g[eax], 4);
        at(0x108871u);
        if (!flags.zf) g[ecx] = read(0x108873u, g[eax] + 0x13cu);
        g[edx] = read(0x108879u, 0x4f54f4u);
        g[eax] = read(0x10887fu, g[edx] + 0x44u);
        at(0x108882u); g[ecx] = flags.logic(g[ecx] & 0xffffu, 4);
        at(0x108888u); g[ecx] = flags.product(g[ecx], 0x21cu);
        g[ebx] = std::int16_t(read(0x10888eu, g[eax] + g[ecx] + 0x28u, 2));
        at(0x108893u); flags.minus(g[ebx], no_datum, 4);
        at(0x108896u);
        return !flags.zf;
    }

    void trigger_owner_effect() {
        using physics_step_detail::u;
        g[ecx] = read(0x108898u, local(0x18u));
        state.set(eax, read(0x10889cu, g[esi] + 0xc0u, 2), 2);
        x[0] = scalar(0x1088a3u, g[ebp] + g[ecx] + 0x1c4u);
        call(0x1088acu, 0x1088b1u, 0x17f8a0u);
        x[1] = scalar(0x1088b1u, g[esi] + 0xb4u);
        x[1] = _mm_sub_ss(x[1], scalar(0x1088b9u, g[esi] + 0xb0u));
        at(0x1088c1u); x[1] = _mm_mul_ss(x[1], x[0]);
        x[1] = native_world_leaves_detail::ordered_add_ss(x[1], scalar(0x1088c5u, g[esi] + 0xb0u));
        write(0x1088cdu, local(0x44u), u(_mm_cvtss_f32(x[1])));
        g[edx] = read(0x1088d3u, local(0x44u));
        push(0x1088d7u, g[edx]);
        push(0x1088d8u, 0u);
        at(0x1088dau); g[eax] = g[ebx];
        call(0x1088dcu, 0x1088e1u, 0x18a300u);
    }

    void set_byte_flags(std::uint32_t pc, std::uint32_t address, std::uint32_t mask) {
        const auto value = read(pc, address, 1);
        auto next_flags = flags;
        const auto updated = next_flags.logic(value | mask, 1);
        const SourcePhysicsContactRecordObserver observer = state.observe
            ? SourcePhysicsContactRecordObserver([&](const auto &store) {
                  flags = next_flags;
                  state.observe(store);
              })
            : SourcePhysicsContactRecordObserver{};
        physics_step_detail::w(state.memory, observer, pc, address, 1, updated);
        flags = next_flags;
    }
};

} // namespace halo2::native_tu15_shot_completion
