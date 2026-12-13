#pragma once

#include "physics/runtime/native_tu15_crt_exit.hpp"

namespace halo2::native_tu15_crt_stdio {
using namespace native_tu15_crt_exit;

template<class Frame>
void clear_stream_word(Frame &p, std::uint32_t site, std::uint32_t address) {
    (void)p.read(site, address, 4);
    physics_step_detail::w(p.s.memory, p.s.observe, site, address, 4, p.flags.logic(0, 4));
}

template<bool Literal, bool Release, SourcePhysicsContactImage Image = SourcePhysicsContactImage::TitleUpdate15,
         class State, class Route>
void stream_lock_by_pointer(State &state, Route route) {
    using Address = native_crt_image::Addresses<Image>;
    constexpr auto pc = [](std::uint32_t acquire) { return Address::crt(acquire + (Release ? 0x52u : 0u)); };
    constexpr auto first = Address::data(0x46e660u, 0x4695a0u);
    constexpr auto last = Address::data(0x46e8c0u, 0x469800u);
    Port<State, true, Literal> p{state, nullptr, nullptr, {}};
    auto &g = p.gp;
    g[eax] = p.read(pc(0x32eea6u), g[esp] + 4u, 4);
    p.at(pc(0x32eeaau)); g[ecx] = first;
    p.at(pc(0x32eeafu)); p.flags.minus(g[eax], g[ecx], 4);
    p.at(pc(0x32eeb1u));
    if (!p.flags.cf) {
        p.at(pc(0x32eeb3u)); p.flags.minus(g[eax], last, 4);
        p.at(pc(0x32eeb8u));
        if (p.flags.cf || p.flags.zf) {
            p.at(pc(0x32eebau)); g[eax] = p.flags.minus(g[eax], g[ecx], 4);
            p.at(pc(0x32eebcu)); g[eax] = p.flags.right(g[eax], 5, 4, true);
            p.at(pc(0x32eebfu)); g[eax] = p.flags.plus(g[eax], 0x10u, 4);
            p.push(pc(0x32eec2u), g[eax]);
            p.call_routed(route, pc(0x32eec3u), pc(0x32eec8u), Address::crt(Release ? 0x330bdeu : 0x330c90u));
            g[ecx] = p.pop(pc(0x32eec8u));
            p.ret(pc(0x32eec9u), 0);
            return;
        }
    }
    p.at(pc(0x32eecau)); g[eax] = p.flags.plus(g[eax], 0x20u, 4);
    p.push(pc(0x32eecdu), g[eax]);
    constexpr auto cell = Release ? Address::data(0x41b67cu, 0x417bdcu) : Address::data(0x41b680u, 0x417be0u);
    call_cell(p, pc(0x32eeceu), pc(0x32eed4u), cell, route);
    p.ret(pc(0x32eed4u), 0);
}

template<bool Literal, bool Unwinding, SourcePhysicsContactImage Image = SourcePhysicsContactImage::TitleUpdate15,
         class State, class Route>
void release_closing_stream(State &state, Route route) {
    constexpr auto pc = native_crt_image::Addresses<Image>::crt;
    Port<State, true, Literal> p{state, nullptr, nullptr, {}};
    if constexpr (Unwinding)
        p.gp[esi] = p.read(pc(0x32bdb7u), p.gp[ebp] + 8u, 4);
    p.push(pc(0x32bdbau), p.gp[esi]);
    p.call_routed(route, pc(0x32bdbbu), pc(0x32bdc0u), pc(0x32eef8u));
    p.gp[ecx] = p.pop(pc(0x32bdc0u));
    p.ret(pc(0x32bdc1u), 0);
}

template<bool Literal, SourcePhysicsContactImage Image = SourcePhysicsContactImage::TitleUpdate15,
         class State, class Route>
void flush_buffer(State &state, Route route) {
    constexpr auto pc = native_crt_image::Addresses<Image>::crt;
    Port<State, true, Literal> p{state, nullptr, nullptr, {}};
    auto &g = p.gp;
    auto &flags = p.flags;
    p.push(pc(0x32ca07u), g[ebx]);
    p.push(pc(0x32ca08u), g[esi]);
    g[esi] = p.read(pc(0x32ca09u), g[esp] + 0xcu, 4);
    g[eax] = p.read(pc(0x32ca0du), g[esi] + 0xcu, 4);
    p.at(pc(0x32ca10u)); g[ecx] = g[eax];
    p.at(pc(0x32ca12u)); g[ecx] = (g[ecx] & 0xffffff00u) | flags.logic(g[ecx] & 3u, 1);
    p.at(pc(0x32ca15u)); g[ebx] = flags.logic(0, 4);
    p.at(pc(0x32ca17u)); flags.minus(g[ecx], 2u, 1);
    p.at(pc(0x32ca1au));
    if (flags.zf) {
        p.at(pc(0x32ca1cu)); flags.logic(g[eax] & 0x108u, 2);
        p.at(pc(0x32ca20u));
        if (!flags.zf) {
            g[eax] = p.read(pc(0x32ca22u), g[esi] + 8u, 4);
            p.push(pc(0x32ca25u), g[edi]);
            g[edi] = p.read(pc(0x32ca26u), g[esi], 4);
            p.at(pc(0x32ca28u)); g[edi] = flags.minus(g[edi], g[eax], 4);
            p.at(pc(0x32ca2au)); flags.logic(g[edi], 4);
            p.at(pc(0x32ca2cu));
            if (!flags.zf && flags.sf == flags.of) {
                p.push(pc(0x32ca2eu), g[edi]);
                p.push(pc(0x32ca2fu), g[eax]);
                push_word(p, pc(0x32ca30u), g[esi] + 0x10u);
                p.call_routed(route, pc(0x32ca33u), pc(0x32ca38u), pc(0x330ac1u));
                p.at(pc(0x32ca38u)); g[esp] = flags.plus(g[esp], 0xcu, 4);
                p.at(pc(0x32ca3bu)); flags.minus(g[eax], g[edi], 4);
                p.at(pc(0x32ca3du));
                if (flags.zf) {
                    g[eax] = p.read(pc(0x32ca3fu), g[esi] + 0xcu, 4);
                    p.at(pc(0x32ca42u)); flags.logic(g[eax], 1);
                    p.at(pc(0x32ca44u));
                    if (flags.sf) {
                        p.at(pc(0x32ca46u)); g[eax] = flags.logic(g[eax] & ~2u, 4);
                        p.store(pc(0x32ca49u), g[esi] + 0xcu, 4, g[eax]);
                        p.at(pc(0x32ca4cu));
                    }
                } else {
                    const auto value = p.read(pc(0x32ca4eu), g[esi] + 0xcu, 4);
                    physics_step_detail::w(state.memory, state.observe, pc(0x32ca4eu), g[esi] + 0xcu, 4,
                                           flags.logic(value | 0x20u, 4));
                    p.at(pc(0x32ca52u)); g[ebx] = flags.logic(0xffffffffu, 4);
                }
            }
            g[edi] = p.pop(pc(0x32ca55u));
        }
    }
    g[eax] = p.read(pc(0x32ca56u), g[esi] + 8u, 4);
    clear_stream_word(p, pc(0x32ca59u), g[esi] + 4u);
    p.store(pc(0x32ca5du), g[esi], 4, g[eax]);
    g[esi] = p.pop(pc(0x32ca5fu));
    p.at(pc(0x32ca60u)); g[eax] = g[ebx];
    g[ebx] = p.pop(pc(0x32ca62u));
    p.ret(pc(0x32ca63u), 0);
}

template<bool Literal, SourcePhysicsContactImage Image = SourcePhysicsContactImage::TitleUpdate15,
         class State, class Route>
void flush_stream(State &state, Route route) {
    constexpr auto pc = native_crt_image::Addresses<Image>::crt;
    Port<State, true, Literal> p{state, nullptr, nullptr, {}};
    auto &g = p.gp;
    p.push(pc(0x32ca64u), g[esi]);
    g[esi] = p.read(pc(0x32ca65u), g[esp] + 8u, 4);
    p.push(pc(0x32ca69u), g[esi]);
    p.call_routed(route, pc(0x32ca6au), pc(0x32ca6fu), pc(0x32ca07u));
    p.at(pc(0x32ca6fu)); p.flags.logic(g[eax], 4);
    g[ecx] = p.pop(pc(0x32ca71u));
    p.at(pc(0x32ca72u));
    if (!p.flags.zf) {
        p.at(pc(0x32ca74u)); g[eax] = p.flags.logic(0xffffffffu, 4);
        g[esi] = p.pop(pc(0x32ca77u));
        p.ret(pc(0x32ca78u), 0);
        return;
    }
    p.flags.logic(p.read(pc(0x32ca79u), g[esi] + 0xdu, 1) & 0x40u, 1);
    p.at(pc(0x32ca7du));
    if (!p.flags.zf) {
        push_word(p, pc(0x32ca7fu), g[esi] + 0x10u);
        p.call_routed(route, pc(0x32ca82u), pc(0x32ca87u), pc(0x3319abu));
        g[ecx] = p.pop(pc(0x32ca87u));
        p.at(pc(0x32ca88u)); g[eax] = p.flags.minus(0, g[eax], 4);
        p.at(pc(0x32ca8au)); g[eax] = p.flags.borrow(g[eax], g[eax], 4);
        g[esi] = p.pop(pc(0x32ca8cu));
        p.ret(pc(0x32ca8du), 0);
        return;
    }
    p.at(pc(0x32ca8eu)); g[eax] = p.flags.logic(0, 4);
    g[esi] = p.pop(pc(0x32ca90u));
    p.ret(pc(0x32ca91u), 0);
}

template<bool Literal, SourcePhysicsContactImage Image = SourcePhysicsContactImage::TitleUpdate15,
         class State, class Route>
void release_stream_buffer(State &state, Route route) {
    constexpr auto pc = native_crt_image::Addresses<Image>::crt;
    Port<State, true, Literal> p{state, nullptr, nullptr, {}};
    auto &g = p.gp;
    p.push(pc(0x33014eu), g[esi]);
    g[esi] = p.read(pc(0x33014fu), g[esp] + 8u, 4);
    g[eax] = p.read(pc(0x330153u), g[esi] + 0xcu, 4);
    p.at(pc(0x330156u)); p.flags.logic(g[eax] & 0x83u, 1);
    p.at(pc(0x330158u));
    if (!p.flags.zf) {
        p.at(pc(0x33015au)); p.flags.logic(g[eax] & 8u, 1);
        p.at(pc(0x33015cu));
        if (!p.flags.zf) {
            push_word(p, pc(0x33015eu), g[esi] + 8u);
            p.call_routed(route, pc(0x330161u), pc(0x330166u), pc(0x32ed91u));
            const auto flags = p.read(pc(0x330166u), g[esi] + 0xcu, 2);
            physics_step_detail::w(state.memory, state.observe, pc(0x330166u), g[esi] + 0xcu, 2,
                                   p.flags.logic(flags & 0xfbf7u, 2));
            p.at(pc(0x33016cu)); g[eax] = p.flags.logic(0, 4);
            g[ecx] = p.pop(pc(0x33016eu));
            p.store(pc(0x33016fu), g[esi], 4, g[eax]);
            p.store(pc(0x330171u), g[esi] + 8u, 4, g[eax]);
            p.store(pc(0x330174u), g[esi] + 4u, 4, g[eax]);
        }
    }
    g[esi] = p.pop(pc(0x330177u));
    p.ret(pc(0x330178u), 0);
}

template<bool Literal, SourcePhysicsContactImage Image = SourcePhysicsContactImage::TitleUpdate15,
         class State, class Route>
void close_unlocked_stream(State &state, Route route) {
    constexpr auto pc = native_crt_image::Addresses<Image>::crt;
    Port<State, true, Literal> p{state, nullptr, nullptr, {}};
    auto &g = p.gp;
    auto &flags = p.flags;
    p.push(pc(0x32bd25u), g[esi]);
    g[esi] = p.read(pc(0x32bd26u), g[esp] + 8u, 4);
    p.push(pc(0x32bd2au), g[edi]);
    p.at(pc(0x32bd2bu)); g[edi] = flags.logic(0xffffffffu, 4);
    flags.logic(p.read(pc(0x32bd2eu), g[esi] + 0xcu, 1) & 0x83u, 1);
    p.at(pc(0x32bd32u));
    if (!flags.zf) {
        p.push(pc(0x32bd34u), g[esi]);
        p.call_routed(route, pc(0x32bd35u), pc(0x32bd3au), pc(0x32ca07u));
        p.push(pc(0x32bd3au), g[esi]);
        p.at(pc(0x32bd3bu)); g[edi] = g[eax];
        p.call_routed(route, pc(0x32bd3du), pc(0x32bd42u), pc(0x33014eu));
        push_word(p, pc(0x32bd42u), g[esi] + 0x10u);
        p.call_routed(route, pc(0x32bd45u), pc(0x32bd4au), pc(0x3300b3u));
        p.at(pc(0x32bd4au)); g[esp] = flags.plus(g[esp], 0xcu, 4);
        p.at(pc(0x32bd4du)); flags.logic(g[eax], 4);
        p.at(pc(0x32bd4fu));
        if (flags.sf != flags.of) {
            p.at(pc(0x32bd51u)); g[edi] = flags.logic(0xffffffffu, 4);
            p.at(pc(0x32bd54u));
        } else {
            g[eax] = p.read(pc(0x32bd56u), g[esi] + 0x1cu, 4);
            p.at(pc(0x32bd59u)); flags.logic(g[eax], 4);
            p.at(pc(0x32bd5bu));
            if (!flags.zf) {
                p.push(pc(0x32bd5du), g[eax]);
                p.call_routed(route, pc(0x32bd5eu), pc(0x32bd63u), pc(0x32ed91u));
                clear_stream_word(p, pc(0x32bd63u), g[esi] + 0x1cu);
                g[ecx] = p.pop(pc(0x32bd67u));
            }
        }
    }
    clear_stream_word(p, pc(0x32bd68u), g[esi] + 0xcu);
    p.at(pc(0x32bd6cu)); g[eax] = g[edi];
    g[edi] = p.pop(pc(0x32bd6eu));
    g[esi] = p.pop(pc(0x32bd6fu));
    p.ret(pc(0x32bd70u), 0);
}

template<bool Literal, SourcePhysicsContactImage Image = SourcePhysicsContactImage::TitleUpdate15,
         class State, class Route>
void close_stream(State &state, Route route) {
    using Address = native_crt_image::Addresses<Image>;
    constexpr auto pc = Address::crt;
    Port<State, true, Literal> p{state, nullptr, nullptr, {}};
    auto &g = p.gp;
    p.push(pc(0x32bd71u), 0xcu);
    p.push(pc(0x32bd73u), Address::data(0x41f6d0u, 0x41bc60u));
    p.call_routed(route, pc(0x32bd78u), pc(0x32bd7du), pc(0x32a6e4u));
    (void)p.read(pc(0x32bd7du), g[ebp] - 0x1cu, 4);
    physics_step_detail::w(state.memory, state.observe, pc(0x32bd7du), g[ebp] - 0x1cu, 4,
                           p.flags.logic(0xffffffffu, 4));
    g[esi] = p.read(pc(0x32bd81u), g[ebp] + 8u, 4);
    p.flags.logic(p.read(pc(0x32bd84u), g[esi] + 0xcu, 1) & 0x40u, 1);
    p.at(pc(0x32bd88u));
    if (!p.flags.zf) {
        clear_stream_word(p, pc(0x32bd8au), g[esi] + 0xcu);
    } else {
        p.push(pc(0x32bd97u), g[esi]);
        p.call_routed(route, pc(0x32bd98u), pc(0x32bd9du), pc(0x32eea6u));
        g[ecx] = p.pop(pc(0x32bd9du));
        clear_stream_word(p, pc(0x32bd9eu), g[ebp] - 4u);
        p.push(pc(0x32bda2u), g[esi]);
        p.call_routed(route, pc(0x32bda3u), pc(0x32bda8u), pc(0x32bd25u));
        g[ecx] = p.pop(pc(0x32bda8u));
        p.store(pc(0x32bda9u), g[ebp] - 0x1cu, 4, g[eax]);
        (void)p.read(pc(0x32bdacu), g[ebp] - 4u, 4);
        physics_step_detail::w(state.memory, state.observe, pc(0x32bdacu), g[ebp] - 4u, 4,
                               p.flags.logic(0xffffffffu, 4));
        p.call_routed(route, pc(0x32bdb0u), pc(0x32bdb5u), pc(0x32bdbau));
        p.at(pc(0x32bdb5u));
    }
    g[eax] = p.read(pc(0x32bd8eu), g[ebp] - 0x1cu, 4);
    p.call_routed(route, pc(0x32bd91u), pc(0x32bd96u), pc(0x32a71fu));
    p.ret(pc(0x32bd96u), 0);
}
} // namespace halo2::native_tu15_crt_stdio
