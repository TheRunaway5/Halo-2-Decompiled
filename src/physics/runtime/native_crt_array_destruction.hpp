#pragma once

#include "halo2/detail/native_crt_image.hpp"
#include "physics/runtime/native_crt_stack_store.hpp"
#include "physics/runtime/native_tu15_object_tick.hpp"

namespace halo2::native_crt_array_destruction {

template<class State, class Operation>
void update_word(State& state, std::uint32_t site, std::uint32_t address, Operation operation) {
    auto next_flags = state.flags;
    const auto value = operation(next_flags, physics_step_detail::r(state.memory, address));
    if (state.observe) {
        // Commit the instruction's flags with the store, before observers run.
        const SourcePhysicsContactRecordObserver commit = [&](const auto& record) {
            state.flags = next_flags;
            state.observe(record);
        };
        physics_step_detail::w(state.memory, commit, site, address, 4, value);
    } else {
        physics_step_detail::w(state.memory, state.observe, site, address, 4, value);
        state.flags = next_flags;
    }
}

// The interrupted iterators pass a one-past pointer and the count still to
// destroy. Observed PCs follow the caller's policy. Stack values and the
// exception scope always belong to the selected executable image.
template<SourcePhysicsContactImage Image, SourcePhysicsContactImage ObservationImage,
         class State, class EnterFrame, class LeaveFrame, class Route>
void destroy_remaining(State& state, EnterFrame enter_frame, LeaveFrame leave_frame, Route route) {
    using namespace native_object_tick_detail::boundary;
    using Address = native_crt_image::Addresses<Image>;
    constexpr auto pc = native_crt_image::Addresses<ObservationImage>::crt;
    constexpr auto resume = Address::crt;
    constexpr auto scope = Address::data(0x41f748u, 0x41bcd8u);
    constexpr auto call_site = 0x329251u;
    Port<State, true, false> port{state, nullptr, nullptr, {}};
    auto& g = port.gp;
    auto& flags = port.flags;
    const auto read = [&](std::uint32_t address) {
        return physics_step_detail::r(state.memory, address);
    };
    const auto push = [&](std::uint32_t site, std::uint32_t value) {
        port.at(pc(site));
        native_crt_stack::push(state, pc(site), value);
    };
    push(0x32cda3u, 0x14u);
    push(0x32cda5u, scope);
    push(0x32cdaau, resume(0x32cdafu));
    enter_frame(state);
    port.at(pc(0x32cdafu));
    update_word(state, pc(0x32cdafu), g[ebp] - 4u, [](auto& f, auto) { return f.logic(0, 4); });

    for (;;) {
        port.at(pc(0x32cdb3u));
        update_word(state, pc(0x32cdb3u), g[ebp] + 0x10u, [](auto& f, auto count) { return f.increment(count, 4, true); });
        port.at(pc(0x32cdb6u));
        if (flags.sf) break;
        port.at(pc(0x32cdb8u)); g[ecx] = read(g[ebp] + 8u);
        port.at(pc(0x32cdbbu)); g[ecx] = flags.minus(g[ecx], read(g[ebp] + 0xcu), 4);
        port.at(pc(0x32cdbeu));
        physics_step_detail::w(state.memory, state.observe, pc(0x32cdbeu), g[ebp] + 8u, 4, g[ecx]);
        port.at(pc(0x32cdc1u));
        const auto destructor = read(g[ebp] + 0x14u);
        native_crt_stack::push(state, pc(0x32cdc1u), resume(0x32cdc4u));
        route(state, destructor, call_site);
        port.at(pc(0x32cdc4u));
    }

    port.at(pc(0x32cdc6u));
    update_word(state, pc(0x32cdc6u), g[ebp] - 4u, [](auto& f, auto) { return f.logic(0xffffffffu, 4); });
    push(0x32cdcau, resume(0x32cdcfu));
    leave_frame(state);
    port.ret(pc(0x32cdcfu), 16u);
}

template<SourcePhysicsContactImage Image, SourcePhysicsContactImage ObservationImage,
         class State, class Reverse>
void finish_construction(State& state, Reverse destroy_remaining) {
    using namespace native_object_tick_detail::boundary;
    constexpr auto pc = native_crt_image::Addresses<ObservationImage>::crt;
    constexpr auto resume = native_crt_image::Addresses<Image>::crt;
    Port<State, true, false> port{state, nullptr, nullptr, {}};
    auto& g = port.gp;

    port.at(pc(0x32ceabu));
    port.flags.minus(physics_step_detail::r(state.memory, g[ebp] - 0x20u), 0, 4);
    port.at(pc(0x32ceafu));
    if (port.flags.zf) {
        const auto forward = [&](std::uint32_t site, std::uint32_t offset) {
            port.at(pc(site));
            const auto value = physics_step_detail::r(state.memory, g[ebp] + offset);
            native_crt_stack::push(state, pc(site), value);
        };
        forward(0x32ceb1u, 0x18u);
        forward(0x32ceb4u, -0x1cu);
        forward(0x32ceb7u, 0xcu);
        forward(0x32cebau, 8u);
        port.at(pc(0x32cebdu));
        native_crt_stack::push(state, pc(0x32cebdu), resume(0x32cec2u));
        destroy_remaining(state);
    }
    port.ret(pc(0x32cec2u), 0);
}

template<SourcePhysicsContactImage Image, SourcePhysicsContactImage ObservationImage,
         class State, class EnterFrame, class LeaveFrame, class Finish, class Route>
void construct(State& state, EnterFrame enter_frame, LeaveFrame leave_frame, Finish finish, Route route) {
    using namespace native_object_tick_detail::boundary;
    using Address = native_crt_image::Addresses<Image>;
    constexpr auto pc = native_crt_image::Addresses<ObservationImage>::crt;
    constexpr auto resume = Address::crt;
    constexpr auto scope = Address::data(0x41f768u, 0x41bcf8u);
    Port<State, true, false> port{state, nullptr, nullptr, {}};
    auto& g = port.gp;
    auto& flags = port.flags;
    const auto read = [&](std::uint32_t address) {
        return physics_step_detail::r(state.memory, address);
    };
    const auto store = [&](std::uint32_t site, std::uint32_t address, std::uint32_t value) {
        physics_step_detail::w(state.memory, state.observe, pc(site), address, 4, value);
    };
    const auto push = [&](std::uint32_t site, std::uint32_t value) {
        port.at(pc(site));
        native_crt_stack::push(state, pc(site), value);
    };

    push(0x32ce61u, 0x10u);
    push(0x32ce63u, scope);
    push(0x32ce68u, resume(0x32ce6du));
    enter_frame(state);
    port.at(pc(0x32ce6du)); g[eax] = flags.logic(0, 4);
    port.at(pc(0x32ce6fu)); store(0x32ce6fu, g[ebp] - 0x20u, g[eax]);
    port.at(pc(0x32ce72u)); store(0x32ce72u, g[ebp] - 4u, g[eax]);
    port.at(pc(0x32ce75u)); store(0x32ce75u, g[ebp] - 0x1cu, g[eax]);

    for (;;) {
        port.at(pc(0x32ce78u)); g[eax] = read(g[ebp] - 0x1cu);
        port.at(pc(0x32ce7bu)); flags.minus(g[eax], read(g[ebp] + 0x10u), 4);
        port.at(pc(0x32ce7eu));
        if (flags.sf == flags.of) break;
        port.at(pc(0x32ce80u)); g[esi] = read(g[ebp] + 8u);
        port.at(pc(0x32ce83u)); g[ecx] = g[esi];
        port.at(pc(0x32ce85u));
        const auto constructor = read(g[ebp] + 0x14u);
        native_crt_stack::push(state, pc(0x32ce85u), resume(0x32ce88u));
        route(state, constructor, 0x329315u);
        port.at(pc(0x32ce88u)); g[esi] = flags.plus(g[esi], read(g[ebp] + 0xcu), 4);
        port.at(pc(0x32ce8bu)); store(0x32ce8bu, g[ebp] + 8u, g[esi]);
        port.at(pc(0x32ce8eu));
        update_word(state, pc(0x32ce8eu), g[ebp] - 0x1cu, [](auto& f, auto count) { return f.increment(count, 4, false); });
        port.at(pc(0x32ce91u));
    }

    port.at(pc(0x32ce93u)); store(0x32ce93u, g[ebp] - 0x20u, 1);
    port.at(pc(0x32ce9au));
    update_word(state, pc(0x32ce9au), g[ebp] - 4u, [](auto& f, auto) { return f.logic(0xffffffffu, 4); });
    push(0x32ce9eu, resume(0x32cea3u));
    finish(state);
    push(0x32cea3u, resume(0x32cea8u));
    leave_frame(state);
    port.ret(pc(0x32cea8u), 20u);
}

template<bool Literal, SourcePhysicsContactImage Image = SourcePhysicsContactImage::TitleUpdate15,
         class State, class Route>
void finish(State& state, Route route) {
    using namespace native_object_tick_detail::boundary;
    constexpr auto pc = native_crt_image::Addresses<Image>::crt;
    Port<State, true, Literal> port{state, nullptr, nullptr, {}};
    auto& g = port.gp;
    port.at(pc(0x32ce49u));
    port.flags.minus(physics_step_detail::r(state.memory, g[ebp] - 0x1cu), 0, 4);
    port.at(pc(0x32ce4du));
    if (port.flags.zf) {
        // On unwind the interrupted iterator leaves its live arguments in
        // the parent's frame. Preserve the original cleanup callee.
        const auto forward = [&](std::uint32_t site, unsigned offset) {
            port.at(pc(site));
            const auto argument = physics_step_detail::r(state.memory, g[ebp] + offset);
            native_crt_stack::push(state, pc(site), argument);
        };
        forward(0x32ce4fu, 0x14u);
        forward(0x32ce52u, 0x10u);
        forward(0x32ce55u, 0xcu);
        forward(0x32ce58u, 8u);
        port.at(pc(0x32ce5bu));
        native_crt_stack::push(state, pc(0x32ce5bu), pc(0x32ce60u));
        route(state, pc(0x32cda3u), pc(0x32ce5bu));
    }
    port.ret(pc(0x32ce60u), 0);
}

template<bool Literal, SourcePhysicsContactImage Image = SourcePhysicsContactImage::TitleUpdate15,
         class State, class Route, class Finish>
void destroy(State& state, Route route, Finish cleanup) {
    using namespace native_object_tick_detail::boundary;
    using Address = native_crt_image::Addresses<Image>;
    constexpr auto pc = Address::crt;
    constexpr auto scope = Address::data(0x41f758u, 0x41bce8u);
    Port<State, true, Literal> port{state, nullptr, nullptr, {}};
    auto& g = port.gp;
    auto& flags = port.flags;
    const auto read = [&](std::uint32_t address) {
        return physics_step_detail::r(state.memory, address);
    };
    const auto store = [&](std::uint32_t site, std::uint32_t address, std::uint32_t value) {
        physics_step_detail::w(state.memory, state.observe, pc(site), address, 4, value);
    };
    const auto push = [&](std::uint32_t site, std::uint32_t value) {
        port.at(pc(site));
        native_crt_stack::push(state, pc(site), value);
    };
    const auto call = [&](std::uint32_t site, std::uint32_t resume, std::uint32_t target) {
        push(site, pc(resume));
        route(state, pc(target), pc(site));
    };

    push(0x32ce01u, 0xcu);
    push(0x32ce03u, scope);
    call(0x32ce08u, 0x32ce0du, 0x32a6e4u);
    port.at(pc(0x32ce0du));
    auto completed = g[ebp] - 0x1cu;
    (void)read(completed);
    store(0x32ce0du, completed, flags.logic(0, 4));
    port.at(pc(0x32ce11u)); g[esi] = read(g[ebp] + 0xcu);
    port.at(pc(0x32ce14u)); g[eax] = g[esi];
    port.at(pc(0x32ce16u)); g[eax] = flags.product(g[eax], read(g[ebp] + 0x10u));
    port.at(pc(0x32ce1au));
    auto current = g[ebp] + 8u;
    store(0x32ce1au, current, flags.plus(read(current), g[eax], 4));
    port.at(pc(0x32ce1du));
    auto scope_level = g[ebp] - 4u;
    (void)read(scope_level);
    store(0x32ce1du, scope_level, flags.logic(0, 4));

    for (;;) {
        port.at(pc(0x32ce21u));
        const auto count = g[ebp] + 0x10u;
        store(0x32ce21u, count, flags.increment(read(count), 4, true));
        port.at(pc(0x32ce24u));
        if (flags.sf) break;
        port.at(pc(0x32ce26u));
        current = g[ebp] + 8u;
        store(0x32ce26u, current, flags.minus(read(current), g[esi], 4));
        port.at(pc(0x32ce29u)); g[ecx] = read(g[ebp] + 8u);
        port.at(pc(0x32ce2cu));
        const auto destructor = read(g[ebp] + 0x14u);
        native_crt_stack::push(state, pc(0x32ce2cu), pc(0x32ce2fu));
        route(state, destructor, pc(0x32ce2cu));
        port.at(pc(0x32ce2fu));
    }
    port.at(pc(0x32ce31u));
    completed = g[ebp] - 0x1cu;
    store(0x32ce31u, completed, 1);
    port.at(pc(0x32ce38u));
    scope_level = g[ebp] - 4u;
    (void)read(scope_level);
    store(0x32ce38u, scope_level, flags.logic(0xffffffffu, 4));
    push(0x32ce3cu, pc(0x32ce41u));
    cleanup(state);
    call(0x32ce41u, 0x32ce46u, 0x32a71fu);
    port.ret(pc(0x32ce46u), 16u);
}

} // namespace halo2::native_crt_array_destruction
