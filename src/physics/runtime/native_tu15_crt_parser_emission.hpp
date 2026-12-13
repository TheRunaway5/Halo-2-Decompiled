#pragma once

#include "halo2/detail/native_crt_image.hpp"
#include "physics/runtime/native_crt_stack_store.hpp"
#include "physics/runtime/native_tu15_object_tick.hpp"

namespace halo2::native_tu15_crt_stdio {

// Decoded conversion tail. This body starts in the existing parser frame
// and ends immediately before the parser fetches the next format byte.
template<bool Literal, SourcePhysicsContactImage Image = SourcePhysicsContactImage::TitleUpdate15,
         class State, class Repeat, class Span, class Convert, class Release>
std::uint32_t emit_parsed_conversion(State &state, std::uint32_t entry, Repeat repeat, Span span,
                                     Convert convert, Release release) {
    using namespace native_object_tick_detail::boundary;
    constexpr auto pc = native_crt_image::Addresses<Image>::crt;
    constexpr auto emit_entry = pc(0x32d8a8u);
    constexpr auto cleanup_entry = pc(0x32d997u);
    if (entry != emit_entry && entry != cleanup_entry)
        throw std::runtime_error("Unverified CRT formatting emission entry");

    constexpr std::uint32_t stream = 8u;
    constexpr std::uint32_t format_flags = 0u - 4u;
    constexpr std::uint32_t data = 0u - 0xcu;
    constexpr std::uint32_t length = 0u - 0x10u;
    constexpr std::uint32_t counter = 0u - 0x14u;
    constexpr std::uint32_t prefix = 0u - 0x18u;
    constexpr std::uint32_t prefix_length = 0u - 0x1cu;
    constexpr std::uint32_t width = 0u - 0x20u;
    constexpr std::uint32_t wide = 0u - 0x24u;
    constexpr std::uint32_t allocation = 0u - 0x28u;
    constexpr std::uint32_t suppress = 0u - 0x30u;
    constexpr std::uint32_t wide_remaining = 0u - 0x3cu;
    constexpr std::uint32_t converted = 0u - 0x50u;
    Port<State, true, Literal> port{state, nullptr, nullptr, {}};
    auto &g = port.gp;
    auto &flags = port.flags;
    const auto at = [&](std::uint32_t site) { port.at(pc(site)); };
    const auto read = [&](std::uint32_t offset, unsigned size = 4u) {
        return physics_step_detail::r(state.memory, g[ebp] + offset, size);
    };
    const auto write = [&](std::uint32_t site, std::uint32_t offset, std::uint32_t value, unsigned size = 4u) {
        physics_step_detail::w(state.memory, state.observe, pc(site), g[ebp] + offset, size, value);
    };
    const auto push = [&](std::uint32_t site, auto value) {
        at(site);
        native_crt_stack::push(state, pc(site), value());
    };
    const auto call = [&](std::uint32_t site, std::uint32_t resume, auto &child) {
        push(site, [&] { return pc(resume); });
        child(state);
    };
    const auto pop_ecx = [&](std::uint32_t site) { g[ecx] = port.pop(pc(site)); };
    const auto discard_repeat_arguments = [&](std::uint32_t site) {
        at(site);
        g[esp] = flags.plus(g[esp], 0xcu, 4);
    };

    bool should_emit = entry == emit_entry;
    if (should_emit) {
        at(0x32d8a8u); flags.minus(read(suppress), 0, 4);
        at(0x32d8acu); should_emit = flags.zf;
    }
    if (should_emit) {
        at(0x32d8b2u); g[ebx] = read(format_flags);
        at(0x32d8b5u); flags.logic(g[ebx] & 0x40u, 1);
        at(0x32d8b8u);
        if (!flags.zf) {
            bool sign_prefix = true;
            at(0x32d8bau); flags.logic((g[ebx] >> 8u) & 1u, 1);
            at(0x32d8bdu);
            if (!flags.zf) {
                at(0x32d8bfu); write(0x32d8bfu, prefix, '-', 1);
                at(0x32d8c3u);
            } else {
                at(0x32d8c5u); flags.logic(g[ebx] & 1u, 1);
                at(0x32d8c8u);
                if (!flags.zf) {
                    at(0x32d8cau); write(0x32d8cau, prefix, '+', 1);
                    at(0x32d8ceu);
                } else {
                    at(0x32d8d0u); flags.logic(g[ebx] & 2u, 1);
                    at(0x32d8d3u);
                    sign_prefix = !flags.zf;
                    if (sign_prefix) {
                        at(0x32d8d5u); write(0x32d8d5u, prefix, ' ', 1);
                    }
                }
            }
            if (sign_prefix) {
                at(0x32d8d9u); write(0x32d8d9u, prefix_length, 1);
            }
        }

        at(0x32d8e0u); g[esi] = read(width);
        at(0x32d8e3u); g[esi] = flags.minus(g[esi], read(prefix_length), 4);
        at(0x32d8e6u); g[esi] = flags.minus(g[esi], read(length), 4);
        at(0x32d8e9u); flags.logic(g[ebx] & 0xcu, 1);
        at(0x32d8ecu);
        if (flags.zf) {
            push(0x32d8eeu, [&] { return read(stream); });
            at(0x32d8f1u); g[eax] = g[ebp] + counter;
            push(0x32d8f4u, [&] { return g[esi]; });
            push(0x32d8f5u, [] { return 0x20u; });
            call(0x32d8f7u, 0x32d8fcu, repeat);
            discard_repeat_arguments(0x32d8fcu);
        }

        push(0x32d8ffu, [&] { return read(prefix_length); });
        at(0x32d902u); g[edi] = read(stream);
        at(0x32d905u); g[eax] = g[ebp] + counter;
        at(0x32d908u); g[ecx] = g[ebp] + prefix;
        call(0x32d90bu, 0x32d910u, span);
        at(0x32d910u); flags.logic(g[ebx] & 8u, 1);
        pop_ecx(0x32d913u);
        at(0x32d914u);
        if (!flags.zf) {
            at(0x32d916u); flags.logic(g[ebx] & 4u, 1);
            at(0x32d919u);
            if (flags.zf) {
                push(0x32d91bu, [&] { return g[edi]; });
                push(0x32d91cu, [&] { return g[esi]; });
                push(0x32d91du, [] { return 0x30u; });
                at(0x32d91fu); g[eax] = g[ebp] + counter;
                call(0x32d922u, 0x32d927u, repeat);
                discard_repeat_arguments(0x32d927u);
            }
        }

        at(0x32d92au); flags.minus(read(wide), 0, 4);
        at(0x32d92eu);
        bool narrow_lane = flags.zf;
        if (!narrow_lane) {
            at(0x32d930u); flags.minus(read(length), 0, 4);
            at(0x32d934u); narrow_lane = flags.zf || flags.sf != flags.of;
        }
        if (narrow_lane) {
            push(0x32d971u, [&] { return read(length); });
            at(0x32d974u); g[ecx] = read(data);
            at(0x32d977u); g[eax] = g[ebp] + counter;
            call(0x32d97au, 0x32d97fu, span);
            pop_ecx(0x32d97fu);
        } else {
            at(0x32d936u); g[eax] = read(length);
            at(0x32d939u); g[ebx] = read(data);
            at(0x32d93cu); write(0x32d93cu, wide_remaining, g[eax]);
            for (;;) {
                at(0x32d93fu); write(0x32d93fu, wide_remaining, flags.increment(read(wide_remaining), 4, true));
                at(0x32d942u); g[eax] = flags.logic(0, 4);
                at(0x32d944u); state.set(eax, physics_step_detail::r(state.memory, g[ebx], 2), 2, 0);
                push(0x32d947u, [&] { return g[eax]; });
                at(0x32d948u); g[eax] = g[ebp] + converted;
                push(0x32d94bu, [&] { return g[eax]; });
                call(0x32d94cu, 0x32d951u, convert);
                at(0x32d951u); g[ebx] = flags.increment(g[ebx], 4, false);
                pop_ecx(0x32d952u);
                at(0x32d953u); g[ebx] = flags.increment(g[ebx], 4, false);
                at(0x32d954u); flags.logic(g[eax], 4);
                pop_ecx(0x32d956u);
                at(0x32d957u);
                if (flags.zf || flags.sf != flags.of) break;
                at(0x32d959u); g[edi] = read(stream);
                push(0x32d95cu, [&] { return g[eax]; });
                at(0x32d95du); g[eax] = g[ebp] + counter;
                at(0x32d960u); g[ecx] = g[ebp] + converted;
                call(0x32d963u, 0x32d968u, span);
                at(0x32d968u); flags.minus(read(wide_remaining), 0, 4);
                pop_ecx(0x32d96cu);
                at(0x32d96du);
                if (flags.zf) {
                    at(0x32d96fu);
                    break;
                }
            }
        }

        at(0x32d980u); flags.logic(read(format_flags, 1) & 4u, 1);
        at(0x32d984u);
        if (!flags.zf) {
            push(0x32d986u, [&] { return read(stream); });
            at(0x32d989u); g[eax] = g[ebp] + counter;
            push(0x32d98cu, [&] { return g[esi]; });
            push(0x32d98du, [] { return 0x20u; });
            call(0x32d98fu, 0x32d994u, repeat);
            discard_repeat_arguments(0x32d994u);
        }
    }

    at(0x32d997u); flags.minus(read(allocation), 0, 4);
    at(0x32d99bu);
    if (!flags.zf) {
        push(0x32d99du, [&] { return read(allocation); });
        call(0x32d9a0u, 0x32d9a5u, release);
        at(0x32d9a5u);
        (void)read(allocation);
        write(0x32d9a5u, allocation, flags.logic(0, 4));
        pop_ecx(0x32d9a9u);
    }
    return pc(0x32d9aau);
}

} // namespace halo2::native_tu15_crt_stdio
