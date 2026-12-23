#pragma once

#include "physics/runtime/native_tu15_live_support_leaves.hpp"
#include "physics/runtime/physics_world_runtime_internal.hpp"
#include "physics/runtime/native_tu15_frame_wake_chain.hpp"

namespace halo2::native_weapon_trigger_input_tu15 {

// Per-hand input from C7DD0. Digital command bits and normalized analog pressure
// are distinct fields on the weapon. Target refresh belongs to trigger
// behavior 5 and precedes the final object wake request.
template<class State>
struct Frame {
    State &state;
    using Word = std::uint32_t;
    using Flags = std::remove_cvref_t<decltype(state.flags)>;
    enum Register : unsigned { eax, ecx, edx, ebx, esp, ebp, esi, edi };

    static constexpr Word object_pool = 0x4ecbd0u;
    static constexpr Word tag_table = 0x4f0414u;
    static constexpr Word world_time = 0x51df54u;
    static constexpr Word pressure_byte_scale = 0x46a148u;
    static constexpr Word trigger_count = 0x2c8u;
    static constexpr Word first_trigger = 0x2ccu;
    static constexpr Word target_tracking_behavior = 5u;
    static constexpr Word target_tracking_held_state = 6u;
    static constexpr Word wake_mask = 0x1dfu;

    auto &gp() { return state.gp; }
    auto &flags() { return state.flags; }
    void at(Word pc) { state.instruction_literal(pc); }
    Word rd(Word pc, Word address, unsigned width = 4) {
        at(pc);
        return physics_step_detail::r(state.memory, address, width);
    }
    void st(Word pc, Word address, unsigned width, std::uint64_t value) {
        at(pc);
        physics_step_detail::w(state.memory, state.observe, pc, address, width, value);
    }
    void push(Word pc, Word value) { at(pc); state.push(pc, value); }

    // The existing native CRT conversion owns its scratch stores, integer
    // residue, and x87 pop in both traced and normal input frames.
    void convert_pressure() {
        auto &s = state;
        push(0x105549u, 0x10554eu);
        native_tu15_leaves::Machine<Flags> machine{s.gp, {}, s.flags};
        machine.x87 = {s.fp.lanes, s.fp.count, s.fp.top, s.fp.status};
        for (unsigned i = 0; i < 8; ++i) machine.x[i] = s.xmm[i];
        try {
            native_tu15_leaves::kernel_32cc0c<false>(*this, machine);
        } catch (...) {
            machine.materialize_fault_flags();
            native_tu15_leaves::publish_machine(s, machine);
            throw;
        }
        native_tu15_leaves::publish_machine(s, machine);
    }

    void publish_input() {
        auto &registers = gp();
        auto &datum = registers[ebp];
        auto &weapon = registers[esi];
        auto &definition = registers[edi];
        auto &object_headers = registers[ecx];
        auto &lookup = registers[eax];
        auto &tag = registers[edx];

        state.require_x87();
        state.fp.push(physics_step_detail::ext(physics_step_detail::f(
            rd(0x105500u, registers[esp] + 0xcu))));
        push(0x105504u, registers[ebx]);
        registers[ebx] = rd(0x105505u, object_pool);
        state.fp.st(0) = physics_step_detail::mul(state.fp.st(0), physics_step_detail::ext(
            physics_step_detail::f(rd(0x10550bu, pressure_byte_scale))));

        object_headers = rd(0x105511u, registers[ebx] + 0x44u);
        push(0x105514u, datum);
        datum = rd(0x105515u, registers[esp] + 0xcu);
        at(0x105519u);
        lookup = datum;
        at(0x10551bu);
        lookup = flags().logic(lookup & 0xffffu, 4);
        at(0x105520u);
        lookup *= 3u;
        push(0x105523u, weapon);
        weapon = rd(0x105524u, object_headers + lookup * 4u + 8u);
        tag = rd(0x105528u, weapon);
        lookup = rd(0x10552au, tag_table);
        state.set(ecx, rd(0x10552fu, registers[esp] + 0x14u, 2), 2);
        at(0x105534u);
        tag = flags().logic(tag & 0xffffu, 4);
        at(0x10553au);
        tag = flags().shift(tag, 4u, 4);
        push(0x10553du, definition);
        definition = rd(0x10553eu, lookup + tag + 8u);

        st(0x105542u, weapon + 0x16eu, 2, state.reg(ecx, 2));
        convert_pressure();
        st(0x10554eu, weapon + 0x170u, 1, state.reg(eax, 1));
    }

