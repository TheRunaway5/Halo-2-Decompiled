#pragma once

#include "halo2/detail/native_crt_image.hpp"
#include "physics/runtime/native_crt_stack_store.hpp"
#include "physics/runtime/native_tu15_object_tick.hpp"

namespace halo2::native_tu15_crt_stdio {

namespace detail {

inline constexpr std::uint32_t stream_offset = 0x20u, remaining_offset = 0x1cu;
inline constexpr std::uint32_t buffer_base_offset = 0x18u, stream_flags_offset = 0x14u;
inline constexpr std::uint32_t string_stream_flags = 0x42u;

template<class Port, class Child>
void call_string_stream(Port& port, std::uint32_t site, std::uint32_t resume,
                        std::uint32_t target, Child& child) {
    port.at(site);
    native_crt_stack::push(port.s, site, resume);
    port.enter(target, child);
}

// The two original wrappers have the same encoded suffix, beginning at the
// parser return. Keep its offsets relative to that return in both images.
template<class Port, class Flush>
void finish_string_stream(Port& port, std::uint32_t resume,
                          std::uint32_t flush_target, Flush& flush) {
    using namespace native_object_tick_detail::boundary;
    auto& state = port.s;
    auto& g = port.gp;
    auto& flags = port.flags;
    const auto read = [&](std::uint32_t addr) {
        return physics_step_detail::r(state.memory, addr);
    };
    port.at(resume); g[esp] = flags.plus(g[esp], 0xcu, 4);
    port.at(resume + 3u); flags.logic(g[esi], 4);
    port.at(resume + 5u); g[edi] = g[eax];
    port.at(resume + 7u);
    if (!flags.zf) {
        port.at(resume + 9u);
        const auto remaining = g[ebp] - remaining_offset;
        const auto count = flags.increment(read(remaining), 4, true);
        physics_step_detail::w(state.memory, state.observe, resume + 9u, remaining, 4, count);
        port.at(resume + 0xcu);
        if (flags.sf) {
            // Flush owns a terminator that cannot fit. Preserve the parser's
            // saved result across that call.
            port.at(resume + 0x16u); g[eax] = g[ebp] - stream_offset;
            port.at(resume + 0x19u);
            native_crt_stack::push(state, resume + 0x19u, g[eax]);
            port.at(resume + 0x1au);
            native_crt_stack::push(state, resume + 0x1au, 0);
            call_string_stream(port, resume + 0x1cu, resume + 0x21u, flush_target, flush);
            g[ecx] = port.pop(resume + 0x21u);
            g[ecx] = port.pop(resume + 0x22u);
        } else {
            port.at(resume + 0xeu); g[eax] = read(g[ebp] - stream_offset);
            port.at(resume + 0x11u);
            physics_step_detail::w(state.memory, state.observe, resume + 0x11u, g[eax], 1, 0);
            port.at(resume + 0x14u);
        }
    }
    port.at(resume + 0x23u); g[eax] = g[edi];
    g[edi] = port.pop(resume + 0x25u);
    g[esi] = port.pop(resume + 0x26u);
    port.at(resume + 0x27u);
    // LEAVE commits its two architectural registers only after the read.
    const auto frame = g[ebp];
    g[ebp] = read(frame);
    g[esp] = frame + 4u;
    port.ret(resume + 0x28u, 0);
}

} // namespace detail

template<bool Literal, SourcePhysicsContactImage Image = SourcePhysicsContactImage::TitleUpdate15,
         class State, class Parse, class Flush>
void format_bounded_buffer(State& state, Parse parse, Flush flush) {
    using namespace native_object_tick_detail::boundary;
    using namespace detail;
    constexpr auto pc = native_crt_image::Addresses<Image>::crt;
    Port<State, true, Literal> port{state, nullptr, nullptr, {}};
    auto& g = port.gp;
    auto& flags = port.flags;
    const auto read = [&](std::uint32_t address) {
        return physics_step_detail::r(state.memory, address);
    };
    const auto store = [&](std::uint32_t site, std::uint32_t address, std::uint32_t value) {
        physics_step_detail::w(state.memory, state.observe, site, address, 4, value);
    };

    port.at(pc(0x32ba80u)); state.push(pc(0x32ba80u), g[ebp]);
    port.at(pc(0x32ba81u)); g[ebp] = g[esp];
    port.at(pc(0x32ba83u)); g[esp] = flags.minus(g[esp], stream_offset, 4);
    port.at(pc(0x32ba86u)); g[eax] = read(g[ebp] + 0xcu);
    port.at(pc(0x32ba89u)); state.push(pc(0x32ba89u), g[esi]);
    port.at(pc(0x32ba8au)); g[esi] = read(g[ebp] + 8u);
    port.at(pc(0x32ba8du)); state.push(pc(0x32ba8du), g[edi]);
    port.at(pc(0x32ba8eu)); state.push(pc(0x32ba8eu), read(g[ebp] + 0x14u));
    port.at(pc(0x32ba91u)); store(pc(0x32ba91u), g[ebp] - remaining_offset, g[eax]);
    port.at(pc(0x32ba94u)); state.push(pc(0x32ba94u), read(g[ebp] + 0x10u));
    port.at(pc(0x32ba97u)); g[eax] = g[ebp] - stream_offset;
    port.at(pc(0x32ba9au)); state.push(pc(0x32ba9au), g[eax]);
    port.at(pc(0x32ba9bu)); store(pc(0x32ba9bu), g[ebp] - stream_flags_offset, string_stream_flags);
    port.at(pc(0x32baa2u)); store(pc(0x32baa2u), g[ebp] - buffer_base_offset, g[esi]);
    port.at(pc(0x32baa5u)); store(pc(0x32baa5u), g[ebp] - stream_offset, g[esi]);
    call_string_stream(port, pc(0x32baa8u), pc(0x32baadu), pc(0x32d258u), parse);
    finish_string_stream(port, pc(0x32baadu), pc(0x32d0b1u), flush);
}

template<bool Literal, SourcePhysicsContactImage Image = SourcePhysicsContactImage::TitleUpdate15,
         class State, class Parse, class Flush>
void format_variadic_buffer(State& state, Parse parse, Flush flush) {
    using namespace native_object_tick_detail::boundary;
    using namespace detail;
    constexpr auto pc = native_crt_image::Addresses<Image>::crt;
    Port<State, true, Literal> port{state, nullptr, nullptr, {}};
    auto& g = port.gp;
    auto& flags = port.flags;
    const auto read = [&](std::uint32_t address) {
        return physics_step_detail::r(state.memory, address);
    };
    const auto store_frame = [&](std::uint32_t site, std::uint32_t offset, std::uint32_t value) {
        physics_step_detail::w(state.memory, state.observe, pc(site), g[ebp] - offset, 4, value);
    };

    port.at(pc(0x32a895u)); native_crt_stack::push(state, pc(0x32a895u), g[ebp]);
    port.at(pc(0x32a896u)); g[ebp] = g[esp];
    port.at(pc(0x32a898u)); g[esp] = flags.minus(g[esp], stream_offset, 4);
    port.at(pc(0x32a89bu)); native_crt_stack::push(state, pc(0x32a89bu), g[esi]);
    port.at(pc(0x32a89cu)); g[esi] = read(g[ebp] + 8u);
    port.at(pc(0x32a89fu)); native_crt_stack::push(state, pc(0x32a89fu), g[edi]);
    port.at(pc(0x32a8a0u)); g[eax] = g[ebp] + 0x10u;
    port.at(pc(0x32a8a3u)); native_crt_stack::push(state, pc(0x32a8a3u), g[eax]);
    port.at(pc(0x32a8a4u)); native_crt_stack::push(state, pc(0x32a8a4u), read(g[ebp] + 0xcu));
    port.at(pc(0x32a8a7u)); g[eax] = g[ebp] - stream_offset;
    port.at(pc(0x32a8aau)); native_crt_stack::push(state, pc(0x32a8aau), g[eax]);
    port.at(pc(0x32a8abu)); store_frame(0x32a8abu, remaining_offset, 0x7fffffffu);
    port.at(pc(0x32a8b2u)); store_frame(0x32a8b2u, stream_flags_offset, string_stream_flags);
    port.at(pc(0x32a8b9u)); store_frame(0x32a8b9u, buffer_base_offset, g[esi]);
    port.at(pc(0x32a8bcu)); store_frame(0x32a8bcu, stream_offset, g[esi]);
    call_string_stream(port, pc(0x32a8bfu), pc(0x32a8c4u), pc(0x32d258u), parse);
    finish_string_stream(port, pc(0x32a8c4u), pc(0x32d0b1u), flush);
}

} // namespace halo2::native_tu15_crt_stdio
