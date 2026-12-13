#pragma once

#include "halo2/detail/native_crt_image.hpp"
#include "physics/runtime/native_crt_stack_store.hpp"
#include "physics/runtime/native_tu15_object_tick.hpp"

namespace halo2::native_tu15_crt_wide_output {
namespace detail {

template<class State, class Update>
void update_word(State& state, std::uint32_t site, std::uint32_t address, Update update) {
    const auto old_value = physics_step_detail::r(state.memory, address);
    const auto old_flags = state.flags;
    auto next_flags = old_flags;
    const auto value = update(next_flags, old_value);
    // A guest write fault leaves the arithmetic flags uncommitted. Publish
    // retired flags before a post-store observer, which can modify them.
    if (state.observe) {
        const SourcePhysicsContactRecordObserver commit = [&](const auto& store) {
            state.flags = next_flags;
            state.observe(store);
        };
        physics_step_detail::w(state.memory, commit, site, address, 4, value);
    } else {
        physics_step_detail::w(state.memory, state.observe, site, address, 4, value);
        state.flags = next_flags;
    }
}

template<class State, class Child>
void call(State& state, std::uint32_t site, std::uint32_t resume, Child child) {
    native_crt_stack::push(state, site, resume);
    child(state);
}

} // namespace detail

template<bool Literal, SourcePhysicsContactImage Image = SourcePhysicsContactImage::TitleUpdate15,
         class State, class WriteCharacter>
void emit_character(State& state, WriteCharacter write_character) {
    using namespace native_object_tick_detail::boundary;
    constexpr auto pc = native_crt_image::Addresses<Image>::crt;
    Port<State, true, Literal> port{state, nullptr, nullptr, {}};
    auto& g = port.gp;
    auto& flags = port.flags;
    const auto read = [&](std::uint32_t address, unsigned width = 4) {
        return physics_step_detail::r(state.memory, address, width);
    };

    port.at(pc(0x32da9eu)); flags.logic(read(g[eax] + 0xcu, 1) & 0x40u, 1);
    port.at(pc(0x32daa2u));
    bool count_only = false;
    if (!flags.zf) {
        port.at(pc(0x32daa4u)); flags.minus(read(g[eax] + 8u), 0, 4);
        port.at(pc(0x32daa8u)); count_only = flags.zf;
    }
    if (!count_only) {
        port.at(pc(0x32daaau)); native_crt_stack::push(state, pc(0x32daaau), g[eax]);
        port.at(pc(0x32daabu)); native_crt_stack::push(state, pc(0x32daabu), read(g[esp] + 8u));
        port.at(pc(0x32daafu)); detail::call(state, pc(0x32daafu), pc(0x32dab4u), write_character);
        port.at(pc(0x32dab4u)); flags.minus(g[eax] & 0xffffu, 0xffffu, 2);
        g[ecx] = port.pop(pc(0x32dab8u));
        g[ecx] = port.pop(pc(0x32dab9u));
        port.at(pc(0x32dabau));
        if (flags.zf) {
            port.at(pc(0x32dabcu));
            detail::update_word(state, pc(0x32dabcu), g[esi], [](auto& f, auto old_value) {
                return f.logic(old_value | 0xffffffffu, 4);
            });
            port.ret(pc(0x32dabfu), 0);
            return;
        }
    }
    port.at(pc(0x32dac0u));
    detail::update_word(state, pc(0x32dac0u), g[esi], [](auto& f, auto n) { return f.increment(n, 4, false); });
    port.ret(pc(0x32dac2u), 0);
}

template<bool Literal, SourcePhysicsContactImage Image = SourcePhysicsContactImage::TitleUpdate15,
         class State, class Emit>
void emit_repeat(State& state, Emit emit) {
    using namespace native_object_tick_detail::boundary;
    constexpr auto pc = native_crt_image::Addresses<Image>::crt;
    Port<State, true, Literal> port{state, nullptr, nullptr, {}};
    auto& g = port.gp;
    auto& flags = port.flags;
    const auto read = [&](std::uint32_t address) { return physics_step_detail::r(state.memory, address); };

    port.at(pc(0x32dac3u)); native_crt_stack::push(state, pc(0x32dac3u), g[ebp]);
    port.at(pc(0x32dac4u)); g[ebp] = g[esp];
    port.at(pc(0x32dac6u)); native_crt_stack::push(state, pc(0x32dac6u), g[esi]);
    port.at(pc(0x32dac7u)); g[esi] = g[eax];
    port.at(pc(0x32dac9u));
    for (;;) {
        port.at(pc(0x32dadfu)); flags.minus(read(g[ebp] + 0xcu), 0, 4);
        port.at(pc(0x32dae3u));
        if (flags.zf || flags.sf != flags.of) break;
        port.at(pc(0x32dacbu)); native_crt_stack::push(state, pc(0x32dacbu), read(g[ebp] + 8u));
        port.at(pc(0x32daceu)); g[eax] = read(g[ebp] + 0x10u);
        port.at(pc(0x32dad1u));
        detail::update_word(state, pc(0x32dad1u), g[ebp] + 0xcu, [](auto& f, auto n) { return f.increment(n, 4, true); });
        port.at(pc(0x32dad4u)); detail::call(state, pc(0x32dad4u), pc(0x32dad9u), emit);
        port.at(pc(0x32dad9u)); flags.minus(read(g[esi]), 0xffffffffu, 4);
        g[ecx] = port.pop(pc(0x32dadcu));
        port.at(pc(0x32daddu));
        if (flags.zf) break;
    }
    g[esi] = port.pop(pc(0x32dae5u));
    g[ebp] = port.pop(pc(0x32dae6u));
    port.ret(pc(0x32dae7u), 0);
}

template<bool Literal, SourcePhysicsContactImage Image = SourcePhysicsContactImage::TitleUpdate15,
         class State, class Emit>
void emit_span(State& state, Emit emit) {
    using namespace native_object_tick_detail::boundary;
    constexpr auto pc = native_crt_image::Addresses<Image>::crt;
    Port<State, true, Literal> port{state, nullptr, nullptr, {}};
    auto& g = port.gp;
    auto& flags = port.flags;
    const auto read = [&](std::uint32_t address, unsigned width = 4) {
        return physics_step_detail::r(state.memory, address, width);
    };

    port.at(pc(0x32dae8u)); flags.logic(read(g[edi] + 0xcu, 1) & 0x40u, 1);
    port.at(pc(0x32daecu)); native_crt_stack::push(state, pc(0x32daecu), g[ebx]);
    port.at(pc(0x32daedu)); native_crt_stack::push(state, pc(0x32daedu), g[esi]);
    port.at(pc(0x32daeeu)); g[esi] = g[eax];
    port.at(pc(0x32daf0u)); g[ebx] = g[ecx];
    port.at(pc(0x32daf2u));
    bool count_only = false;
    if (!flags.zf) {
        port.at(pc(0x32daf4u)); flags.minus(read(g[edi] + 8u), 0, 4);
        port.at(pc(0x32daf8u)); count_only = flags.zf;
    }
    if (count_only) {
        port.at(pc(0x32dafau)); g[eax] = read(g[esp] + 0xcu);
        port.at(pc(0x32dafeu));
        detail::update_word(state, pc(0x32dafeu), g[esi], [&](auto& f, auto n) { return f.plus(n, g[eax], 4); });
        port.at(pc(0x32db00u));
    } else {
        for (;;) {
            port.at(pc(0x32db1bu)); flags.minus(read(g[esp] + 0xcu), 0, 4);
            port.at(pc(0x32db20u));
            if (flags.zf || flags.sf != flags.of) break;
            port.at(pc(0x32db02u));
            detail::update_word(state, pc(0x32db02u), g[esp] + 0xcu, [](auto& f, auto n) { return f.increment(n, 4, true); });
            port.at(pc(0x32db06u)); g[eax] = flags.logic(0, 4);
            port.at(pc(0x32db08u)); state.set(eax, read(g[ebx], 2), 2, 0);
            port.at(pc(0x32db0bu)); native_crt_stack::push(state, pc(0x32db0bu), g[eax]);
            port.at(pc(0x32db0cu)); g[eax] = g[edi];
            port.at(pc(0x32db0eu)); detail::call(state, pc(0x32db0eu), pc(0x32db13u), emit);
            port.at(pc(0x32db13u)); g[ebx] = flags.increment(g[ebx], 4, false);
            port.at(pc(0x32db14u)); g[ebx] = flags.increment(g[ebx], 4, false);
            port.at(pc(0x32db15u)); flags.minus(read(g[esi]), 0xffffffffu, 4);
            g[ecx] = port.pop(pc(0x32db18u));
            port.at(pc(0x32db19u));
            if (flags.zf) break;
        }
    }
    g[esi] = port.pop(pc(0x32db22u));
    g[ebx] = port.pop(pc(0x32db23u));
    port.ret(pc(0x32db24u), 0);
}

} // namespace halo2::native_tu15_crt_wide_output
