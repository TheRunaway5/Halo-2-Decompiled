#pragma once

#include "physics/runtime/native_tu15_crt_exit.hpp"

namespace halo2::native_tu15_crt_stdio {
using namespace native_tu15_crt_exit;

inline constexpr std::uint32_t static_stream_count = 20u;

template<bool Literal, bool Release, SourcePhysicsContactImage Image = SourcePhysicsContactImage::TitleUpdate15, class State, class Route>
void stream_lock_by_index(State &state, Route route) {
    using Address = native_crt_image::Addresses<Image>;
    constexpr auto pc = [](std::uint32_t acquire) {
        return Address::crt(acquire + (Release ? 0x52u : 0u));
    };
    Port<State, true, Literal> p{state, nullptr, nullptr, {}};
    auto &eax_value = p.gp[eax];
    eax_value = p.read(pc(0x32eed5u), p.gp[esp] + 4u, 4);
    p.at(pc(0x32eed9u)); p.flags.minus(eax_value, static_stream_count, 4);
    p.at(pc(0x32eedcu));
    if (p.flags.sf != p.flags.of) {
        p.at(pc(0x32eedeu)); eax_value = p.flags.plus(eax_value, 0x10u, 4);
        p.push(pc(0x32eee1u), eax_value);
        p.call_routed(route, pc(0x32eee2u), pc(0x32eee7u), Address::crt(Release ? 0x330bdeu : 0x330c90u));
        p.gp[ecx] = p.pop(pc(0x32eee7u));
        p.ret(pc(0x32eee8u), 0);
    } else {
        eax_value = p.read(pc(0x32eee9u), p.gp[esp] + 8u, 4);
        p.at(pc(0x32eeedu)); eax_value = p.flags.plus(eax_value, 0x20u, 4);
        p.push(pc(0x32eef0u), eax_value);
        call_cell(p, pc(0x32eef1u), pc(0x32eef7u), Release ? Address::data(0x41b67cu, 0x417bdcu)
                             : Address::data(0x41b680u, 0x417be0u), route);
        p.ret(pc(0x32eef7u), 0);
    }
}

template<bool Literal, std::uint32_t Entry, SourcePhysicsContactImage Image = SourcePhysicsContactImage::TitleUpdate15, class State, class Route>
void release_stream_table(State &state, Route route) {
    using Address = native_crt_image::Addresses<Image>;
    constexpr auto pc = Address::crt;
    Port<State, true, Literal> p{state, nullptr, nullptr, {}};
    p.push(pc(Entry), 1u);
    p.call_routed(route, pc(Entry + 2u), pc(Entry + 7u), pc(0x330bdeu));
    p.gp[ecx] = p.pop(pc(Entry + 7u));
    p.ret(pc(Entry + 8u), 0);
}

template<bool Literal, bool Unwinding, SourcePhysicsContactImage Image = SourcePhysicsContactImage::TitleUpdate15, class State, class Route>
void release_flushed_stream(State &state, Route route) {
    using Address = native_crt_image::Addresses<Image>;
    constexpr auto pc = Address::crt;
    constexpr auto stream_table = Address::data(0x573844u, 0x56b924u);
    Port<State, true, Literal> p{state, nullptr, nullptr, {}};
    auto &g = p.gp;
    if constexpr (Unwinding) {
        p.at(pc(0x32cb2du)); g[edi] = p.flags.logic(0, 4);
        g[esi] = p.read(pc(0x32cb2fu), g[ebp] - 0x20u, 4);
    }
    g[eax] = p.read(pc(0x32cb32u), stream_table, 4);
    push_word(p, pc(0x32cb37u), g[eax] + g[esi] * 4u);
    p.push(pc(0x32cb3au), g[esi]);
    p.call_routed(route, pc(0x32cb3bu), pc(0x32cb40u), pc(0x32ef27u));
    g[ecx] = p.pop(pc(0x32cb40u));
    g[ecx] = p.pop(pc(0x32cb41u));
    p.ret(pc(0x32cb42u), 0);
}

template<class Frame>
void increment_count(Frame &p, std::uint32_t site, std::uint32_t address) {
    const auto previous = p.read(site, address, 4);
    physics_step_detail::w(p.s.memory, p.s.observe, site, address, 4,
                           p.flags.increment(previous, 4, false));
}

template<class Frame>
void complete_protected_stream_walk(Frame &p, std::uint32_t site) {
    const auto level = p.gp[ebp] - 4u;
    (void)p.read(site, level, 4);
    physics_step_detail::w(p.s.memory, p.s.observe, site, level, 4,
                           p.flags.logic(0xffffffffu, 4));
}

template<bool Literal, SourcePhysicsContactImage Image = SourcePhysicsContactImage::TitleUpdate15, class State, class Route>
void flush_streams(State &state, Route route) {
    using Address = native_crt_image::Addresses<Image>;
    constexpr auto pc = Address::crt;
    constexpr auto stream_table = Address::data(0x573844u, 0x56b924u);
    constexpr auto stream_count = Address::data(0x573848u, 0x56b928u);
    Port<State, true, Literal> p{state, nullptr, nullptr, {}};
    auto &g = p.gp;
    auto &flags = p.flags;
    p.push(pc(0x32ca92u), 0x14u);
    p.push(pc(0x32ca94u), Address::data(0x41f720u, 0x41bcb0u));
    p.call_routed(route, pc(0x32ca99u), pc(0x32ca9eu), pc(0x32a6e4u));
    p.at(pc(0x32ca9eu)); g[edi] = flags.logic(0, 4);
    p.store(pc(0x32caa0u), g[ebp] - 0x1cu, 4, g[edi]);
    p.store(pc(0x32caa3u), g[ebp] - 0x24u, 4, g[edi]);
    p.push(pc(0x32caa6u), 1u);
    p.call_routed(route, pc(0x32caa8u), pc(0x32caadu), pc(0x330c90u));
    g[ecx] = p.pop(pc(0x32caadu));
    p.store(pc(0x32caaeu), g[ebp] - 4u, 4, g[edi]);
    p.at(pc(0x32cab1u)); g[esi] = flags.logic(0, 4);

    for (;;) {
        p.store(pc(0x32cab3u), g[ebp] - 0x20u, 4, g[esi]);
        flags.minus(g[esi], p.read(pc(0x32cab6u), stream_count, 4), 4);
        p.at(pc(0x32cabcu));
        if (flags.sf == flags.of) break;
        g[eax] = p.read(pc(0x32cac2u), stream_table, 4);
        g[eax] = p.read(pc(0x32cac7u), g[eax] + g[esi] * 4u, 4);
        p.at(pc(0x32cacau)); flags.minus(g[eax], g[edi], 4);
        p.at(pc(0x32caccu));
        if (!flags.zf) {
            flags.logic(p.read(pc(0x32caceu), g[eax] + 0xcu, 1) & 0x83u, 1);
            p.at(pc(0x32cad2u));
            if (!flags.zf) {
                p.push(pc(0x32cad4u), g[eax]);
                p.push(pc(0x32cad5u), g[esi]);
                p.call_routed(route, pc(0x32cad6u), pc(0x32cadbu), pc(0x32eed5u));
                g[ecx] = p.pop(pc(0x32cadbu));
                g[ecx] = p.pop(pc(0x32cadcu));
                p.at(pc(0x32caddu)); g[edx] = flags.logic(0, 4);
                p.at(pc(0x32cadfu)); g[edx] = flags.increment(g[edx], 4, false);
                p.store(pc(0x32cae0u), g[ebp] - 4u, 4, g[edx]);
                g[eax] = p.read(pc(0x32cae3u), stream_table, 4);
                g[eax] = p.read(pc(0x32cae8u), g[eax] + g[esi] * 4u, 4);
                g[ecx] = p.read(pc(0x32caebu), g[eax] + 0xcu, 4);
                p.at(pc(0x32caeeu)); flags.logic(g[ecx] & 0x83u, 1);
                p.at(pc(0x32caf1u));
                if (!flags.zf) {
                    flags.minus(p.read(pc(0x32caf3u), g[ebp] + 8u, 4), g[edx], 4);
                    p.at(pc(0x32caf6u));
                    if (flags.zf) {
                        p.push(pc(0x32caf8u), g[eax]);
                        p.call_routed(route, pc(0x32caf9u), pc(0x32cafeu), pc(0x32ca64u));
                        g[ecx] = p.pop(pc(0x32cafeu));
                        p.at(pc(0x32caffu)); flags.minus(g[eax], 0xffffffffu, 4);
                        p.at(pc(0x32cb02u));
                        if (!flags.zf) {
                            increment_count(p, pc(0x32cb04u), g[ebp] - 0x1cu);
                            p.at(pc(0x32cb07u));
                        }
                    } else {
                        flags.minus(p.read(pc(0x32cb09u), g[ebp] + 8u, 4), g[edi], 4);
                        p.at(pc(0x32cb0cu));
                        if (flags.zf) {
                            p.at(pc(0x32cb0eu)); flags.logic(g[ecx] & 2u, 1);
                            p.at(pc(0x32cb11u));
                            if (!flags.zf) {
                                p.push(pc(0x32cb13u), g[eax]);
                                p.call_routed(route, pc(0x32cb14u), pc(0x32cb19u), pc(0x32ca64u));
                                g[ecx] = p.pop(pc(0x32cb19u));
                                p.at(pc(0x32cb1au)); flags.minus(g[eax], 0xffffffffu, 4);
                                p.at(pc(0x32cb1du));
                                if (flags.zf) {
                                    const auto address = g[ebp] - 0x24u;
                                    const auto status = p.read(pc(0x32cb1fu), address, 4);
                                    physics_step_detail::w(state.memory, state.observe, pc(0x32cb1fu), address, 4,
                                                           flags.logic(status | g[eax], 4));
                                }
                            }
                        }
                    }
                }
                p.store(pc(0x32cb22u), g[ebp] - 4u, 4, g[edi]);
                p.call_routed(route, pc(0x32cb25u), pc(0x32cb2au), pc(0x32cb32u));
            }
        }
        p.at(pc(0x32cb2au)); g[esi] = flags.increment(g[esi], 4, false);
        p.at(pc(0x32cb2bu));
    }

    complete_protected_stream_walk(p, pc(0x32cb43u));
    p.call_routed(route, pc(0x32cb47u), pc(0x32cb4cu), pc(0x32cb5eu));
    flags.minus(p.read(pc(0x32cb4cu), g[ebp] + 8u, 4), 1u, 4);
    g[eax] = p.read(pc(0x32cb50u), g[ebp] - 0x1cu, 4);
    p.at(pc(0x32cb53u));
    if (!flags.zf) g[eax] = p.read(pc(0x32cb55u), g[ebp] - 0x24u, 4);
    p.call_routed(route, pc(0x32cb58u), pc(0x32cb5du), pc(0x32a71fu));
    p.ret(pc(0x32cb5du), 0);
}

template<bool Literal, SourcePhysicsContactImage Image = SourcePhysicsContactImage::TitleUpdate15, class State, class Route>
void flush_all_streams(State &state, Route route) {
    using Address = native_crt_image::Addresses<Image>;
    constexpr auto pc = Address::crt;
    Port<State, true, Literal> p{state, nullptr, nullptr, {}};
    p.push(pc(0x32cbb7u), 1u);
    p.call_routed(route, pc(0x32cbb9u), pc(0x32cbbeu), pc(0x32ca92u));
    p.gp[ecx] = p.pop(pc(0x32cbbeu));
    p.ret(pc(0x32cbbfu), 0);
}

template<bool Literal, SourcePhysicsContactImage Image = SourcePhysicsContactImage::TitleUpdate15, class State, class Route>
void close_nonstandard_streams(State &state, Route route) {
    using Address = native_crt_image::Addresses<Image>;
    constexpr auto pc = Address::crt;
    constexpr auto stream_table = Address::data(0x573844u, 0x56b924u);
    constexpr auto stream_count = Address::data(0x573848u, 0x56b928u);
    Port<State, true, Literal> p{state, nullptr, nullptr, {}};
    auto &g = p.gp;
    auto &flags = p.flags;
    p.push(pc(0x3323d0u), 0x10u);
    p.push(pc(0x3323d2u), Address::data(0x420670u, 0x41cc00u));
    p.call_routed(route, pc(0x3323d7u), pc(0x3323dcu), pc(0x32a6e4u));
    p.at(pc(0x3323dcu)); g[edi] = flags.logic(0, 4);
    p.store(pc(0x3323deu), g[ebp] - 0x1cu, 4, g[edi]);
    p.push(pc(0x3323e1u), 1u);
    p.call_routed(route, pc(0x3323e3u), pc(0x3323e8u), pc(0x330c90u));
    g[ecx] = p.pop(pc(0x3323e8u));
    p.store(pc(0x3323e9u), g[ebp] - 4u, 4, g[edi]);
    p.push(pc(0x3323ecu), 3u);
    g[esi] = p.pop(pc(0x3323eeu));
    for (;;) {
        p.store(pc(0x3323efu), g[ebp] - 0x20u, 4, g[esi]);
        flags.minus(g[esi], p.read(pc(0x3323f2u), stream_count, 4), 4);
        p.at(pc(0x3323f8u));
        if (flags.sf == flags.of) break;
        g[eax] = p.read(pc(0x3323fau), stream_table, 4);
        g[eax] = p.read(pc(0x3323ffu), g[eax] + g[esi] * 4u, 4);
        p.at(pc(0x332402u)); flags.minus(g[eax], g[edi], 4);
        p.at(pc(0x332404u));
        if (!flags.zf) {
            flags.logic(p.read(pc(0x332406u), g[eax] + 0xcu, 1) & 0x83u, 1);
            p.at(pc(0x33240au));
            if (!flags.zf) {
                p.push(pc(0x33240cu), g[eax]);
                p.call_routed(route, pc(0x33240du), pc(0x332412u), pc(0x32bd71u));
                g[ecx] = p.pop(pc(0x332412u));
                p.at(pc(0x332413u)); flags.minus(g[eax], 0xffffffffu, 4);
                p.at(pc(0x332416u));
                if (!flags.zf) increment_count(p, pc(0x332418u), g[ebp] - 0x1cu);
            }
            p.at(pc(0x33241bu)); flags.minus(g[esi], static_stream_count, 4);
            p.at(pc(0x33241eu));
            if (flags.sf == flags.of) {
                g[eax] = p.read(pc(0x332420u), stream_table, 4);
                push_word(p, pc(0x332425u), g[eax] + g[esi] * 4u);
                p.call_routed(route, pc(0x332428u), pc(0x33242du), pc(0x32ed91u));
                g[ecx] = p.pop(pc(0x33242du));
                g[eax] = p.read(pc(0x33242eu), stream_table, 4);
                p.store(pc(0x332433u), g[eax] + g[esi] * 4u, 4, g[edi]);
            }
        }
        p.at(pc(0x332436u)); g[esi] = flags.increment(g[esi], 4, false);
        p.at(pc(0x332437u));
    }
    complete_protected_stream_walk(p, pc(0x332439u));
    p.call_routed(route, pc(0x33243du), pc(0x332442u), pc(0x33244bu));
    g[eax] = p.read(pc(0x332442u), g[ebp] - 0x1cu, 4);
    p.call_routed(route, pc(0x332445u), pc(0x33244au), pc(0x32a71fu));
    p.ret(pc(0x33244au), 0);
}

template<bool Literal, SourcePhysicsContactImage Image = SourcePhysicsContactImage::TitleUpdate15, class State, class Route>
void finalize_streams(State &state, Route route) {
    using Address = native_crt_image::Addresses<Image>;
    constexpr auto pc = Address::crt;
    Port<State, true, Literal> p{state, nullptr, nullptr, {}};
    p.call_routed(route, pc(0x32ee92u), pc(0x32ee97u), pc(0x32cbb7u));
    p.flags.minus(p.read(pc(0x32ee97u), Address::data(0x48d524u, 0x488224u), 1), 0, 1);
    p.at(pc(0x32ee9eu));
    if (p.flags.zf) p.ret(pc(0x32eea5u), 0);
    else {
        p.at(pc(0x32eea0u));
        close_nonstandard_streams<Literal, Image>(state, route);
    }
}
} // namespace halo2::native_tu15_crt_stdio
