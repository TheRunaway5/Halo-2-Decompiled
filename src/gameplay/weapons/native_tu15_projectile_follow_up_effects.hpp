#pragma once

#include "physics/runtime/native_tu15_two_bone_solve.hpp"
#include "physics/runtime/physics_world_runtime_internal.hpp"

namespace halo2::native_projectile_follow_up_effects {

enum class Next { scan, emit, complete };

namespace detail {
using physics_world_runtime_detail::WorldState;
using namespace physics_step_detail;

class Frame {
    WorldState &state;
    decltype(WorldState::gp) &gp = state.gp;
    decltype(WorldState::flags) &flags = state.flags;
    static constexpr unsigned eax = 0, ecx = 1, edx = 2, ebx = 3, esp = 4, ebp = 5, esi = 6;

    std::uint32_t local(unsigned offset) const { return gp[esp] + offset; }
    void at(unsigned pc) { state.instruction_literal(pc); }
    std::uint32_t load(unsigned pc, std::uint32_t address, unsigned width = 4) {
        at(pc);
        return r(state.memory, address, width);
    }
    void save(unsigned pc, unsigned offset, std::uint32_t value, unsigned width = 4) {
        at(pc);
        w(state.memory, state.observe, pc, local(offset), width, value);
    }
    void push(unsigned pc, unsigned reg) {
        at(pc);
        native_two_bone_solve::push_word(state, pc, gp[reg]);
    }
    void test(unsigned pc, unsigned reg) { at(pc); flags.logic(state.reg(reg, 1, 0), 1); }
    void test_flag(unsigned shift, unsigned shr_pc, unsigned test_pc, unsigned reg) {
        at(shr_pc); gp[reg] = flags.right(gp[reg], shift, 4, false);
        at(test_pc); flags.logic(gp[reg] & 1u, 1);
    }

public:
    explicit Frame(WorldState &state) : state(state) {}

    void reset_index() {
        at(0x100a20u); gp[ebx] = flags.logic(0u, 4);
        at(0x100a22u);
    }

    bool has_effect() {
        gp[edx] = load(0x100a30u, local(0xe8u) + gp[ebx] * 4u);
        at(0x100a37u); flags.minus(gp[edx], 0xffffffffu, 4);
        at(0x100a3au);
        return !flags.zf;
    }

    Next next_effect() {
        at(0x100b25u); gp[ebx] = flags.increment(gp[ebx], 4, false);
        at(0x100b26u); flags.minus(gp[ebx], 3u, 4);
        at(0x100b29u);
        if (flags.cf) return Next::scan;

        state.set(ecx, load(0x100b2fu, local(0x20u), 1), 1, 0);
        test(0x100b33u, ecx);
        at(0x100b35u);
        if (flags.zf) {
            test(0x100b37u, eax);
            at(0x100b39u);
            if (flags.zf) return Next::complete;
        }
        gp[edx] = load(0x100b3bu, 0x4f3218u);
        flags.minus(load(0x100b41u, gp[edx] + 0xcu, 1), 4u, 1);
        at(0x100b45u);
        if (flags.zf) return Next::complete;
        gp[eax] = load(0x100b47u, local(0x5cu));
        flags.minus(load(0x100b4bu, gp[eax] + 0xd4u), 0xffffffffu, 4);
        at(0x100b52u);
        if (flags.zf) return Next::complete;
        state.set(eax, load(0x100b54u, local(0x1bu), 1), 1, 0);
        test(0x100b58u, eax);
        at(0x100b5au);
        if (!flags.zf) return Next::emit;
        state.set(eax, load(0x100b5cu, local(0x1au), 1), 1, 0);
        test(0x100b60u, eax);
        at(0x100b62u);
        return flags.zf ? Next::complete : Next::emit;
    }

