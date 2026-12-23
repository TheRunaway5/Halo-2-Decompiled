#pragma once

#include "physics/runtime/native_tu15_two_bone_solve.hpp"
#include "physics/runtime/physics_world_runtime_internal.hpp"

namespace halo2::native_projectile_impact_presentation {

namespace detail {
using namespace physics_step_detail;

template<class State>
class Request {
    State &state;
    decltype(State::gp) &gp = state.gp;
    decltype(State::flags) &flags = state.flags;
    static constexpr unsigned eax = 0, ecx = 1, edx = 2, ebx = 3, esp = 4, ebp = 5, esi = 6, edi = 7;
    static constexpr std::uint32_t absent = 0xffffffffu;

    std::uint32_t slot(unsigned offset) const { return gp[esp] + offset; }
    void at(std::uint32_t pc) { state.instruction_literal(pc); }
    std::uint32_t load(std::uint32_t pc, std::uint32_t address, unsigned width = 4) {
        at(pc);
        return r(state.memory, address, width);
    }
    void save(std::uint32_t pc, std::uint32_t address, std::uint32_t value, unsigned width = 4) {
        at(pc);
        w(state.memory, state.observe, pc, address, width, value);
    }
    void push(std::uint32_t pc, std::uint32_t value) {
        at(pc);
        native_two_bone_solve::push_word(state, pc, value);
    }

    void select_attached_source() {
        at(0x1027e3u); flags.minus(gp[eax], absent, 4);
        save(0x1027e6u, slot(0x20u), 0u, 1);
        at(0x1027ebu);
        if (flags.zf) return;
        gp[esi] = load(0x1027edu, 0x4ecbd0u);
        gp[esi] = load(0x1027f3u, gp[esi] + 0x44u);
        at(0x1027f6u); gp[eax] = flags.logic(gp[eax] & 0xffffu, 4);
        at(0x1027fbu); gp[eax] *= 3u;
        gp[eax] = load(0x1027feu, gp[esi] + gp[eax] * 4u + 8u);
        gp[esi] = load(0x102802u, 0x4f3218u);
        flags.minus(load(0x102808u, gp[esi] + 8u), 2u, 4);
        at(0x10280cu);
        if (!flags.zf) return;
        flags.minus(load(0x10280eu, gp[esi] + 0xcu, 1), 4u, 1);
        at(0x102812u);
        if (flags.zf) return;
        flags.minus(load(0x102814u, gp[eax] + 0xd4u), absent, 4);
        at(0x10281bu);
        if (!flags.zf) save(0x10281du, slot(0x20u), 1u, 1);
    }

    template<class Emit>
    void publish_effect(Emit &emit) {
        gp[eax] = load(0x102822u, slot(0x28u));
        push(0x102826u, gp[edi]);
        push(0x102827u, gp[eax]);
        gp[eax] = load(0x102828u, slot(0x20u));
        push(0x10282cu, gp[edx]);
        gp[edx] = load(0x10282du, slot(0x30u));
        push(0x102831u, gp[edx]);
        push(0x102832u, gp[ecx]);
        gp[ecx] = load(0x102833u, slot(0x30u));
        push(0x102837u, gp[ebp]);
        push(0x102838u, 0u);
        at(0x10283au); gp[edx] = flags.logic(0u, 4);
        state.set(edx, load(0x10283cu, 0x48a0b0u, 2), 2, 0);
        push(0x102843u, gp[eax]);
        gp[eax] = load(0x102844u, slot(0x30u));
        push(0x102848u, gp[ecx]);
        gp[ecx] = load(0x102849u, slot(0x44u));
        push(0x10284du, gp[edx]);
        push(0x10284eu, gp[eax]);
        push(0x10284fu, gp[ecx]);
        push(0x102850u, 0x102855u);
        emit(state);
    }

    void clear_output(std::uint32_t test, std::uint32_t branch, std::uint32_t store, unsigned reg) {
        at(test); flags.logic(gp[reg], 4);
        at(branch);
        if (!flags.zf) save(store, gp[reg], absent);
    }

    void clear_effect_outputs() {
        clear_output(0x10285bu, 0x10285du, 0x10285fu, ecx);
        clear_output(0x102865u, 0x102867u, 0x102869u, edx);
        clear_output(0x10286fu, 0x102871u, 0x102873u, edi);
        clear_output(0x102879u, 0x10287bu, 0x10287du, ebp);
        gp[eax] = load(0x102884u, slot(0x24u));
        clear_output(0x102888u, 0x10288au, 0x10288cu, eax);
        gp[eax] = load(0x102892u, slot(0x28u));
        clear_output(0x102896u, 0x102898u, 0x10289au, eax);
    }

    void restore_caller(std::uint32_t exit) {
        at(exit); gp[esi] = state.pop();
        at(exit + 1u); gp[ebp] = state.pop();
        at(exit + 2u); gp[ebx] = state.pop();
        at(exit + 3u); state.pop();
        gp[esp] += 28u;
    }

public:
    explicit Request(State &state) : state(state) {}

    template<class Emit>
    void run(Emit &emit) {
        push(0x1027d0u, gp[ebx]);
        push(0x1027d1u, gp[ebp]);
        gp[ebp] = load(0x1027d2u, slot(0x1cu));
        push(0x1027d6u, gp[esi]);
        gp[esi] = load(0x1027d7u, slot(0x14u));
        present(emit);
    }

    // The direct frame caller supplies both arguments as values. The
    // emitter can alter the caller's residue, so the normal exit still
    // restores its saved words from the live frame.
    template<class Emit>
    void present(Emit &emit) {
        gp[ebx] = load(0x1027dbu, gp[esi] + 0x58u);
        at(0x1027deu); flags.minus(gp[ebx], absent, 4);
        at(0x1027e1u);
        if (flags.zf) {
            clear_effect_outputs();
            restore_caller(0x1028a0u);
        } else {
            select_attached_source();
            publish_effect(emit);
            restore_caller(0x102855u);
        }
    }
};
} // namespace detail

template<class State, class Emit>
void run(State &state, Emit &&emit) {
    detail::Request<State>(state).run(emit);
}

// The effect creator asks whether the current game view supplies the mode
// flag. The selected capability row must exist before the flag is read.
template<class State>
void read_effect_mode(State &state) {
    using physics_step_detail::r;
    enum Register { eax, ecx, edx, ebx, esp, ebp, esi, edi };
    auto &gp = state.gp;
    auto &flags = state.flags;
    const auto mark = [&](std::uint32_t pc) { state.instruction_literal(pc); };
    mark(0x165b00u); gp[ecx] = r(state.memory, 0x4f63b8u, 4);
    mark(0x165b06u); gp[edx] = r(state.memory, gp[ecx] + 0xc14u, 4);
    mark(0x165b0cu); native_two_bone_solve::push_word(state, 0x165b0cu, gp[esi]);
    mark(0x165b0du); gp[esi] = r(state.memory, 0x56dfa0u + gp[edx] * 4u, 4);
    mark(0x165b14u); state.set(eax, flags.logic(0u, 1), 1, 0);
    mark(0x165b16u); flags.logic(gp[esi], 4);
    mark(0x165b18u); gp[esi] = state.pop();
    mark(0x165b19u);
    if (!flags.zf) {
        mark(0x165b1bu); state.set(eax, r(state.memory, gp[ecx] + 0xc10u, 1), 1, 0);
        mark(0x165b21u); state.set(eax, flags.logic(gp[eax] & 1u, 1), 1, 0);
    }
    mark(0x165b23u); state.pop();
}

} // namespace halo2::native_projectile_impact_presentation
