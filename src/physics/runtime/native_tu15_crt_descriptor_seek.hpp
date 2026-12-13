#pragma once

#include "physics/runtime/native_tu15_crt_descriptor.hpp"

namespace halo2::native_tu15_crt_descriptor {

template<bool Literal, SourcePhysicsContactImage Image = SourcePhysicsContactImage::TitleUpdate15,
         class State, class Route>
void seek_unlocked_descriptor_32(State &state, Route route) {
    using Address = native_crt_image::Addresses<Image>;
    constexpr auto pc = Address::crt;
    constexpr auto table = Address::data(0x573740u, 0x56b820u);
    Port<State, true, Literal> p{state, nullptr, nullptr, {}};
    auto &g = p.gp;
    auto &flags = p.flags;
    p.push(pc(0x33188eu), g[esi]);
    g[esi] = p.read(pc(0x33188fu), g[esp] + 8u, 4);
    p.push(pc(0x331893u), g[esi]);
    p.call_routed(route, pc(0x331894u), pc(0x331899u), pc(0x3306b7u));
    p.at(pc(0x331899u)); flags.minus(g[eax], 0xffffffffu, 4);
    g[ecx] = p.pop(pc(0x33189cu));
    p.at(pc(0x33189du));
    if (flags.zf) {
        p.call_routed(route, pc(0x33189fu), pc(0x3318a4u), pc(0x32f1e5u));
        p.store(pc(0x3318a4u), g[eax], 4, 9u);
        p.at(pc(0x3318aau)); g[eax] = flags.logic(0xffffffffu, 4);
        g[esi] = p.pop(pc(0x3318adu));
        p.ret(pc(0x3318aeu), 0);
        return;
    }

    p.push(pc(0x3318afu), g[edi]);
    push_word(p, pc(0x3318b0u), g[esp] + 0x14u);
    p.push(pc(0x3318b4u), 0u);
    push_word(p, pc(0x3318b6u), g[esp] + 0x18u);
    p.push(pc(0x3318bau), g[eax]);
    p.call_routed(route, pc(0x3318bbu), pc(0x3318c0u), Address::xapi(0x2dc378u));
    p.at(pc(0x3318c0u)); g[edi] = g[eax];
    p.at(pc(0x3318c2u)); flags.minus(g[edi], 0xffffffffu, 4);
    p.at(pc(0x3318c5u));
    // The low result word can be all ones for a valid position.
    if (flags.zf) {
        p.call_routed(route, pc(0x3318c7u), pc(0x3318ccu), Address::xapi(0x2dbc2eu));
        p.at(pc(0x3318ccu));
    } else {
        p.at(pc(0x3318ceu)); g[eax] = flags.logic(0, 4);
    }
    p.at(pc(0x3318d0u)); flags.logic(g[eax], 4);
    p.at(pc(0x3318d2u));
    if (flags.zf) {
        p.at(pc(0x3318e0u)); g[ecx] = g[esi];
        p.at(pc(0x3318e2u)); g[esi] = flags.logic(g[esi] & 0x1fu, 4);
        p.at(pc(0x3318e5u)); g[ecx] = flags.right(g[ecx], 5, 4, true);
        g[ecx] = p.read(pc(0x3318e8u), table + g[ecx] * 4u, 4);
        p.at(pc(0x3318efu)); g[eax] = g[esi];
        p.at(pc(0x3318f1u)); g[eax] *= 5u;
        p.at(pc(0x3318f4u)); g[eax] = g[ecx] + g[eax] * 8u + 4u;
        const auto mode = p.read(pc(0x3318f8u), g[eax], 1);
        physics_step_detail::w(state.memory, state.observe, pc(0x3318f8u), g[eax], 1, flags.logic(mode & 0xfdu, 1));
        p.at(pc(0x3318fbu)); g[eax] = g[edi];
    } else {
        p.push(pc(0x3318d4u), g[eax]);
        p.call_routed(route, pc(0x3318d5u), pc(0x3318dau), pc(0x32f1f7u));
        g[ecx] = p.pop(pc(0x3318dau));
        p.at(pc(0x3318dbu)); g[eax] = flags.logic(0xffffffffu, 4);
        p.at(pc(0x3318deu));
    }
    g[edi] = p.pop(pc(0x3318fdu));
    g[esi] = p.pop(pc(0x3318feu));
    p.ret(pc(0x3318ffu), 0);
}

template<bool Literal, SourcePhysicsContactImage Image = SourcePhysicsContactImage::TitleUpdate15,
         class State, class Route>
void seek_locked_descriptor_32(State &state, Route route) {
    using Address = native_crt_image::Addresses<Image>;
    constexpr auto pc = Address::crt;
    Port<State, true, Literal> p{state, nullptr, nullptr, {}};
    auto &g = p.gp;
    const auto access = lock_open_descriptor<0x331900u, Image>(p, route, Address::data(0x420290u, 0x41c820u));
    if (access == Access::invalid) {
        p.call_routed(route, pc(0x33198fu), pc(0x331994u), pc(0x32f1e5u));
        p.store(pc(0x331994u), g[eax], 4, 9u);
        p.call_routed(route, pc(0x33199au), pc(0x33199fu), pc(0x32f1eeu));
        clear_stream_word(p, pc(0x33199fu), g[eax]);
        p.at(pc(0x3319a2u)); g[eax] = p.flags.logic(0xffffffffu, 4);
    } else {
        if (access == Access::open) {
            push_word(p, pc(0x33194bu), g[ebp] + 0x10u);
            push_word(p, pc(0x33194eu), g[ebp] + 0xcu);
            p.push(pc(0x331951u), g[ebx]);
            p.call_routed(route, pc(0x331952u), pc(0x331957u), pc(0x33188eu));
            p.at(pc(0x331957u)); g[esp] = p.flags.plus(g[esp], 0xcu, 4);
            p.store(pc(0x33195au), g[ebp] - 0x1cu, 4, g[eax]);
            p.at(pc(0x33195du));
        } else {
            p.call_routed(route, pc(0x33195fu), pc(0x331964u), pc(0x32f1e5u));
            p.store(pc(0x331964u), g[eax], 4, 9u);
            p.call_routed(route, pc(0x33196au), pc(0x33196fu), pc(0x32f1eeu));
            clear_stream_word(p, pc(0x33196fu), g[eax]);
            set_all_bits(p, pc(0x331972u), g[ebp] - 0x1cu);
        }
        set_all_bits(p, pc(0x331976u), g[ebp] - 4u);
        p.call_routed(route, pc(0x33197au), pc(0x33197fu), pc(0x331987u));
        g[eax] = p.read(pc(0x33197fu), g[ebp] - 0x1cu, 4);
        p.at(pc(0x331982u));
    }
    p.call_routed(route, pc(0x3319a5u), pc(0x3319aau), pc(0x32a71fu));
    p.ret(pc(0x3319aau), 0);
}

template<bool Literal, SourcePhysicsContactImage Image = SourcePhysicsContactImage::TitleUpdate15,
         class State, class Route>
void seek_descriptor(State &state, Route route) {
    using Address = native_crt_image::Addresses<Image>;
    constexpr auto pc = Address::crt;
    constexpr auto table = Address::data(0x573740u, 0x56b820u);
    Port<State, true, Literal> p{state, nullptr, nullptr, {}};
    auto &g = p.gp;
    auto &flags = p.flags;
    p.push(pc(0x332a86u), g[ebp]);
    p.at(pc(0x332a87u)); g[ebp] = g[esp];
    p.push(pc(0x332a89u), g[ecx]);
    p.push(pc(0x332a8au), g[ecx]);
    g[eax] = p.read(pc(0x332a8bu), g[ebp]+0xcu, 4);
    p.push(pc(0x332a8eu), g[esi]);
    g[esi] = p.read(pc(0x332a8fu), g[ebp]+8u, 4);
    p.store(pc(0x332a92u), g[ebp]-8u, 4, g[eax]);
    g[eax] = p.read(pc(0x332a95u), g[ebp]+0x10u, 4);
    p.push(pc(0x332a98u), g[edi]);
    p.push(pc(0x332a99u), g[esi]);
    p.store(pc(0x332a9au), g[ebp]-4u, 4, g[eax]);
    p.call_routed(route, pc(0x332a9du), pc(0x332aa2u), pc(0x3306b7u));
    p.at(pc(0x332aa2u)); g[edi] = flags.logic(0xffffffffu, 4);
    p.at(pc(0x332aa5u)); flags.minus(g[eax], g[edi], 4);
    g[ecx] = p.pop(pc(0x332aa7u));
    p.at(pc(0x332aa8u));

    bool failed = flags.zf;
    if (failed) {
        p.call_routed(route, pc(0x332aaau), pc(0x332aafu), pc(0x32f1e5u));
        p.store(pc(0x332aafu), g[eax], 4, 9u);
        p.at(pc(0x332ab5u));
    } else {
        push_word(p, pc(0x332ab7u), g[ebp]+0x14u);
        p.at(pc(0x332abau)); g[ecx] = g[ebp]-4u;
        p.push(pc(0x332abdu), g[ecx]);
        push_word(p, pc(0x332abeu), g[ebp]-8u);
        p.push(pc(0x332ac1u), g[eax]);
        p.call_routed(route, pc(0x332ac2u), pc(0x332ac7u), Address::xapi(0x2dc378u));
        p.at(pc(0x332ac7u)); flags.minus(g[eax], g[edi], 4);
        p.store(pc(0x332ac9u), g[ebp]-8u, 4, g[eax]);
        p.at(pc(0x332accu));
        if (flags.zf) {
            p.call_routed(route, pc(0x332aceu), pc(0x332ad3u), Address::xapi(0x2dbc2eu));
            p.at(pc(0x332ad3u)); flags.logic(g[eax], 4);
            p.at(pc(0x332ad5u));
            failed = !flags.zf;
            if (failed) {
                p.push(pc(0x332ad7u), g[eax]);
                p.call_routed(route, pc(0x332ad8u), pc(0x332addu), pc(0x32f1f7u));
                g[ecx] = p.pop(pc(0x332addu));
            }
        }
    }
    if (failed) {
        p.at(pc(0x332adeu)); g[eax] = g[edi];
        p.at(pc(0x332ae0u)); g[edx] = g[edi];
        p.at(pc(0x332ae2u));
    } else {
        p.at(pc(0x332ae4u)); g[eax] = g[esi];
        p.at(pc(0x332ae6u)); g[eax] = flags.right(g[eax], 5, 4, true);
        g[eax] = p.read(pc(0x332ae9u), table+g[eax]*4u, 4);
        p.at(pc(0x332af0u)); g[esi] = flags.logic(g[esi]&0x1fu, 4);
        p.at(pc(0x332af3u)); g[ecx] = g[esi]*5u;
        p.at(pc(0x332af6u)); g[eax] += g[ecx]*8u+4u;
        const auto mode = p.read(pc(0x332afau), g[eax], 1);
        physics_step_detail::w(state.memory, state.observe, pc(0x332afau), g[eax], 1, flags.logic(mode&0xfdu, 1));
        g[eax] = p.read(pc(0x332afdu), g[ebp]-8u, 4);
        g[edx] = p.read(pc(0x332b00u), g[ebp]-4u, 4);
    }
    g[edi] = p.pop(pc(0x332b03u));
    g[esi] = p.pop(pc(0x332b04u));
    g[esp] = g[ebp];
    g[ebp] = p.pop(pc(0x332b05u));
    p.ret(pc(0x332b06u), 0);
}

template<bool Literal, SourcePhysicsContactImage Image = SourcePhysicsContactImage::TitleUpdate15,
         class State, class Route>
void seek_file_handle(State &state, Route route) {
    using Address = native_crt_image::Addresses<Image>;
    constexpr auto pc = Address::xapi;
    constexpr auto query = Address::data(0x41b65cu, 0x417bbcu);
    constexpr auto set = Address::data(0x41b664u, 0x417bc4u);
    Port<State, true, Literal> p{state, nullptr, nullptr, {}};
    auto &g = p.gp;
    auto &flags = p.flags;
    p.push(pc(0x2dc378u), g[ebp]);
    p.at(pc(0x2dc379u)); g[ebp] = g[esp];
    p.at(pc(0x2dc37bu)); g[esp] = flags.minus(g[esp], 0x48u, 4);
    p.push(pc(0x2dc37eu), g[ebx]);
    g[ebx] = p.read(pc(0x2dc37fu), g[ebp]+0x10u, 4);
    p.at(pc(0x2dc382u)); flags.logic(g[ebx], 4);
    p.push(pc(0x2dc384u), g[esi]);
    p.push(pc(0x2dc385u), g[edi]);
    p.at(pc(0x2dc386u));
    if (!flags.zf) {
        g[edi] = p.read(pc(0x2dc388u), g[ebx], 4);
        g[esi] = p.read(pc(0x2dc38au), g[ebp]+0xcu, 4);
        p.at(pc(0x2dc38du));
    } else {
        g[eax] = p.read(pc(0x2dc38fu), g[ebp]+0xcu, 4);
        p.at(pc(0x2dc392u)); g[edx] = 0u-(g[eax]>>31u);
        p.at(pc(0x2dc393u)); g[esi] = g[eax];
        p.at(pc(0x2dc395u)); g[edi] = g[edx];
    }
    g[eax] = p.read(pc(0x2dc397u), g[ebp]+0x14u, 4);
    p.at(pc(0x2dc39au)); g[eax] = flags.minus(g[eax], 0, 4);
    p.at(pc(0x2dc39du));
    const auto leave = [&] {
        g[edi] = p.pop(pc(0x2dc46bu));
        g[esi] = p.pop(pc(0x2dc46cu));
        g[ebx] = p.pop(pc(0x2dc46du));
        g[esp] = g[ebp];
        g[ebp] = p.pop(pc(0x2dc46eu));
        p.ret(pc(0x2dc46fu), 0x10u);
    };
    const auto invalid_position = [&] {
        p.at(pc(0x2dc3eau)); g[eax] = flags.logic(0xffffffffu, 4);
        p.at(pc(0x2dc3edu));
        leave();
    };
    if (flags.zf) {
        p.store(pc(0x2dc3f9u), g[ebp]-8u, 4, g[esi]);
        p.at(pc(0x2dc3fcu)); g[eax] = g[edi];
    } else {
        p.at(pc(0x2dc39fu)); g[eax] = flags.increment(g[eax], 4, true);
        p.at(pc(0x2dc3a0u));
        bool from_end = false;
        if (!flags.zf) {
            p.at(pc(0x2dc3a2u)); g[eax] = flags.increment(g[eax], 4, true);
            p.at(pc(0x2dc3a3u));
            from_end = flags.zf;
        }
        if (from_end) {
            p.push(pc(0x2dc3a5u), 0x22u);
            p.push(pc(0x2dc3a7u), 0x38u);
            p.at(pc(0x2dc3a9u)); g[eax] = g[ebp]-0x48u;
            p.push(pc(0x2dc3acu), g[eax]);
            p.at(pc(0x2dc3adu)); g[eax] = g[ebp]-0x10u;
            p.push(pc(0x2dc3b0u), g[eax]);
            push_word(p, pc(0x2dc3b1u), g[ebp]+8u);
            call_cell(p, pc(0x2dc3b4u), pc(0x2dc3bau), query, route);
            p.at(pc(0x2dc3bau)); flags.logic(g[eax], 4);
            p.at(pc(0x2dc3bcu));
        } else {
            p.push(pc(0x2dc3cbu), 0xeu);
            p.push(pc(0x2dc3cdu), 8u);
            p.at(pc(0x2dc3cfu)); g[eax] = g[ebp]-8u;
            p.push(pc(0x2dc3d2u), g[eax]);
            p.at(pc(0x2dc3d3u)); g[eax] = g[ebp]-0x10u;
            p.push(pc(0x2dc3d6u), g[eax]);
            push_word(p, pc(0x2dc3d7u), g[ebp]+8u);
            call_cell(p, pc(0x2dc3dau), pc(0x2dc3e0u), query, route);
            p.at(pc(0x2dc3e0u)); flags.logic(g[eax], 4);
            p.at(pc(0x2dc3e2u));
        }
        if (flags.sf != flags.of) {
            p.push(pc(0x2dc3e4u), g[eax]);
            p.call_routed(route, pc(0x2dc3e5u), pc(0x2dc3eau), pc(0x2dbc84u));
            invalid_position();
            return;
        }
        if (from_end) {
            g[eax] = p.read(pc(0x2dc3beu), g[ebp]-0x20u, 4);
            p.at(pc(0x2dc3c1u)); g[eax] = flags.plus(g[eax], g[esi], 4);
            p.store(pc(0x2dc3c3u), g[ebp]-8u, 4, g[eax]);
            g[eax] = p.read(pc(0x2dc3c6u), g[ebp]-0x1cu, 4);
            p.at(pc(0x2dc3c9u));
        } else {
            const auto old = p.read(pc(0x2dc3efu), g[ebp]-8u, 4);
            physics_step_detail::w(state.memory, state.observe, pc(0x2dc3efu), g[ebp]-8u, 4, flags.plus(old, g[esi], 4));
            g[eax] = p.read(pc(0x2dc3f2u), g[ebp]-4u, 4);
        }
        p.at(pc(0x2dc3f5u));
        const auto a = g[eax], b = g[edi];
        const auto sum = std::uint64_t(a)+b+unsigned(flags.cf);
        g[eax] = static_cast<std::uint32_t>(sum);
        flags.cf = (sum>>32u) != 0;
        flags.of = ((~(a^b)&(a^g[eax]))>>31u) != 0;
        flags.af = ((a^b^g[eax])&0x10u) != 0;
        flags.result(g[eax], 4);
        p.at(pc(0x2dc3f7u));
    }

    p.at(pc(0x2dc3feu)); flags.logic(g[eax], 4);
    p.store(pc(0x2dc400u), g[ebp]-4u, 4, g[eax]);
    p.at(pc(0x2dc403u));
    bool negative = false;
    if (flags.zf || flags.sf != flags.of) {
        p.at(pc(0x2dc405u));
        negative = flags.sf != flags.of;
        if (!negative) {
            flags.minus(p.read(pc(0x2dc407u), g[ebp]-8u, 4), 0, 4);
            p.at(pc(0x2dc40bu));
            negative = flags.cf;
        }
    }
    bool invalid = negative;
    if (negative) {
        p.push(pc(0x2dc40du), 0x83u);
        p.at(pc(0x2dc412u));
    } else {
        p.at(pc(0x2dc414u)); flags.logic(g[ebx], 4);
        p.at(pc(0x2dc416u));
        if (flags.zf) {
            p.at(pc(0x2dc418u)); flags.logic(g[eax]&0x7fffffffu, 4);
            p.at(pc(0x2dc41du));
            invalid = !flags.zf;
            if (invalid) p.push(pc(0x2dc41fu), 0x57u);
        }
    }
    if (invalid) {
        p.call_routed(route, pc(0x2dc421u), pc(0x2dc426u), pc(0x2dbc56u));
        p.at(pc(0x2dc426u));
        invalid_position();
        return;
    }

    p.push(pc(0x2dc428u), 0xeu);
    p.push(pc(0x2dc42au), 8u);
    p.at(pc(0x2dc42cu)); g[eax] = g[ebp]-8u;
    p.push(pc(0x2dc42fu), g[eax]);
    p.at(pc(0x2dc430u)); g[eax] = g[ebp]-0x10u;
    p.push(pc(0x2dc433u), g[eax]);
    push_word(p, pc(0x2dc434u), g[ebp]+8u);
    call_cell(p, pc(0x2dc437u), pc(0x2dc43du), set, route);
    p.at(pc(0x2dc43du)); flags.logic(g[eax], 4);
    p.at(pc(0x2dc43fu));
    if (flags.sf != flags.of) {
        p.push(pc(0x2dc45cu), g[eax]);
        p.call_routed(route, pc(0x2dc45du), pc(0x2dc462u), pc(0x2dbc84u));
        p.at(pc(0x2dc462u)); g[eax] = flags.logic(0xffffffffu, 4);
        p.at(pc(0x2dc465u)); flags.logic(g[ebx], 4);
        p.at(pc(0x2dc467u));
        if (!flags.zf) p.store(pc(0x2dc469u), g[ebx], 4, g[eax]);
    } else {
        p.at(pc(0x2dc441u)); flags.logic(g[ebx], 4);
        p.at(pc(0x2dc443u));
        if (!flags.zf) {
            g[eax] = p.read(pc(0x2dc445u), g[ebp]-4u, 4);
            p.store(pc(0x2dc448u), g[ebx], 4, g[eax]);
        }
        flags.minus(p.read(pc(0x2dc44au), g[ebp]-8u, 4), 0xffffffffu, 4);
        p.at(pc(0x2dc44eu));
        if (flags.zf) {
            p.push(pc(0x2dc450u), 0);
            p.call_routed(route, pc(0x2dc452u), pc(0x2dc457u), pc(0x2dbc56u));
        }
        g[eax] = p.read(pc(0x2dc457u), g[ebp]-8u, 4);
        p.at(pc(0x2dc45au));
    }
    leave();
}
} // namespace halo2::native_tu15_crt_descriptor