    void prepare_secondary_call() {
        gp[ecx] = load(0x100b64u, local(0x34u));
        gp[edx] = load(0x100b68u, local(0x1cu));
        gp[eax] = load(0x100b6cu, local(0x20u));
        push(0x100b70u, ecx);
        push(0x100b71u, edx);
        push(0x100b72u, eax);
        gp[eax] = load(0x100b73u, local(0x238u));
        at(0x100b7au); gp[edx] = gp[ebp];
        at(0x100b7cu); gp[esi] = local(0x58u);
    }

    bool needs_terminal_effect() {
        gp[ecx] = load(0x100b85u, local(0x5cu));
        gp[eax] = load(0x100b89u, gp[ecx] + 0x12cu);
        at(0x100b8fu); gp[edx] = gp[eax];
        test_flag(5u, 0x100b91u, 0x100b94u, edx);
        at(0x100b97u);
        if (!flags.zf) return false;
        test_flag(4u, 0x100b9du, 0x100ba0u, eax);
        at(0x100ba2u);
        if (!flags.zf) return true;
        flags.minus(load(0x100ba4u, local(0x10u), 2), 3u, 2);
        at(0x100baau);
        return flags.zf;
    }

    void prepare_terminal_effect() {
        gp[eax] = load(0x100bacu, local(0x24u));
        gp[ecx] = load(0x100bb0u, gp[eax] + 0xecu);
        gp[edx] = load(0x100bb6u, 0x4ecbd0u);
        gp[eax] = load(0x100bbcu, gp[edx] + 0x44u);
        save(0x100bbfu, 0x64u, gp[ecx]);
        gp[ecx] = load(0x100bc3u, local(0x2cu));
        gp[eax] = load(0x100bc7u, gp[eax] + gp[ecx] + 8u);
        gp[edx] = load(0x100bcbu, gp[eax] + 0xc8u);
        gp[ecx] = load(0x100bd1u, gp[eax] + 0xc4u);
        save(0x100bd7u, 0x6cu, gp[ecx]);
        gp[ecx] = load(0x100bdbu, local(0x60u));
        save(0x100bdfu, 0x70u, gp[edx]);
        state.set(edx, load(0x100be3u, gp[eax] + 0xc2u, 2), 2, 0);
        gp[eax] = load(0x100beau, gp[ebp]);
        at(0x100bedu); gp[ecx] = flags.logic(gp[ecx] | 4u, 4);
        at(0x100bf0u); flags.minus(gp[eax], 4u, 4);
        save(0x100bf3u, 0x74u, state.reg(edx, 2, 0), 2);
        save(0x100bf8u, 0x60u, gp[ecx]);
        at(0x100bfcu);
        if (flags.zf) {
            at(0x100bfeu); gp[eax] = gp[ecx];
            state.set(ecx, load(0x100c00u, gp[ebp] + 0x46u, 2), 2, 0);
            at(0x100c04u); gp[eax] = flags.logic(gp[eax] | 1u, 4);
            save(0x100c07u, 0x60u, gp[eax]);
            gp[eax] = load(0x100c0bu, gp[ebp] + 0x40u);
            save(0x100c0eu, 0x68u, gp[eax]);
            save(0x100c12u, 0x78u, state.reg(ecx, 2, 0), 2);
        }
        at(0x100c17u); gp[edx] = local(0x60u);
        push(0x100c1bu, edx);
    }
};
} // namespace detail

inline void reset_index(physics_world_runtime_detail::WorldState &state) { detail::Frame(state).reset_index(); }
inline bool has_effect(physics_world_runtime_detail::WorldState &state) { return detail::Frame(state).has_effect(); }
inline Next next_effect(physics_world_runtime_detail::WorldState &state) { return detail::Frame(state).next_effect(); }
inline void prepare_secondary_call(physics_world_runtime_detail::WorldState &state) { detail::Frame(state).prepare_secondary_call(); }
inline bool needs_terminal_effect(physics_world_runtime_detail::WorldState &state) { return detail::Frame(state).needs_terminal_effect(); }
inline void prepare_terminal_effect(physics_world_runtime_detail::WorldState &state) { detail::Frame(state).prepare_terminal_effect(); }

} // namespace halo2::native_projectile_follow_up_effects
