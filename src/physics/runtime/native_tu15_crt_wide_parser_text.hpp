#pragma once

#include "halo2/detail/native_crt_image.hpp"
#include "physics/runtime/native_tu15_object_tick.hpp"

namespace halo2::native_tu15_crt_stdio {

// Publish a character or a counted descriptor into the wide formatter's
// text slots. A null descriptor uses the original narrow default string.
template<bool Literal, SourcePhysicsContactImage Image = SourcePhysicsContactImage::TitleUpdate15, class State>
std::uint32_t finalize_wide_parser_text(State& state, std::uint32_t entry) {
    using Address = native_crt_image::Addresses<Image>;
    using namespace native_object_tick_detail::boundary;
    constexpr auto pc = Address::crt;
    constexpr auto emit = pc(0x32e1a7u);
    constexpr auto null_text = Address::data(0x41f824u, 0x41bdb4u);
    constexpr auto arguments = 0x10u;
    constexpr auto text = 0u - 0xcu;
    constexpr auto count = 0u - 0x10u;
    constexpr auto wide = 0u - 0x1cu;
    constexpr auto character = 0u - 0x454u;
    constexpr auto format_high_flags = 0u - 3u;
    Port<State, true, Literal> port{state, nullptr, nullptr, {}};
    auto& g = port.gp;
    auto& flags = port.flags;
    const auto at = [&](std::uint32_t site) { port.at(pc(site)); };
    const auto read = [&](std::uint32_t address, unsigned width = 4) {
        return physics_step_detail::r(state.memory, address, width);
    };
    const auto local = [&](std::uint32_t offset, unsigned width = 4) { return read(g[ebp] + offset, width); };
    const auto store = [&](std::uint32_t site, std::uint32_t offset, unsigned width, std::uint32_t value) {
        physics_step_detail::w(state.memory, state.observe, pc(site), g[ebp] + offset, width, value);
    };
    const auto update = [&](std::uint32_t site, std::uint32_t offset, auto calculate) {
        at(site);
        const auto address = g[ebp] + offset;
        auto completed = flags;
        const auto value = calculate(completed, read(address));
        if (state.observe) {
            const SourcePhysicsContactRecordObserver commit = [&](const auto& record) {
                flags = completed;
                state.observe(record);
            };
            physics_step_detail::w(state.memory, commit, pc(site), address, 4, value);
        } else {
            physics_step_detail::w(state.memory, {}, pc(site), address, 4, value);
            flags = completed;
        }
    };

    switch (entry) {
    case pc(0x32debcu):
        at(0x32debcu); store(0x32debcu, character, 2, g[eax]);
        [[fallthrough]];
    case pc(0x32dec3u):
        at(0x32dec3u); g[eax] = g[ebp] + character;
        at(0x32dec9u); store(0x32dec9u, text, 4, g[eax]);
        at(0x32deccu); store(0x32deccu, count, 4, g[esi]);
        at(0x32decfu);
        return emit;
    case pc(0x32ded4u): {
        update(0x32ded4u, arguments, [](auto& f, auto value) { return f.plus(value, 4, 4); });
        at(0x32ded8u); g[eax] = local(arguments);
        at(0x32dedbu); g[eax] = read(g[eax] - 4u);
        at(0x32dedeu); flags.logic(g[eax], 4);
        at(0x32dee0u);
        bool absent = flags.zf;
        if (!absent) {
            at(0x32dee2u); g[ecx] = read(g[eax] + 4u);
            at(0x32dee5u); flags.logic(g[ecx], 4);
            at(0x32dee7u); absent = flags.zf;
        }
        if (absent) {
            at(0x32df0fu); g[eax] = null_text;
            at(0x32df14u); store(0x32df14u, text, 4, g[eax]);
            at(0x32df17u); g[edx] = g[eax] + 1u;
            do {
                at(0x32df1au); state.set(ecx, read(g[eax], 1), 1, 0);
                at(0x32df1cu); g[eax] = flags.increment(g[eax], 4, false);
                at(0x32df1du); flags.logic(g[ecx], 1);
                at(0x32df1fu);
            } while (!flags.zf);
            at(0x32df21u);
            return pc(0x32dfdeu);
        }

        at(0x32dee9u); flags.logic(local(format_high_flags, 1) & 8u, 1);
        at(0x32deedu);
        g[eax] = std::uint32_t(std::bit_cast<std::int16_t>(std::uint16_t(read(g[eax], 2))));
        at(0x32def0u); store(0x32def0u, text, 4, g[ecx]);
        at(0x32def3u);
        if (flags.zf) {
            update(0x32df06u, wide, [](auto& f, auto) { return f.logic(0, 4); });
            at(0x32df0au);
        } else {
            at(0x32def5u); g[edx] = 0u - (g[eax] >> 31u);
            at(0x32def6u); g[eax] = flags.minus(g[eax], g[edx], 4);
            at(0x32def8u);
#if (defined(__i386__) || defined(__x86_64__)) && !defined(_MSC_VER)
            auto condition = ((flags.bits() & 0xd5u) << 8u) | ((flags.bits() >> 11u) & 1u);
            unsigned overflow;
            asm volatile("addb $127,%%al;sahf;sarl $1,%2;seto %%dl;lahf;movzbl %%ah,%%eax"
                         : "+&a"(condition), "=&d"(overflow), "+&r"(g[eax]) :: "cc");
            flags.load((condition & 0xd5u) | ((overflow & 1u) << 11u));
#else
            g[eax] = flags.right(g[eax], 1, 4, true);
#endif
            at(0x32defau); store(0x32defau, wide, 4, 1u);
            at(0x32df01u);
        }
        [[fallthrough]];
    }
    case pc(0x32e1a4u):
        at(0x32e1a4u); store(0x32e1a4u, count, 4, g[eax]);
        return emit;
    default:
        throw std::runtime_error("Unverified wide CRT parser text entry");
    }
}

} // namespace halo2::native_tu15_crt_stdio