    template<class FindOwner, class QueryTarget>
    void refresh_tracking(FindOwner find_owner, QueryTarget query_target) {
        auto &registers = gp();
        auto &count_or_owner = registers[eax];
        auto &lookup = registers[ecx];
        auto &scratch = registers[edx];
        const auto &weapon = registers[esi];
        const auto &definition = registers[edi];

        count_or_owner = rd(0x105554u, definition + trigger_count);
        at(0x10555au);
        flags().logic(count_or_owner, 4);
        at(0x10555cu);
        if (physics_step_detail::si(count_or_owner) <= 0) return;

        scratch = rd(0x10555eu, definition + first_trigger);
        const auto behavior = rd(0x105564u, scratch + 6u, 2);
        flags().minus(behavior, target_tracking_behavior, 2);
        at(0x105569u);
        if (behavior != target_tracking_behavior) return;
        const auto trigger_state = rd(0x10556bu, weapon + 0x20cu, 1);
        flags().minus(trigger_state, target_tracking_held_state, 1);
        at(0x105572u);
        if (trigger_state == target_tracking_held_state) return;

        at(0x105574u);
        count_or_owner = registers[ebp];
        push(0x105576u, 0x10557bu);
        find_owner(state);
        at(0x10557bu);
        flags().minus(count_or_owner, 0xffffffffu, 4);
        at(0x10557eu);
        if (count_or_owner == 0xffffffffu) return;

        scratch = rd(0x105580u, registers[ebx] + 0x44u);
        at(0x105583u);
        lookup = count_or_owner;
        at(0x105585u);
        lookup = flags().logic(lookup & 0xffffu, 4);
        at(0x10558bu);
        lookup *= 3u;
        lookup = rd(0x10558eu, scratch + lookup * 4u + 8u);
        const auto owner_player = rd(0x105592u, lookup + 0x13cu);
        flags().minus(owner_player, 0xffffffffu, 4);
        at(0x105599u);
        if (owner_player == 0xffffffffu) return;

        at(0x10559bu);
        scratch = registers[esp] + 0x14u;
        push(0x10559fu, scratch);
        at(0x1055a0u);
        lookup = registers[esp] + 0x20u;
        push(0x1055a4u, lookup);
        push(0x1055a5u, 0x1055aau);
        query_target(state);
        at(0x1055aau);
        flags().logic(state.reg(eax, 1), 1);
        at(0x1055acu);
        if (flags().zf) return;

        scratch = rd(0x1055aeu, registers[esp] + 0x1cu);
        state.set(eax, rd(0x1055b2u, registers[esp] + 0x14u, 1), 1);
        lookup = rd(0x1055b6u, world_time);
        st(0x1055bcu, weapon + 0x194u, 4, scratch);
        st(0x1055c2u, weapon + 0x177u, 1, state.reg(eax, 1));
        scratch = rd(0x1055c8u, lookup + 8u);
        st(0x1055cbu, weapon + 0x24cu, 4, scratch);
    }

    template<class WakeObject>
    void finish(WakeObject wake_object) {
        auto &registers = gp();
        const auto command = rd(0x1055d1u, registers[esp] + 0x18u);
        flags().logic(command & wake_mask, 4);
        at(0x1055d9u);
        if (command & wake_mask) {
            at(0x1055dbu);
            registers[eax] = registers[ebp];
            if (!native_frame_wake_chain::transfer_live(state, 0x1055ddu, 0x1055e2u, registers[eax])) {
                push(0x1055ddu, 0x1055e2u);
                wake_object(state);
            }
        }

        constexpr std::array saved{edi, esi, ebp, ebx};
        for (unsigned i = 0; i < saved.size(); ++i) {
            at(0x1055e2u + i);
            registers[saved[i]] = state.pop();
        }
        at(0x1055e6u);
        state.pop();
        registers[esp] += 12u;
    }
};

template<class State, class FindOwner, class QueryTarget, class WakeObject>
void receive(State &state, FindOwner find_owner, QueryTarget query_target, WakeObject wake_object) {
    Frame<State> frame{state};
    frame.publish_input();
    frame.refresh_tracking(find_owner, query_target);
    frame.finish(wake_object);
}

} // namespace halo2::native_weapon_trigger_input_tu15
