#pragma once

#include "physics/runtime/native_tu15_two_bone_solve.hpp"
#include "physics/runtime/physics_world_runtime_internal.hpp"

namespace halo2::native_projectile_contact_finalization {

namespace detail {
using namespace physics_step_detail;

template<class State>
class Frame {
    struct CounterSites {
        unsigned pool, headers, index, body, minimum, compare, branch;
        unsigned first_pop, write, last_pop, release, ret;
    };

    State &state;
    decltype(State::gp) &gp = state.gp;
    decltype(State::flags) &flags = state.flags;
    static constexpr unsigned eax = 0, ecx = 1, edx = 2, ebx = 3, esp = 4, ebp = 5, esi = 6, edi = 7;

    std::uint32_t local(unsigned offset) const { return gp[esp] + offset; }
    void at(unsigned pc) { state.instruction_literal(pc); }
    std::uint32_t load(unsigned pc, std::uint32_t address, unsigned width = 4) {
        at(pc);
        return r(state.memory, address, width);
    }
    void push(unsigned pc, std::uint32_t value) {
        at(pc);
        native_two_bone_solve::push_word(state, pc, value);
    }
    void pop(unsigned pc, unsigned reg) { at(pc); gp[reg] = state.pop(); }

    void release_caller(unsigned pop_ebx, unsigned release, unsigned ret) {
        pop(pop_ebx, ebx);
        at(release); gp[esp] = flags.plus(gp[esp], 0x218u, 4);
        at(ret); state.pop(); gp[esp] += 20u;
    }

    void release_contact() {
        pop(0x100cf6u, edi);
        pop(0x100cf7u, esi);
        pop(0x100cf8u, ebp);
        release_caller(0x100cf9u, 0x100cfau, 0x100d00u);
    }

    bool raise_counter(unsigned minimum, const CounterSites &site) {
        gp[eax] = load(site.pool, 0x4ecbd0u);
        gp[ecx] = load(site.headers, gp[eax] + 0x44u);
        gp[edx] = load(site.index, local(0x2cu));
        gp[eax] = load(site.body, gp[ecx] + gp[edx] + 8u);
        at(site.minimum); gp[ecx] = minimum;
        flags.minus(load(site.compare, gp[eax] + 0x130u, 2), minimum, 2);
        at(site.branch);
        if (flags.sf == flags.of) return false;
        pop(site.first_pop, edi);
        pop(site.first_pop + 1u, esi);
        pop(site.first_pop + 2u, ebp);
        at(site.write);
        w(state.memory, state.observe, site.write, gp[eax] + 0x130u, 2, gp[ecx]);
        release_caller(site.last_pop, site.release, site.ret);
        return true;
    }

    bool attached() {
        gp[eax] = load(0x100c9eu, 0x4f3218u);
        flags.minus(load(0x100ca3u, gp[eax] + 0xcu, 1), 4u, 1);
        at(0x100ca7u);
        if (!flags.zf) return false;
        gp[ecx] = load(0x100ca9u, 0x4ecbd0u);
        gp[edx] = load(0x100cafu, gp[ecx] + 0x44u);
        gp[eax] = load(0x100cb2u, local(0x2cu));
        gp[ecx] = load(0x100cb6u, gp[edx] + gp[eax] + 8u);
        flags.minus(load(0x100cbau, gp[ecx] + 0xd4u), 0xffffffffu, 4);
        at(0x100cc1u); state.set(eax, !flags.zf, 1, 0);
        at(0x100cc4u); flags.logic(state.reg(eax, 1, 0), 1);
        at(0x100cc6u);
        return !flags.zf;
    }

    template<class Attach>
    void attach_to_contact(Attach &attach) {
        flags.minus(load(0x100cc8u, gp[ebp]), 4u, 4);
        at(0x100cccu);
        if (flags.zf) {
            gp[eax] = load(0x100cceu, gp[ebp] + 0x40u);
            at(0x100cd1u);
        } else {
            at(0x100cd3u); gp[eax] = flags.logic(0xffffffffu, 4);
        }
        gp[ecx] = load(0x100cd6u, local(0x234u));
        at(0x100cddu); gp[edx] = gp[ebp] + 0x1cu;
        push(0x100ce0u, gp[edx]);
        at(0x100ce1u); gp[edx] = flags.logic(0u, 4);
        state.set(edx, load(0x100ce3u, gp[ebp] + 0x46u, 2), 2, 0);
        push(0x100ce7u, gp[ecx]);
        push(0x100ce8u, gp[edx]);
        push(0x100ce9u, gp[eax]);
        gp[eax] = load(0x100ceau, local(0x23cu));
        push(0x100cf1u, 0x100cf6u);
        attach(state);
    }

public:
    explicit Frame(State &state) : state(state) {}

    template<class Resolve, class Attach>
    void complete(Resolve &resolve, Attach &attach) {
        const auto response = std::uint16_t(load(0x100c21u, local(0x10u), 2));
        gp[eax] = std::uint32_t(std::bit_cast<std::int16_t>(response));
        at(0x100c26u); flags.minus(gp[eax], 6u, 4);
        at(0x100c29u);
        if (flags.cf || flags.zf) {
            const auto target = load(0x100c2fu, 0x100d20u + gp[eax] * 4u);
            switch (resolve(target)) {
            case 0x100c36u:
                if (raise_counter(2u, {0x100c36u,0x100c3bu,0x100c3eu,0x100c42u,0x100c46u,0x100c4bu,
                        0x100c52u,0x100c58u,0x100c5bu,0x100c62u,0x100c63u,0x100c69u})) return;
                break;
            case 0x100c6cu:
                if (raise_counter(1u, {0x100c6cu,0x100c71u,0x100c74u,0x100c78u,0x100c7cu,0x100c81u,
                        0x100c88u,0x100c8au,0x100c8du,0x100c94u,0x100c95u,0x100c9bu})) return;
                break;
            case 0x100c9eu:
                if (!attached()) attach_to_contact(attach);
                break;
            case 0x100cf6u:
                break;
            default:
                throw std::runtime_error("Required original solver dispatch target unavailable");
            }
        }
        release_contact();
    }
};
} // namespace detail

template<class State, class Resolve, class Attach>
void complete(State &state, Resolve &&resolve, Attach &&attach) {
    detail::Frame<State>(state).complete(resolve, attach);
}

} // namespace halo2::native_projectile_contact_finalization
