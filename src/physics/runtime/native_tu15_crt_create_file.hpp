#pragma once

#include "physics/runtime/native_tu15_crt_exit.hpp"

namespace halo2::native_tu15_crt_descriptor {
using namespace native_tu15_crt_exit;

template<bool Literal, SourcePhysicsContactImage Image = SourcePhysicsContactImage::TitleUpdate15,
         class State, class Route>
void create_file(State &state, Route route) {
    using Address = native_crt_image::Addresses<Image>;
    constexpr auto pc = Address::xapi;
    Port<State, true, Literal> p{state, nullptr, nullptr, {}};
    auto &g = p.gp;
    auto &flags = p.flags;
    const auto leave = [&] {
        g[esi] = p.pop(pc(0x2dc7c5u));
        g[ebx] = p.pop(pc(0x2dc7c6u));
        p.at(pc(0x2dc7c7u)); g[esp] = g[ebp]; g[ebp] = state.pop();
        p.ret(pc(0x2dc7c8u), 0x1cu);
    };
    const auto fail = [&] {
        p.at(pc(0x2dc798u)); g[eax] = flags.logic(0xffffffffu, 4);
        p.at(pc(0x2dc79bu));
        leave();
    };

    p.push(pc(0x2dc640u), g[ebp]);
    p.at(pc(0x2dc641u)); g[ebp] = g[esp];
    p.at(pc(0x2dc643u)); g[esp] = flags.minus(g[esp], 0x20u, 4);
    g[eax] = p.read(pc(0x2dc646u), g[ebp] + 0x18u, 4);
    p.at(pc(0x2dc649u)); g[eax] = flags.increment(g[eax], 4, true);
    p.push(pc(0x2dc64au), g[ebx]);
    p.push(pc(0x2dc64bu), g[esi]);
    g[esi] = p.read(pc(0x2dc64cu), g[ebp] + 0xcu, 4);
    p.push(pc(0x2dc64fu), 1u);
    g[ebx] = p.pop(pc(0x2dc651u));
    constexpr std::array disposition_branches{0x2dc652u, 0x2dc655u, 0x2dc658u, 0x2dc65bu, 0x2dc65eu};
    constexpr std::array decrement_sites{0x2dc654u, 0x2dc657u, 0x2dc65au, 0x2dc65du};
    std::size_t disposition = 0;
    for (; disposition < disposition_branches.size(); ++disposition) {
        p.at(pc(disposition_branches[disposition]));
        if (flags.zf) break;
        if (disposition < decrement_sites.size()) {
            p.at(pc(decrement_sites[disposition])); g[eax] = flags.increment(g[eax], 4, true);
        }
    }
    if (disposition < 4u) {
        constexpr std::array store_sites{0x2dc695u, 0x2dc68cu, 0x2dc687u, 0x2dc67eu};
        constexpr std::array values{2u, 5u, 1u, 3u};
        constexpr std::array jumps{0u, 0x2dc693u, 0x2dc68au, 0x2dc685u};
        p.store(pc(store_sites[disposition]), g[ebp] + 0xcu, 4, values[disposition]);
        if (jumps[disposition]) p.at(pc(jumps[disposition]));
    } else {
        bool valid = false;
        if (disposition == 4u) {
            p.at(pc(0x2dc660u)); flags.logic(g[esi] & 0x40000000u, 4);
            p.store(pc(0x2dc666u), g[ebp] + 0xcu, 4, 4u);
            p.at(pc(0x2dc66du)); valid = !flags.zf;
        }
        if (!valid) {
            p.push(pc(0x2dc66fu), 0xc000000du);
            p.call_routed(route, pc(0x2dc674u), pc(0x2dc679u), pc(0x2dbc84u));
            p.at(pc(0x2dc679u));
            fail();
            return;
        }
    }

    p.push(pc(0x2dc69cu), g[edi]);
    g[edi] = p.read(pc(0x2dc69du), g[ebp] + 8u, 4);
    p.push(pc(0x2dc6a0u), g[edi]);
    p.at(pc(0x2dc6a1u)); g[eax] = g[ebp] - 0xcu;
    p.push(pc(0x2dc6a4u), g[eax]);
    call_cell(p, pc(0x2dc6a5u), pc(0x2dc6abu), Address::data(0x41b620u, 0x417b80u), route);
    flags.minus(p.read(pc(0x2dc6abu), g[ebp] - 0xcu, 2), g[ebx] & 0xffffu, 2);
    p.at(pc(0x2dc6afu));
    bool directory_suffix = false;
    if (!flags.cf && !flags.zf) {
        g[eax] = p.read(pc(0x2dc6b1u), g[ebp] - 0xcu, 2);
        flags.minus(p.read(pc(0x2dc6b5u), g[eax] + g[edi] - 1u, 1), 0x5cu, 1);
        p.at(pc(0x2dc6bau)); directory_suffix = flags.zf;
    }
    if (directory_suffix) {
        p.store(pc(0x2dc6bcu), g[ebp] + 8u, 4, g[ebx]);
        p.at(pc(0x2dc6bfu));
    } else {
        (void)p.read(pc(0x2dc6c1u), g[ebp] + 8u, 4);
        physics_step_detail::w(state.memory, state.observe, pc(0x2dc6c1u), g[ebp] + 8u, 4, flags.logic(0, 4));
    }

    g[ecx] = p.read(pc(0x2dc6c5u), g[ebp] + 0x1cu, 4);
    p.at(pc(0x2dc6c8u)); g[eax] = g[ebp] - 0xcu;
    p.store(pc(0x2dc6cbu), g[ebp] - 0x1cu, 4, g[eax]);
    // Pack the authored Win32 flag bits into the kernel CreateOptions word.
    p.at(pc(0x2dc6ceu)); g[eax] = g[ecx];
    p.at(pc(0x2dc6d0u)); g[eax] = flags.right(g[eax], 4, 4, false);
    p.at(pc(0x2dc6d3u)); g[edx] = 0x8000000u;
    p.at(pc(0x2dc6d8u)); g[eax] = flags.logic(g[eax] & g[edx], 4);
    p.at(pc(0x2dc6dau)); g[ebx] = g[ecx];
    p.at(pc(0x2dc6dcu)); g[ebx] = flags.logic(g[ebx] & 0x20000000u, 4);
    p.at(pc(0x2dc6e2u)); g[eax] = flags.logic(g[eax] | g[ebx], 4);
    p.at(pc(0x2dc6e4u)); g[eax] = flags.right(g[eax], 1, 4, false);
    p.at(pc(0x2dc6e6u)); g[ebx] = g[ecx];
    p.at(pc(0x2dc6e8u)); g[ebx] = flags.logic(g[ebx] & g[edx], 4);
    p.at(pc(0x2dc6eau)); g[eax] = flags.logic(g[eax] | g[ebx], 4);
    p.at(pc(0x2dc6ecu)); g[eax] = flags.right(g[eax], 8, 4, false);
    p.at(pc(0x2dc6efu)); g[edx] = g[ecx];
    p.at(pc(0x2dc6f1u)); g[edx] = flags.logic(g[edx] & 0x10000000u, 4);
    p.at(pc(0x2dc6f7u)); g[eax] = flags.logic(g[eax] | g[edx], 4);
    p.at(pc(0x2dc6f9u)); g[eax] = flags.right(g[eax], 6, 4, false);
    p.at(pc(0x2dc6fcu)); g[edi] = g[ecx];
    p.at(pc(0x2dc6feu)); g[edx] = g[ecx];
    p.at(pc(0x2dc700u)); g[edx] = flags.right(g[edx], 0x19, 4, false);
    p.at(pc(0x2dc703u)); g[edi] = flags.logic(g[edi] & 0x2000000u, 4);
    p.at(pc(0x2dc709u)); g[eax] = flags.logic(g[eax] | g[edi], 4);
    p.at(pc(0x2dc70bu)); g[edx] = ~g[edx];
    p.at(pc(0x2dc70du)); g[eax] = flags.right(g[eax], 0xb, 4, false);
    p.at(pc(0x2dc710u)); g[edx] = flags.logic(g[edx] & 0x20u, 4);
    p.at(pc(0x2dc713u)); g[eax] = flags.logic(g[eax] | g[edx], 4);
    p.at(pc(0x2dc715u)); flags.logic(g[ecx] & 0x4000000u, 4);
    p.store(pc(0x2dc71bu), g[ebp] - 0x20u, 4, 0xfffffffdu);
    p.store(pc(0x2dc722u), g[ebp] - 0x18u, 4, 0x40u);
    p.at(pc(0x2dc729u));
    if (!flags.zf) {
        p.at(pc(0x2dc72bu)); g[eax] = flags.logic(g[eax] | 0x1000u, 4);
        p.at(pc(0x2dc730u)); g[esi] = flags.logic(g[esi] | 0x10000u, 4);
    }
    p.at(pc(0x2dc736u)); g[ebx] = flags.logic(0, 4);
    p.at(pc(0x2dc738u)); flags.minus(g[edi], g[ebx], 4);
    g[edi] = p.pop(pc(0x2dc73au));
    p.at(pc(0x2dc73bu));
    if (flags.zf) { p.at(pc(0x2dc73du)); g[eax] = flags.logic(g[eax] | 0x40u, 4); }

    p.push(pc(0x2dc740u), g[eax]);
    push_word(p, pc(0x2dc741u), g[ebp] + 0xcu);
    p.at(pc(0x2dc744u)); g[ecx] = flags.logic(g[ecx] & 0x7fa7u, 4);
    push_word(p, pc(0x2dc74au), g[ebp] + 0x10u);
    p.at(pc(0x2dc74du)); g[eax] = g[ebp] - 0x14u;
    p.push(pc(0x2dc750u), g[ecx]);
    p.push(pc(0x2dc751u), g[ebx]);
    p.push(pc(0x2dc752u), g[eax]);
    p.at(pc(0x2dc753u)); g[eax] = g[ebp] - 0x20u;
    p.push(pc(0x2dc756u), g[eax]);
    p.at(pc(0x2dc757u)); g[esi] = flags.logic(g[esi] | 0x100080u, 4);
    p.push(pc(0x2dc75du), g[esi]);
    p.at(pc(0x2dc75eu)); g[eax] = g[ebp] - 4u;
    p.push(pc(0x2dc761u), g[eax]);
    call_cell(p, pc(0x2dc762u), pc(0x2dc768u), Address::data(0x41b660u, 0x417bc0u), route);
    p.at(pc(0x2dc768u)); g[esi] = g[eax];
    p.at(pc(0x2dc76au)); flags.minus(g[esi], g[ebx], 4);
    p.at(pc(0x2dc76cu));
    if (flags.sf != flags.of) {
        p.push(pc(0x2dc76eu), g[esi]);
        p.call_routed(route, pc(0x2dc76fu), pc(0x2dc774u), pc(0x2dbc84u));
        p.at(pc(0x2dc774u)); flags.minus(g[esi], 0xc0000035u, 4);
        p.at(pc(0x2dc77au));
        bool override_error = true;
        if (flags.zf) {
            p.push(pc(0x2dc77cu), 80u);
            p.at(pc(0x2dc77eu));
        } else {
            p.at(pc(0x2dc780u)); flags.minus(g[esi], 0xc00000bau, 4);
            p.at(pc(0x2dc786u)); override_error = flags.zf;
            if (override_error) {
                flags.minus(p.read(pc(0x2dc788u), g[ebp] + 8u, 4), g[ebx], 4);
                p.at(pc(0x2dc78bu));
                if (flags.zf) p.push(pc(0x2dc791u), 5u);
                else { p.push(pc(0x2dc78du), 3u); p.at(pc(0x2dc78fu)); }
            }
        }
        if (override_error) p.call_routed(route, pc(0x2dc793u), pc(0x2dc798u), pc(0x2dbc56u));
        fail();
        return;
    }

    flags.minus(p.read(pc(0x2dc79du), g[ebp] + 0x18u, 4), 2u, 4);
    p.at(pc(0x2dc7a1u));
    bool existed = false;
    if (flags.zf) {
        flags.minus(p.read(pc(0x2dc7a3u), g[ebp] - 0x10u, 4), 3u, 4);
        p.at(pc(0x2dc7a7u)); existed = flags.zf;
    }
    if (!existed) {
        flags.minus(p.read(pc(0x2dc7a9u), g[ebp] + 0x18u, 4), 4u, 4);
        p.at(pc(0x2dc7adu));
        if (flags.zf) {
            flags.minus(p.read(pc(0x2dc7afu), g[ebp] - 0x10u, 4), 1u, 4);
            p.at(pc(0x2dc7b3u)); existed = flags.zf;
        }
    }
    if (existed) { p.push(pc(0x2dc7b5u), 183u); p.at(pc(0x2dc7bau)); }
    else p.push(pc(0x2dc7bcu), g[ebx]);
    p.call_routed(route, pc(0x2dc7bdu), pc(0x2dc7c2u), pc(0x2dbc56u));
    g[eax] = p.read(pc(0x2dc7c2u), g[ebp] - 4u, 4);
    leave();
}

} // namespace halo2::native_tu15_crt_descriptor
