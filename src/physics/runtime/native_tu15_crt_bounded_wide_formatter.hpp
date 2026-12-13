#pragma once

#include "halo2/detail/native_crt_image.hpp"
#include "physics/runtime/native_crt_stack_store.hpp"
#include "physics/runtime/native_tu15_object_tick.hpp"

namespace halo2::native_tu15_crt_stdio {

// Build a bounded wide string stream, format into it and write the UTF-16
// terminator through the stream's two individual byte output boundaries.
template<bool Literal, SourcePhysicsContactImage Image, class State, class Format, class Flush>
void format_bounded_wide_buffer(State& state, Format format, Flush flush) {
    using namespace native_object_tick_detail::boundary;
    constexpr auto pc = native_crt_image::Addresses<Image>::crt;
    constexpr auto stream = 0x20u;
    constexpr auto remaining = 0x1cu;
    constexpr auto buffer_base = 0x18u;
    constexpr auto stream_flags = 0x14u;
    constexpr auto string_stream_flags = 0x42u;
    Port<State, true, Literal> port{state, nullptr, nullptr, {}};
    auto& g = port.gp;
    auto& flags = port.flags;
    const auto read = [&](std::uint32_t address) { return physics_step_detail::r(state.memory, address); };
    const auto push = [&](std::uint32_t site, std::uint32_t value) {
        native_crt_stack::push(state, pc(site), value);
    };
    const auto store = [&](std::uint32_t site, std::uint32_t address, unsigned width, std::uint32_t value) {
        physics_step_detail::w(state.memory, state.observe, pc(site), address, width, value);
    };
    const auto increment_slot = [&](std::uint32_t site, std::uint32_t address, bool subtract) {
        const auto value = read(address);
        auto completed_flags = flags;
        const auto updated = completed_flags.increment(value, 4, subtract);
        const SourcePhysicsContactRecordObserver commit = [&](const auto& record) {
            flags = completed_flags;
            state.observe(record);
        };
        if (state.observe) {
            physics_step_detail::w(state.memory, commit, pc(site), address, 4, updated);
        } else {
            physics_step_detail::w(state.memory, {}, pc(site), address, 4, updated);
            flags = completed_flags;
        }
    };

    port.at(pc(0x32bff9u)); push(0x32bff9u, g[ebp]);
    port.at(pc(0x32bffau)); g[ebp] = g[esp];
    port.at(pc(0x32bffcu)); g[esp] = flags.minus(g[esp], stream, 4);
    port.at(pc(0x32bfffu)); g[eax] = read(g[ebp] + 8u);
    port.at(pc(0x32c002u)); store(0x32c002u, g[ebp] - buffer_base, 4, g[eax]);
    port.at(pc(0x32c005u)); store(0x32c005u, g[ebp] - stream, 4, g[eax]);
    port.at(pc(0x32c008u)); g[eax] = read(g[ebp] + 0xcu);
    port.at(pc(0x32c00bu)); push(0x32c00bu, g[esi]);
    port.at(pc(0x32c00cu)); push(0x32c00cu, read(g[ebp] + 0x14u));
    port.at(pc(0x32c00fu)); g[eax] = flags.plus(g[eax], g[eax], 4);
    port.at(pc(0x32c011u)); push(0x32c011u, read(g[ebp] + 0x10u));
    port.at(pc(0x32c014u)); store(0x32c014u, g[ebp] - remaining, 4, g[eax]);
    port.at(pc(0x32c017u)); g[eax] = g[ebp] - stream;
    port.at(pc(0x32c01au)); push(0x32c01au, g[eax]);
    port.at(pc(0x32c01bu)); store(0x32c01bu, g[ebp] - stream_flags, 4, string_stream_flags);
    port.at(pc(0x32c022u)); push(0x32c022u, pc(0x32c027u));
    port.enter(pc(0x32db25u), format);
    port.at(pc(0x32c027u)); g[esp] = flags.plus(g[esp], 0xcu, 4);

    port.at(pc(0x32c02au)); increment_slot(0x32c02au, g[ebp] - remaining, true);
    port.at(pc(0x32c02du)); g[esi] = g[eax];
    port.at(pc(0x32c02fu));
    if (flags.sf) {
        port.at(pc(0x32c03cu)); g[eax] = g[ebp] - stream;
        port.at(pc(0x32c03fu)); push(0x32c03fu, g[eax]);
        port.at(pc(0x32c040u)); push(0x32c040u, 0u);
        port.at(pc(0x32c042u)); push(0x32c042u, pc(0x32c047u));
        port.enter(pc(0x32d0b1u), [&](auto& child) { flush(child, pc(0x32c042u)); });
        g[ecx] = port.pop(pc(0x32c047u));
        g[ecx] = port.pop(pc(0x32c048u));
    } else {
        port.at(pc(0x32c031u)); g[eax] = read(g[ebp] - stream);
        port.at(pc(0x32c034u)); store(0x32c034u, g[eax], 1, 0u);
        port.at(pc(0x32c037u)); increment_slot(0x32c037u, g[ebp] - stream, false);
        port.at(pc(0x32c03au));
    }
    port.at(pc(0x32c049u)); increment_slot(0x32c049u, g[ebp] - remaining, true);
    port.at(pc(0x32c04cu));
    if (flags.sf) {
        port.at(pc(0x32c056u)); g[eax] = g[ebp] - stream;
        port.at(pc(0x32c059u)); push(0x32c059u, g[eax]);
        port.at(pc(0x32c05au)); push(0x32c05au, 0u);
        port.at(pc(0x32c05cu)); push(0x32c05cu, pc(0x32c061u));
        port.enter(pc(0x32d0b1u), [&](auto& child) { flush(child, pc(0x32c05cu)); });
        g[ecx] = port.pop(pc(0x32c061u));
        g[ecx] = port.pop(pc(0x32c062u));
    } else {
        port.at(pc(0x32c04eu)); g[eax] = read(g[ebp] - stream);
        port.at(pc(0x32c051u)); store(0x32c051u, g[eax], 1, 0u);
        port.at(pc(0x32c054u));
    }
    port.at(pc(0x32c063u)); g[eax] = g[esi];
    g[esi] = port.pop(pc(0x32c065u));
    port.at(pc(0x32c066u));
    const auto frame = g[ebp];
    g[ebp] = read(frame);
    g[esp] = frame + 4u;
    port.ret(pc(0x32c067u), 0u);
}

} // namespace halo2::native_tu15_crt_stdio
