#pragma once

#include <optional>

#include "halo2/detail/native_crt_image.hpp"
#include "physics/runtime/native_crt_stack_store.hpp"
#include "physics/runtime/native_tu15_object_tick.hpp"

namespace halo2::native_tu15_crt_stdio {

namespace parser_frame_detail {

template<class Flags>
std::uint32_t transition_state(Flags& flags, std::uint32_t value) {
#if (defined(__i386__) || defined(__x86_64__)) && !defined(_MSC_VER)
    // SAR's observed flags are visible just before the next POP.
    const auto previous = flags.bits();
    auto condition = ((previous & 0xd5u) << 8u) | ((previous >> 11u) & 1u);
    unsigned overflow;
    asm volatile("addb $127,%%al;sahf;sarl $4,%2;seto %%dl;lahf;movzbl %%ah,%%eax"
                 : "+&a"(condition), "=&d"(overflow), "+&r"(value) :: "cc");
    flags.load((condition & 0xd5u) | ((overflow & 1u) << 11u));
    return value;
#else
    return flags.right(value, 4u, 4u, true);
#endif
}

} // namespace parser_frame_detail

// Enter the original cdecl frame or advance its live format cursor. A
// result identifies an original format-state handler. An empty result
// means the parser epilogue consumed its caller's return address.
template<bool Literal, SourcePhysicsContactImage Image = SourcePhysicsContactImage::TitleUpdate15,
         class State>
std::optional<std::uint32_t> decode_parser_state(State& state, std::uint32_t entry) {
    using Address = native_crt_image::Addresses<Image>;
    using namespace native_object_tick_detail::boundary;
    constexpr auto pc = Address::crt;
    constexpr auto begin = pc(0x32d258u);
    constexpr auto fetch = pc(0x32d9aau);
    if (entry != begin && entry != fetch)
        throw std::runtime_error("Unverified CRT parser frame entry");

    constexpr auto class_table = Address::data(0x41f7a8u, 0x41bd38u);
    constexpr auto transition_table = Address::data(0x41f7c8u, 0x41bd58u);
    constexpr auto dispatch_table = pc(0x32d9bfu);
    constexpr std::uint32_t format = 0xcu;
    constexpr std::uint32_t length = 0u - 0x10u;
    constexpr std::uint32_t count = 0u - 0x14u;
    constexpr std::uint32_t allocation = 0u - 0x28u;
    constexpr std::uint32_t previous_state = 0u - 0x34u;
    Port<State, true, Literal> port{state, nullptr, nullptr, {}};
    auto& g = port.gp;
    auto& flags = port.flags;
    const auto at = [&](std::uint32_t site) { port.at(pc(site)); };
    const auto read = [&](std::uint32_t address, unsigned width = 4u) {
        return physics_step_detail::r(state.memory, address, width);
    };
    const auto store = [&](std::uint32_t site, std::uint32_t offset, unsigned reg) {
        at(site);
        physics_step_detail::w(state.memory, state.observe, pc(site), g[ebp] + offset, 4, g[reg]);
    };
    const auto push = [&](std::uint32_t site, unsigned reg) {
        at(site);
        native_crt_stack::push(state, pc(site), g[reg]);
    };
    const auto finish = [&](bool restore_character_registers) {
        if (restore_character_registers) {
            g[edi] = port.pop(pc(0x32d9b7u));
            g[esi] = port.pop(pc(0x32d9b8u));
        }
        at(0x32d9b9u); g[eax] = read(g[ebp] + count);
        g[ebx] = port.pop(pc(0x32d9bcu));
        at(0x32d9bdu);
        const auto previous_frame = read(g[ebp]);
        g[esp] = g[ebp] + 4u;
        g[ebp] = previous_frame;
        port.ret(pc(0x32d9beu), 0u);
        return std::nullopt;
    };
    const auto signed_byte = [](std::uint32_t value) {
        return std::uint32_t(std::bit_cast<std::int8_t>(std::uint8_t(value)));
    };

    bool fetch_next = entry == fetch;
    if (!fetch_next) {
        push(0x32d258u, ebp);
        at(0x32d259u); g[ebp] = g[esp];
        at(0x32d25bu); g[esp] = flags.minus(g[esp], 0x250u, 4);
        at(0x32d261u); g[eax] = read(g[ebp] + format);
        at(0x32d264u); g[ecx] = flags.logic(0, 4);
        push(0x32d266u, ebx);
        at(0x32d267u); state.set(ebx, read(g[eax], 1), 1, 0);
        at(0x32d269u); flags.logic(g[ebx] & 0xffu, 1);
        store(0x32d26bu, length, ecx);
        store(0x32d26eu, count, ecx);
        store(0x32d271u, allocation, ecx);
        at(0x32d274u);
        if (flags.zf) return finish(false);
        push(0x32d27au, esi);
        push(0x32d27bu, edi);
        at(0x32d27cu); g[edi] = g[eax];
        at(0x32d27eu);
    }

    for (;;) {
        if (fetch_next) {
            at(0x32d9aau); g[edi] = read(g[ebp] + format);
            at(0x32d9adu); state.set(ebx, read(g[edi], 1), 1, 0);
            at(0x32d9afu); flags.logic(g[ebx] & 0xffu, 1);
            at(0x32d9b1u);
            if (flags.zf) return finish(true);
            at(0x32d280u); g[ecx] = read(g[ebp] + previous_state);
        }
        at(0x32d283u); g[edi] = flags.increment(g[edi], 4, false);
        at(0x32d284u); flags.minus(read(g[ebp] + count), 0, 4);
        store(0x32d288u, format, edi);
        at(0x32d28bu);
        if (flags.sf != flags.of) return finish(true);

        at(0x32d291u); flags.minus(g[ebx], 0x20u, 1);
        at(0x32d294u);
        bool ordinary_byte = flags.sf != flags.of;
        if (!ordinary_byte) {
            at(0x32d296u); flags.minus(g[ebx], 0x78u, 1);
            at(0x32d299u); ordinary_byte = !flags.zf && flags.sf == flags.of;
        }
        if (ordinary_byte) {
            at(0x32d2aau); g[eax] = flags.logic(0, 4);
        } else {
            at(0x32d29bu); g[eax] = signed_byte(g[ebx]);
            at(0x32d29eu); g[eax] = signed_byte(read(class_table + g[eax], 1));
            at(0x32d2a5u); g[eax] = flags.logic(g[eax] & 0xfu, 4);
            at(0x32d2a8u);
        }
        at(0x32d2acu); g[eax] = signed_byte(read(transition_table + g[ecx] + g[eax] * 8u, 1));
        at(0x32d2b4u); native_crt_stack::push(state, pc(0x32d2b4u), 7u);
        at(0x32d2b6u); g[eax] = parser_frame_detail::transition_state(flags, g[eax]);
        g[ecx] = port.pop(pc(0x32d2b9u));
        at(0x32d2bau); flags.minus(g[eax], g[ecx], 4);
        store(0x32d2bcu, previous_state, eax);
        at(0x32d2bfu);
        if (flags.cf || flags.zf) break;
        fetch_next = true;
    }

    at(0x32d2c5u);
    const auto target = read(dispatch_table + g[eax] * 4u);
    switch (target) {
    case pc(0x32d44au):
    case pc(0x32d2ccu):
    case pc(0x32d2e9u):
    case pc(0x32d335u):
    case pc(0x32d370u):
    case pc(0x32d379u):
    case pc(0x32d3b1u):
    case pc(0x32d483u):
        return target;
    default:
        throw std::runtime_error("Required original solver dispatch target unavailable");
    }
}

} // namespace halo2::native_tu15_crt_stdio
