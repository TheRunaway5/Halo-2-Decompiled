#pragma once

#include "physics/runtime/native_tu15_crt_descriptor.hpp"

namespace halo2::native_tu15_crt_descriptor {

template<bool Literal, SourcePhysicsContactImage Image = SourcePhysicsContactImage::TitleUpdate15,
         class State, class Route>
void release_open_descriptor(State &state, Route route) {
    constexpr auto pc = native_crt_image::Addresses<Image>::crt;
    Port<State, true, Literal> p{state, nullptr, nullptr, {}};
    auto &g = p.gp;
    p.flags.minus(p.read(pc(0x33272fu), g[ebp] - 0x1cu, 4), 0, 4);
    p.at(pc(0x332733u));
    if (!p.flags.zf) {
        push_word(p, pc(0x332735u), g[ebp] - 0x20u);
        p.call_routed(route, pc(0x332738u), pc(0x33273du), pc(0x330798u));
        g[ecx] = p.pop(pc(0x33273du));
    }
    p.ret(pc(0x33273eu), 0);
}

template<bool Literal, SourcePhysicsContactImage Image = SourcePhysicsContactImage::TitleUpdate15,
         class State, class Route>
void open_descriptor(State &state, Route route) {
    using Address = native_crt_image::Addresses<Image>;
    constexpr auto pc = Address::crt;
    Port<State, true, Literal> p{state, nullptr, nullptr, {}};
    auto &g = p.gp;
    p.push(pc(0x3326eau), 0x14u);
    p.push(pc(0x3326ecu), Address::data(0x420680u, 0x41cc10u));
    p.call_routed(route, pc(0x3326f1u), pc(0x3326f6u), pc(0x32a6e4u));
    clear_stream_word(p, pc(0x3326f6u), g[ebp] - 0x1cu);
    clear_stream_word(p, pc(0x3326fau), g[ebp] - 4u);
    push_word(p, pc(0x3326feu), g[ebp] + 0x14u);
    push_word(p, pc(0x332701u), g[ebp] + 0xcu);
    push_word(p, pc(0x332704u), g[ebp] + 8u);
    p.at(pc(0x332707u)); g[eax] = g[ebp] - 0x20u;
    p.push(pc(0x33270au), g[eax]);
    p.at(pc(0x33270bu)); g[eax] = g[ebp] - 0x1cu;
    p.push(pc(0x33270eu), g[eax]);
    g[ecx] = p.read(pc(0x33270fu), g[ebp] + 0x10u, 4);
    p.call_routed(route, pc(0x332712u), pc(0x332717u), pc(0x332454u));
    p.at(pc(0x332717u)); g[esp] = p.flags.plus(g[esp], 0x14u, 4);
    p.store(pc(0x33271au), g[ebp] - 0x24u, 4, g[eax]);
    set_all_bits(p, pc(0x33271du), g[ebp] - 4u);
    p.call_routed(route, pc(0x332721u), pc(0x332726u), pc(0x33272fu));
    g[eax] = p.read(pc(0x332726u), g[ebp] - 0x24u, 4);
    p.call_routed(route, pc(0x332729u), pc(0x33272eu), pc(0x32a71fu));
    p.ret(pc(0x33272eu), 0);
}

template<bool Literal, SourcePhysicsContactImage Image = SourcePhysicsContactImage::TitleUpdate15,
         class State, class Route>
void open_descriptor_worker(State &state, Route route) {
    using Address = native_crt_image::Addresses<Image>;
    constexpr auto pc = Address::crt;
    constexpr auto table = Address::data(0x573740u, 0x56b820u);
    Port<State, true, Literal> p{state, nullptr, nullptr, {}};
    auto &g = p.gp;
    auto &flags = p.flags;
    const auto leave = [&](bool saved_edi) {
        if (saved_edi) g[edi] = p.pop(pc(0x33269au));
        g[esi] = p.pop(pc(0x33269bu));
        g[ebx] = p.pop(pc(0x33269cu));
        p.at(pc(0x33269du)); g[esp] = g[ebp]; g[ebp] = state.pop();
        p.ret(pc(0x33269eu), 0);
    };
    const auto fail = [&] {
        p.at(pc(0x33255fu)); g[eax] = flags.logic(0xffffffffu, 4);
        p.at(pc(0x332562u));
        leave(true);
    };
    const auto invalid_mode = [&] {
        p.call_routed(route, pc(0x3324bdu), pc(0x3324c2u), pc(0x32f1e5u));
        p.store(pc(0x3324c2u), g[eax], 4, 22u);
        p.call_routed(route, pc(0x3324c8u), pc(0x3324cdu), pc(0x32f1eeu));
        p.store(pc(0x3324cdu), g[eax], 4, g[ebx]);
        p.at(pc(0x3324cfu)); g[eax] = flags.logic(0xffffffffu, 4);
        p.at(pc(0x3324d2u));
        leave(false);
    };
    p.push(pc(0x332454u), g[ebp]);
    p.at(pc(0x332455u)); g[ebp] = g[esp];
    p.at(pc(0x332457u)); g[esp] = flags.minus(g[esp], 0x10u, 4);
    g[edx] = p.read(pc(0x33245au), g[ebp] + 0x14u, 4);
    p.at(pc(0x33245du)); g[eax] = 0x8000u;
    p.at(pc(0x332462u)); flags.logic(g[eax] & g[edx], 4);
    p.store(pc(0x332464u), g[ebp] - 1u, 1, 0u);
    p.at(pc(0x332468u));
    if (flags.zf) {
        p.at(pc(0x33246au)); flags.logic((g[edx] >> 8u) & 0x40u, 1);
        p.at(pc(0x33246du));
        bool text = !flags.zf;
        if (!text) {
            flags.minus(p.read(pc(0x33246fu), Address::data(0x48d70cu, 0x48840cu), 4), g[eax], 4);
            p.at(pc(0x332475u)); text = !flags.zf;
        }
        if (text) p.store(pc(0x332477u), g[ebp] - 1u, 1, 0x80u);
    }
    p.push(pc(0x33247bu), g[ebx]);
    p.push(pc(0x33247cu), g[esi]);
    p.push(pc(0x33247du), 3u);
    p.at(pc(0x33247fu)); g[eax] = g[edx];
    g[esi] = p.pop(pc(0x332481u));
    p.at(pc(0x332482u)); g[eax] = flags.logic(g[eax] & g[esi], 4);
    p.at(pc(0x332484u)); g[ebx] = flags.logic(0, 4);
    p.at(pc(0x332486u)); g[eax] = flags.minus(g[eax], g[ebx], 4);
    p.at(pc(0x332488u));
    if (flags.zf) {
        p.store(pc(0x3324a2u), g[ebp] - 0x10u, 4, 0x80000000u);
    } else {
        p.at(pc(0x33248au)); g[eax] = flags.increment(g[eax], 4, true);
        p.at(pc(0x33248bu));
        if (flags.zf) {
            p.store(pc(0x332499u), g[ebp] - 0x10u, 4, 0x40000000u);
            p.at(pc(0x3324a0u));
        } else {
            p.at(pc(0x33248du)); g[eax] = flags.increment(g[eax], 4, true);
            p.at(pc(0x33248eu));
            if (!flags.zf) { invalid_mode(); return; }
            p.store(pc(0x332490u), g[ebp] - 0x10u, 4, 0xc0000000u);
            p.at(pc(0x332497u));
        }
    }

    constexpr std::array share_tests{0x3324a9u, 0x3324aeu, 0x3324b3u, 0x3324b8u};
    unsigned share_index = 0;
    for (; share_index < share_tests.size(); ++share_index) {
        const auto test = share_tests[share_index];
        p.at(pc(test)); flags.minus(g[ecx], 0x10u * (share_index + 1u), 4);
        p.at(pc(test + 3u));
        if (flags.zf) break;
    }
    if (share_index == share_tests.size()) { invalid_mode(); return; }
    constexpr std::array share_stores{0x3324eeu, 0x3324e5u, 0x3324dcu, 0x3324d7u};
    constexpr std::array share_jumps{0u, 0x3324ecu, 0x3324e3u, 0x3324dau};
    p.store(pc(share_stores[share_index]), g[ebp] - 8u, 4, share_index);
    if (share_jumps[share_index]) p.at(pc(share_jumps[share_index]));

    p.at(pc(0x3324f1u)); g[eax] = g[edx];
    p.push(pc(0x3324f3u), g[edi]);
    p.at(pc(0x3324f4u)); g[edx] = 0x700u;
    p.at(pc(0x3324f9u)); g[eax] = flags.logic(g[eax] & g[edx], 4);
    p.at(pc(0x3324fbu)); g[ecx] = 0x400u;
    p.at(pc(0x332500u)); flags.minus(g[eax], g[ecx], 4);
    p.push(pc(0x332502u), 4u);
    p.at(pc(0x332504u)); g[esi] = 0x100u;
    g[edi] = p.pop(pc(0x332509u));
    p.at(pc(0x33250au));
    unsigned disposition = 0;
    if (!flags.zf && flags.sf == flags.of) {
        p.at(pc(0x33253bu)); flags.minus(g[eax], 0x500u, 4);
        p.at(pc(0x332540u));
        if (flags.zf) disposition = 1u;
        else {
            p.at(pc(0x332542u)); flags.minus(g[eax], 0x600u, 4);
            p.at(pc(0x332547u));
            if (flags.zf) disposition = 5u;
            else {
                p.at(pc(0x332549u)); flags.minus(g[eax], g[edx], 4);
                p.at(pc(0x33254bu));
                if (flags.zf) disposition = 1u;
            }
        }
    } else {
        p.at(pc(0x33250cu));
        if (flags.zf) disposition = 3u;
        else {
            constexpr std::array tests{0x33250eu, 0x332512u, 0x332516u, 0x33251du};
            constexpr std::array branches{0x332510u, 0x332514u, 0x33251bu, 0x332522u};
            constexpr std::array dispositions{3u, 4u, 5u, 2u};
            for (unsigned i = 0; i < tests.size(); ++i) {
                p.at(pc(tests[i])); flags.minus(g[eax], 0x100u * i, 4);
                p.at(pc(branches[i]));
                if (flags.zf) { disposition = dispositions[i]; break; }
            }
        }
    }
    if (!disposition) {
        p.call_routed(route, pc(0x33254du), pc(0x332552u), pc(0x32f1e5u));
        p.store(pc(0x332552u), g[eax], 4, 22u);
        p.call_routed(route, pc(0x332558u), pc(0x33255du), pc(0x32f1eeu));
        p.store(pc(0x33255du), g[eax], 4, g[ebx]);
        fail(); return;
    }
    constexpr std::array disposition_stores{0u, 0x332570u, 0x332524u, 0x332532u, 0x33252du, 0x332567u};
    constexpr std::array disposition_jumps{0u, 0u, 0x33252bu, 0x332539u, 0x332530u, 0x33256eu};
    p.store(pc(disposition_stores[disposition]), g[ebp] - 0xcu, 4, disposition);
    if (disposition_jumps[disposition]) p.at(pc(disposition_jumps[disposition]));

    g[eax] = p.read(pc(0x332577u), g[ebp] + 0x14u, 4);
    p.at(pc(0x33257au)); flags.logic(g[esi] & g[eax], 4);
    p.at(pc(0x33257cu)); g[ebx] = 0x80u;
    p.at(pc(0x332581u));
    if (!flags.zf) {
        g[ecx] = p.read(pc(0x332583u), Address::data(0x48d520u, 0x488220u), 4);
        p.at(pc(0x332589u)); g[ecx] = ~g[ecx];
        g[ecx] = flags.logic(g[ecx] & p.read(pc(0x33258bu), g[ebp] + 0x18u, 4), 4);
        p.at(pc(0x33258eu)); flags.logic(g[ecx] & 0xffu, 1);
        p.at(pc(0x332590u));
        if (!flags.sf) {
            p.at(pc(0x332592u)); g[ebx] = flags.logic(0, 4);
            p.at(pc(0x332594u)); g[ebx] = flags.increment(g[ebx], 4, false);
        }
    }
    p.at(pc(0x332595u)); flags.logic(g[eax] & 0x40u, 1);
    p.at(pc(0x332597u));
    if (!flags.zf) {
        const auto old_mode = p.read(pc(0x332599u), g[ebp] - 0xeu, 1);
        physics_step_detail::w(state.memory, state.observe, pc(0x332599u), g[ebp] - 0xeu, 1, flags.logic(old_mode | 1u, 1));
        p.at(pc(0x33259du)); g[ebx] = flags.logic(g[ebx] | 0x4000000u, 4);
        const auto old_share = p.read(pc(0x3325a3u), g[ebp] - 8u, 4);
        physics_step_detail::w(state.memory, state.observe, pc(0x3325a3u), g[ebp] - 8u, 4, flags.logic(old_share | g[edi], 4));
    }
    p.at(pc(0x3325a6u)); flags.logic((g[eax] >> 8u) & 0x10u, 1);
    p.at(pc(0x3325a9u));
    if (!flags.zf) { p.at(pc(0x3325abu)); g[ebx] = flags.logic(g[ebx] | g[esi], 4); }
    p.at(pc(0x3325adu)); flags.logic(g[eax] & 0x20u, 1);
    p.at(pc(0x3325afu));
    if (!flags.zf) {
        p.at(pc(0x3325b1u)); g[ebx] = flags.logic(g[ebx] | 0x8000000u, 4);
        p.at(pc(0x3325b7u));
    } else {
        p.at(pc(0x3325b9u)); flags.logic(g[eax] & 0x10u, 1);
        p.at(pc(0x3325bbu));
        if (!flags.zf) { p.at(pc(0x3325bdu)); g[ebx] = flags.logic(g[ebx] | 0x10000000u, 4); }
    }

    p.call_routed(route, pc(0x3325c3u), pc(0x3325c8u), pc(0x3307bau));
    p.at(pc(0x3325c8u)); g[edi] = g[eax];
    p.at(pc(0x3325cau)); g[esi] = flags.logic(0xffffffffu, 4);
    p.at(pc(0x3325cdu)); flags.minus(g[edi], g[esi], 4);
    p.at(pc(0x3325cfu));
    if (flags.zf) {
        p.call_routed(route, pc(0x3325d1u), pc(0x3325d6u), pc(0x32f1e5u));
        p.store(pc(0x3325d6u), g[eax], 4, 24u);
        p.call_routed(route, pc(0x3325dcu), pc(0x3325e1u), pc(0x32f1eeu));
        clear_stream_word(p, pc(0x3325e1u), g[eax]);
        p.at(pc(0x3325e4u)); g[eax] = g[esi];
        p.at(pc(0x3325e6u));
        leave(true); return;
    }

    g[eax] = p.read(pc(0x3325ebu), g[ebp] + 8u, 4);
    p.push(pc(0x3325eeu), 0u);
    p.push(pc(0x3325f0u), g[ebx]);
    push_word(p, pc(0x3325f1u), g[ebp] - 0xcu);
    p.store(pc(0x3325f4u), g[eax], 4, 1u);
    g[eax] = p.read(pc(0x3325fau), g[ebp] + 0xcu, 4);
    p.push(pc(0x3325fdu), 0u);
    push_word(p, pc(0x3325ffu), g[ebp] - 8u);
    p.store(pc(0x332602u), g[eax], 4, g[edi]);
    push_word(p, pc(0x332604u), g[ebp] - 0x10u);
    push_word(p, pc(0x332607u), g[ebp] + 0x10u);
    p.call_routed(route, pc(0x33260au), pc(0x33260fu), Address::xapi(0x2dc640u));
    p.at(pc(0x33260fu)); flags.minus(g[eax], g[esi], 4);
    p.at(pc(0x332611u));
    if (flags.zf) {
        p.call_routed(route, pc(0x332613u), pc(0x332618u), Address::xapi(0x2dbc2eu));
        p.push(pc(0x332618u), g[eax]);
        p.call_routed(route, pc(0x332619u), pc(0x33261eu), pc(0x32f1f7u));
        g[ecx] = p.pop(pc(0x33261eu));
        p.at(pc(0x33261fu));
        p.at(pc(0x3325e4u)); g[eax] = g[esi];
        p.at(pc(0x3325e6u));
        leave(true); return;
    }

    p.push(pc(0x332621u), g[eax]);
    p.push(pc(0x332622u), g[edi]);
    p.call_routed(route, pc(0x332623u), pc(0x332628u), pc(0x330628u));
    const auto initial_mode = p.read(pc(0x332628u), g[ebp] - 1u, 1);
    physics_step_detail::w(state.memory, state.observe, pc(0x332628u), g[ebp] - 1u, 1, flags.logic(initial_mode | 1u, 1));
    p.at(pc(0x33262cu)); g[eax] = g[edi];
    p.at(pc(0x33262eu)); g[eax] = flags.right(g[eax], 5u, 4, true);
    p.at(pc(0x332631u)); g[ebx] = table + g[eax] * 4u;
    p.at(pc(0x332638u)); g[eax] = g[edi];
    p.at(pc(0x33263au)); g[eax] = flags.logic(g[eax] & 0x1fu, 4);
    p.at(pc(0x33263du)); g[esi] = g[eax] * 5u;
    g[eax] = (g[eax] & ~0xffu) | p.read(pc(0x332640u), g[ebp] - 1u, 1);
    g[ecx] = p.pop(pc(0x332643u));
    g[ecx] = p.pop(pc(0x332644u));
    g[ecx] = p.read(pc(0x332645u), g[ebx], 4);
    p.at(pc(0x332647u)); g[esi] = flags.shift(g[esi], 3u, 4);
    p.store(pc(0x33264au), g[ebp] - 1u, 1, g[eax]);
    const auto mode = p.read(pc(0x33264du), g[ebp] - 1u, 1);
    physics_step_detail::w(state.memory, state.observe, pc(0x33264du), g[ebp] - 1u, 1, flags.logic(mode & 0x48u, 1));
    p.store(pc(0x332651u), g[esi] + g[ecx] + 4u, 1, g[eax]);
    p.at(pc(0x332655u));
    bool check_text_end = false;
    if (flags.zf) {
        p.at(pc(0x332657u)); flags.logic(g[eax] & 0xffu, 1);
        p.at(pc(0x332659u));
        if (flags.sf) {
            flags.logic(p.read(pc(0x33265bu), g[ebp] + 0x14u, 1) & 2u, 1);
            p.at(pc(0x33265fu)); check_text_end = !flags.zf;
        }
    }

    if (check_text_end) {
        p.push(pc(0x332661u), 2u);
        p.push(pc(0x332663u), 0xffffffffu);
        p.push(pc(0x332665u), g[edi]);
        p.call_routed(route, pc(0x332666u), pc(0x33266bu), pc(0x33188eu));
        p.at(pc(0x33266bu)); g[esp] = flags.plus(g[esp], 0xcu, 4);
        p.at(pc(0x33266eu)); flags.minus(g[eax], 0xffffffffu, 4);
        p.store(pc(0x332671u), g[ebp] - 0x10u, 4, g[eax]);
        p.at(pc(0x332674u));
        bool failed = false;
        if (flags.zf) {
            p.call_routed(route, pc(0x332676u), pc(0x33267bu), pc(0x32f1eeu));
            flags.minus(p.read(pc(0x33267bu), g[eax], 4), 0x83u, 4);
            p.at(pc(0x332681u)); failed = !flags.zf;
        } else {
            p.push(pc(0x33269fu), 1u);
            p.at(pc(0x3326a1u)); g[eax] = g[ebp] - 2u;
            p.push(pc(0x3326a4u), g[eax]);
            p.push(pc(0x3326a5u), g[edi]);
            p.store(pc(0x3326a6u), g[ebp] - 2u, 1, 0u);
            p.call_routed(route, pc(0x3326aau), pc(0x3326afu), pc(0x33160cu));
            p.at(pc(0x3326afu)); g[esp] = flags.plus(g[esp], 0xcu, 4);
            p.at(pc(0x3326b2u)); flags.logic(g[eax], 4);
            p.at(pc(0x3326b4u));
            if (flags.zf) {
                flags.minus(p.read(pc(0x3326b6u), g[ebp] - 2u, 1), 0x1au, 1);
                p.at(pc(0x3326bau));
                if (flags.zf) {
                    push_word(p, pc(0x3326bcu), g[ebp] - 0x10u);
                    p.push(pc(0x3326bfu), g[edi]);
                    p.call_routed(route, pc(0x3326c0u), pc(0x3326c5u), pc(0x3335cdu));
                    p.at(pc(0x3326c5u)); flags.minus(g[eax], 0xffffffffu, 4);
                    g[ecx] = p.pop(pc(0x3326c8u));
                    g[ecx] = p.pop(pc(0x3326c9u));
                    p.at(pc(0x3326cau)); failed = flags.zf;
                }
            }
            if (!failed) {
                p.push(pc(0x3326ccu), 0u);
                p.push(pc(0x3326ceu), 0u);
                p.push(pc(0x3326d0u), g[edi]);
                p.call_routed(route, pc(0x3326d1u), pc(0x3326d6u), pc(0x33188eu));
                p.at(pc(0x3326d6u)); g[esp] = flags.plus(g[esp], 0xcu, 4);
                p.at(pc(0x3326d9u)); flags.minus(g[eax], 0xffffffffu, 4);
                p.at(pc(0x3326dcu)); failed = flags.zf;
            }
        }
        if (failed) {
            p.push(pc(0x3326deu), g[edi]);
            p.call_routed(route, pc(0x3326dfu), pc(0x3326e4u), pc(0x330032u));
            g[ecx] = p.pop(pc(0x3326e4u));
            p.at(pc(0x3326e5u));
            fail(); return;
        }
    }
    flags.minus(p.read(pc(0x332683u), g[ebp] - 1u, 1), 0, 1);
    p.at(pc(0x332687u));
    if (flags.zf) {
        flags.logic(p.read(pc(0x332689u), g[ebp] + 0x14u, 1) & 8u, 1);
        p.at(pc(0x33268du));
        if (!flags.zf) {
            g[eax] = p.read(pc(0x33268fu), g[ebx], 4);
            p.at(pc(0x332691u)); g[eax] = g[esi] + g[eax] + 4u;
            const auto value = p.read(pc(0x332695u), g[eax], 1);
            physics_step_detail::w(state.memory, state.observe, pc(0x332695u), g[eax], 1, flags.logic(value | 0x20u, 1));
        }
    }
    p.at(pc(0x332698u)); g[eax] = g[edi];
    leave(true);
}

} // namespace halo2::native_tu15_crt_descriptor
