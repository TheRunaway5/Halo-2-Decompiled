#pragma once

#include "physics/runtime/native_tu15_crt_descriptor.hpp"

namespace halo2::native_tu15_crt_descriptor {

template<bool Literal, SourcePhysicsContactImage Image = SourcePhysicsContactImage::TitleUpdate15,
         class State, class Route>
void initialize_descriptor_table(State &state, Route route) {
    using Address = native_crt_image::Addresses<Image>;
    constexpr auto pc = Address::crt;
    constexpr auto table = Address::data(0x573740u, 0x56b820u);
    constexpr auto count = Address::data(0x573724u, 0x56b804u);
    Port<State, true, Literal> p{state, nullptr, nullptr, {}};
    auto &g = p.gp;
    auto &flags = p.flags;
    p.push(pc(0x33042cu), 0x500u);
    p.call_routed(route, pc(0x330431u), pc(0x330436u), pc(0x32cf16u));
    p.at(pc(0x330436u)); flags.logic(g[eax], 4);
    g[ecx] = p.pop(pc(0x330438u));
    p.at(pc(0x330439u));
    if (flags.zf) {
        p.at(pc(0x33043bu)); g[eax] = flags.logic(0xffffffffu, 4);
        p.ret(pc(0x33043eu), 0);
        return;
    }
    p.store(pc(0x33043fu), table, 4, g[eax]);
    p.store(pc(0x330444u), count, 4, 32u);
    p.at(pc(0x33044eu)); g[ecx] = g[eax] + 0x500u;
    p.at(pc(0x330454u));
    for (;;) {
        p.at(pc(0x330474u)); flags.minus(g[eax], g[ecx], 4);
        p.at(pc(0x330476u));
        if (!flags.cf) break;
        set_all_bits(p, pc(0x330456u), g[eax]);
        clear_stream_word(p, pc(0x330459u), g[eax] + 8u);
        p.store(pc(0x33045du), g[eax] + 4u, 1, 0u);
        p.store(pc(0x330461u), g[eax] + 5u, 1, 0xau);
        g[ecx] = p.read(pc(0x330465u), table, 4);
        p.at(pc(0x33046bu)); g[eax] = flags.plus(g[eax], 40u, 4);
        p.at(pc(0x33046eu)); g[ecx] = flags.plus(g[ecx], 0x500u, 4);
    }

    p.at(pc(0x330478u)); g[eax] = flags.logic(0, 4);
    do {
        g[ecx] = p.read(pc(0x33047au), table, 4);
        p.at(pc(0x330480u)); g[ecx] = flags.plus(g[ecx], g[eax], 4);
        p.at(pc(0x330482u)); g[eax] = flags.plus(g[eax], 40u, 4);
        p.at(pc(0x330485u)); flags.minus(g[eax], 0x78u, 4);
        p.store(pc(0x330488u), g[ecx] + 4u, 1, 0xc1u);
        p.at(pc(0x33048cu));
    } while (flags.sf != flags.of);
    p.at(pc(0x33048eu)); g[eax] = flags.logic(0, 4);
    p.ret(pc(0x330490u), 0);
}

template<bool Literal, bool Unwinding, SourcePhysicsContactImage Image = SourcePhysicsContactImage::TitleUpdate15,
         class State, class Route>
void release_descriptor_allocation_guard(State &state, Route route) {
    constexpr auto pc = native_crt_image::Addresses<Image>::crt;
    Port<State, true, Literal> p{state, nullptr, nullptr, {}};
    auto &g = p.gp;
    if constexpr (Unwinding) {
        g[edi] = p.read(pc(0x33088du), g[ebp] - 0x24u, 4);
        g[esi] = p.read(pc(0x330890u), g[ebp] - 0x20u, 4);
    }
    p.push(pc(0x330893u), 10u);
    p.call_routed(route, pc(0x330895u), pc(0x33089au), pc(0x330bdeu));
    g[ecx] = p.pop(pc(0x33089au));
    p.ret(pc(0x33089bu), 0);
}

template<bool Literal, SourcePhysicsContactImage Image = SourcePhysicsContactImage::TitleUpdate15,
         class State, class Route>
void release_descriptor_allocation_table(State &state, Route route) {
    constexpr auto pc = native_crt_image::Addresses<Image>::crt;
    Port<State, true, Literal> p{state, nullptr, nullptr, {}};
    p.push(pc(0x33092du), 11u);
    p.call_routed(route, pc(0x33092fu), pc(0x330934u), pc(0x330bdeu));
    p.gp[ecx] = p.pop(pc(0x330934u));
    p.ret(pc(0x330935u), 0);
}

template<bool Literal, SourcePhysicsContactImage Image = SourcePhysicsContactImage::TitleUpdate15,
         class State, class Route>
void allocate_descriptor(State &state, Route route) {
    using Address = native_crt_image::Addresses<Image>;
    constexpr auto pc = Address::crt;
    constexpr auto table = Address::data(0x573740u, 0x56b820u);
    constexpr auto count = Address::data(0x573724u, 0x56b804u);
    Port<State, true, Literal> p{state, nullptr, nullptr, {}};
    auto &g = p.gp;
    auto &flags = p.flags;
    p.push(pc(0x3307bau), 0x14u);
    p.push(pc(0x3307bcu), Address::data(0x41fea0u, 0x41c430u));
    p.call_routed(route, pc(0x3307c1u), pc(0x3307c6u), pc(0x32a6e4u));
    set_all_bits(p, pc(0x3307c6u), g[ebp] - 0x1cu);
    p.push(pc(0x3307cau), 11u);
    p.call_routed(route, pc(0x3307ccu), pc(0x3307d1u), pc(0x330bf0u));
    g[ecx] = p.pop(pc(0x3307d1u));
    p.at(pc(0x3307d2u)); flags.logic(g[eax], 4);
    p.at(pc(0x3307d4u));

    const auto leave = [&] {
        p.call_routed(route, pc(0x330927u), pc(0x33092cu), pc(0x32a71fu));
        p.ret(pc(0x33092cu), 0);
    };
    const auto fail = [&] {
        p.at(pc(0x33085bu)); g[eax] = flags.logic(0xffffffffu, 4);
        p.at(pc(0x33085eu));
        leave();
    };
    if (flags.zf) {
        fail();
        return;
    }

    p.push(pc(0x3307dau), 11u);
    p.call_routed(route, pc(0x3307dcu), pc(0x3307e1u), pc(0x330c90u));
    g[ecx] = p.pop(pc(0x3307e1u));
    p.at(pc(0x3307e2u)); g[edi] = flags.logic(0, 4);
    p.store(pc(0x3307e4u), g[ebp] - 4u, 4, g[edi]);

    for (;;) {
        p.store(pc(0x3307e7u), g[ebp] - 0x24u, 4, g[edi]);
        p.at(pc(0x3307eau)); flags.minus(g[edi], 64u, 4);
        p.at(pc(0x3307edu));
        if (flags.sf == flags.of) break;
        g[esi] = p.read(pc(0x3307f3u), table + g[edi] * 4u, 4);
        p.at(pc(0x3307fau)); flags.logic(g[esi], 4);
        p.at(pc(0x3307fcu));
        if (flags.zf) {
            p.at(pc(0x3308c4u)); g[esi] = 0x500u;
            p.push(pc(0x3308c9u), g[esi]);
            p.call_routed(route, pc(0x3308cau), pc(0x3308cfu), pc(0x32cf16u));
            g[ecx] = p.pop(pc(0x3308cfu));
            p.store(pc(0x3308d0u), g[ebp] - 0x20u, 4, g[eax]);
            p.at(pc(0x3308d3u)); flags.logic(g[eax], 4);
            p.at(pc(0x3308d5u));
            if (flags.zf) break;
            p.at(pc(0x3308d7u)); g[ecx] = table + g[edi] * 4u;
            p.store(pc(0x3308deu), g[ecx], 4, g[eax]);
            const auto old_count = p.read(pc(0x3308e0u), count, 4);
            physics_step_detail::w(state.memory, state.observe, pc(0x3308e0u), count, 4,
                                   flags.plus(old_count, 32u, 4));
            for (;;) {
                g[edx] = p.read(pc(0x3308e7u), g[ecx], 4);
                p.at(pc(0x3308e9u)); g[edx] = flags.plus(g[edx], g[esi], 4);
                p.at(pc(0x3308ebu)); flags.minus(g[eax], g[edx], 4);
                p.at(pc(0x3308edu));
                if (!flags.cf) break;
                p.store(pc(0x3308efu), g[eax] + 4u, 1, 0u);
                set_all_bits(p, pc(0x3308f3u), g[eax]);
                p.store(pc(0x3308f6u), g[eax] + 5u, 1, 0xau);
                clear_stream_word(p, pc(0x3308fau), g[eax] + 8u);
                p.at(pc(0x3308feu)); g[eax] = flags.plus(g[eax], 40u, 4);
                p.store(pc(0x330901u), g[ebp] - 0x20u, 4, g[eax]);
                p.at(pc(0x330904u));
            }
            p.at(pc(0x330906u)); g[edi] = flags.shift(g[edi], 5, 4);
            p.store(pc(0x330909u), g[ebp] - 0x1cu, 4, g[edi]);
            p.push(pc(0x33090cu), g[edi]);
            p.call_routed(route, pc(0x33090du), pc(0x330912u), pc(0x3306f8u));
            g[ecx] = p.pop(pc(0x330912u));
            p.at(pc(0x330913u)); flags.logic(g[eax], 4);
            p.at(pc(0x330915u));
            if (flags.zf) set_all_bits(p, pc(0x330917u), g[ebp] - 0x1cu);
            break;
        }

        for (;;) {
            p.store(pc(0x330802u), g[ebp] - 0x20u, 4, g[esi]);
            g[eax] = p.read(pc(0x330805u), table + g[edi] * 4u, 4);
            p.at(pc(0x33080cu)); g[eax] = flags.plus(g[eax], 0x500u, 4);
            p.at(pc(0x330811u)); flags.minus(g[esi], g[eax], 4);
            p.at(pc(0x330813u));
            if (!flags.cf) break;

            flags.logic(p.read(pc(0x330819u), g[esi] + 4u, 1) & 1u, 1);
            p.at(pc(0x33081du));
            if (flags.zf) {
                p.at(pc(0x33081fu)); g[ebx] = flags.logic(0, 4);
                flags.minus(p.read(pc(0x330821u), g[esi] + 8u, 4), g[ebx], 4);
                p.at(pc(0x330824u));
                if (flags.zf) {
                    p.push(pc(0x330826u), 10u);
                    p.call_routed(route, pc(0x330828u), pc(0x33082du), pc(0x330c90u));
                    g[ecx] = p.pop(pc(0x33082du));
                    p.store(pc(0x33082eu), g[ebp] - 4u, 4, 1u);
                    flags.minus(p.read(pc(0x330835u), g[esi] + 8u, 4), g[ebx], 4);
                    p.at(pc(0x330838u));
                    if (flags.zf) {
                        p.push(pc(0x33083au), 0xfa0u);
                        p.at(pc(0x33083fu)); g[eax] = g[esi] + 12u;
                        p.push(pc(0x330842u), g[eax]);
                        p.call_routed(route, pc(0x330843u), pc(0x330848u), pc(0x33274fu));
                        g[ecx] = p.pop(pc(0x330848u));
                        g[ecx] = p.pop(pc(0x330849u));
                        p.at(pc(0x33084au)); flags.logic(g[eax], 4);
                        p.at(pc(0x33084cu));
                        if (flags.zf) {
                            p.push(pc(0x33084eu), 0xffffffffu);
                            p.at(pc(0x330850u)); g[eax] = g[ebp] - 0x10u;
                            p.push(pc(0x330853u), g[eax]);
                            p.call_routed(route, pc(0x330854u), pc(0x330859u), pc(0x32ad46u));
                            g[ecx] = p.pop(pc(0x330859u));
                            g[ecx] = p.pop(pc(0x33085au));
                            fail();
                            return;
                        }
                        const auto initialized = p.read(pc(0x330863u), g[esi] + 8u, 4);
                        physics_step_detail::w(state.memory, state.observe, pc(0x330863u), g[esi] + 8u, 4,
                                               flags.increment(initialized, 4, false));
                    }
                    p.store(pc(0x330866u), g[ebp] - 4u, 4, g[ebx]);
                    p.call_routed(route, pc(0x330869u), pc(0x33086eu), pc(0x330893u));
                }
                p.at(pc(0x33086eu)); g[ebx] = g[esi] + 12u;
                p.push(pc(0x330871u), g[ebx]);
                call_cell(p, pc(0x330872u), pc(0x330878u), Address::data(0x41b680u, 0x417be0u), route);
                flags.logic(p.read(pc(0x330878u), g[esi] + 4u, 1) & 1u, 1);
                p.at(pc(0x33087cu));
                if (flags.zf) {
                    set_all_bits(p, pc(0x33089cu), g[esi]);
                    p.at(pc(0x33089fu)); g[eax] = g[esi];
                    const auto block = p.read(pc(0x3308a1u), table + g[edi] * 4u, 4);
                    g[eax] = flags.minus(g[eax], block, 4);
                    p.at(pc(0x3308a8u)); g[edx] = static_cast<std::int32_t>(g[eax]) < 0 ? 0xffffffffu : 0u;
                    p.push(pc(0x3308a9u), 40u);
                    g[ecx] = p.pop(pc(0x3308abu));
                    p.at(pc(0x3308acu));
                    const auto byte_offset = static_cast<std::int32_t>(g[eax]);
                    g[eax] = static_cast<std::uint32_t>(byte_offset / 40);
                    g[edx] = static_cast<std::uint32_t>(byte_offset % 40);
                    p.at(pc(0x3308aeu)); g[ecx] = g[edi];
                    p.at(pc(0x3308b0u)); g[ecx] = flags.shift(g[ecx], 5, 4);
                    p.at(pc(0x3308b3u)); g[eax] = flags.plus(g[eax], g[ecx], 4);
                    p.store(pc(0x3308b5u), g[ebp] - 0x1cu, 4, g[eax]);
                    break;
                }
                p.push(pc(0x33087eu), g[ebx]);
                call_cell(p, pc(0x33087fu), pc(0x330885u), Address::data(0x41b67cu, 0x417bdcu), route);
            }
            p.at(pc(0x330885u)); g[esi] = flags.plus(g[esi], 40u, 4);
            p.at(pc(0x330888u));
        }
        flags.minus(p.read(pc(0x3308b8u), g[ebp] - 0x1cu, 4), 0xffffffffu, 4);
        p.at(pc(0x3308bcu));
        if (!flags.zf) break;
        p.at(pc(0x3308beu)); g[edi] = flags.increment(g[edi], 4, false);
        p.at(pc(0x3308bfu));
    }

    set_all_bits(p, pc(0x33091bu), g[ebp] - 4u);
    p.call_routed(route, pc(0x33091fu), pc(0x330924u), pc(0x33092du));
    g[eax] = p.read(pc(0x330924u), g[ebp] - 0x1cu, 4);
    leave();
}

} // namespace halo2::native_tu15_crt_descriptor
