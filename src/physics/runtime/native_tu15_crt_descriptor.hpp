#pragma once

#include "physics/runtime/native_tu15_crt_stream_io.hpp"

namespace halo2::native_tu15_crt_descriptor {
using namespace native_tu15_crt_exit;
using native_tu15_crt_stdio::clear_stream_word;

template<class Frame>
void set_all_bits(Frame &p, std::uint32_t site, std::uint32_t address) {
    (void)p.read(site, address, 4);
    physics_step_detail::w(p.s.memory, p.s.observe, site, address, 4, p.flags.logic(0xffffffffu, 4));
}

enum class Access { invalid, closed_after_lock, open };

template<bool Literal, SourcePhysicsContactImage Image = SourcePhysicsContactImage::TitleUpdate15,
         class State, class Route>
void publish_descriptor_handle(State &state, Route route) {
    using Address = native_crt_image::Addresses<Image>;
    constexpr auto pc = Address::crt;
    Port<State, true, Literal> p{state, nullptr, nullptr, {}};
    auto &g = p.gp;
    auto &flags = p.flags;
    g[eax] = p.read(pc(0x330628u), g[esp] + 4u, 4);
    flags.minus(g[eax], p.read(pc(0x33062cu), Address::data(0x573724u, 0x56b804u), 4), 4);
    p.at(pc(0x330632u));
    if (flags.cf) {
        p.at(pc(0x330634u)); g[ecx] = g[eax];
        p.at(pc(0x330636u)); g[eax] = flags.logic(g[eax] & 0x1fu, 4);
        p.at(pc(0x330639u)); g[ecx] = flags.right(g[ecx], 5, 4, true);
        g[ecx] = p.read(pc(0x33063cu), Address::data(0x573740u, 0x56b820u) + g[ecx] * 4u, 4);
        p.at(pc(0x330643u)); g[eax] *= 5u;
        p.at(pc(0x330646u)); g[eax] = g[ecx] + g[eax] * 8u;
        flags.minus(p.read(pc(0x330649u), g[eax], 4), 0xffffffffu, 4);
        p.at(pc(0x33064cu));
        if (flags.zf) {
            g[ecx] = p.read(pc(0x33064eu), g[esp] + 8u, 4);
            p.store(pc(0x330652u), g[eax], 4, g[ecx]);
            p.at(pc(0x330654u)); g[eax] = flags.logic(0, 4);
            p.ret(pc(0x330656u), 0);
            return;
        }
    }
    p.call_routed(route, pc(0x330657u), pc(0x33065cu), pc(0x32f1e5u));
    p.store(pc(0x33065cu), g[eax], 4, 9u);
    p.call_routed(route, pc(0x330662u), pc(0x330667u), pc(0x32f1eeu));
    clear_stream_word(p, pc(0x330667u), g[eax]);
    p.at(pc(0x33066au)); g[eax] = flags.logic(0xffffffffu, 4);
    p.ret(pc(0x33066du), 0);
}

// These three original entry points have the same descriptor admission up to
// the second open-bit test. Commit has a longer first conditional jump.
template<std::uint32_t Entry, SourcePhysicsContactImage Image, class Frame, class Route>
Access lock_open_descriptor(Frame &p, Route route, std::uint32_t scope) {
    using Address = native_crt_image::Addresses<Image>;
    constexpr auto pc = [](unsigned delta) { return Address::crt(Entry + delta); };
    constexpr unsigned near_jump_extra = Entry == 0x3319abu ? 4u : 0u;
    constexpr auto lookup = [](unsigned delta) { return Address::crt(Entry + delta + near_jump_extra); };
    auto &g = p.gp;
    auto &flags = p.flags;
    p.push(pc(0), 0xcu);
    p.push(pc(2), scope);
    p.call_routed(route, pc(7), pc(0xc), Address::crt(0x32a6e4u));
    g[ebx] = p.read(pc(0xc), g[ebp] + 8u, 4);
    flags.minus(g[ebx], p.read(pc(0xf), Address::data(0x573724u, 0x56b804u), 4), 4);
    p.at(pc(0x15));
    if (!flags.cf) return Access::invalid;
    p.at(lookup(0x17)); g[eax] = g[ebx];
    p.at(lookup(0x19)); g[eax] = flags.right(g[eax], 5, 4, true);
    p.at(lookup(0x1c)); g[edi] = Address::data(0x573740u, 0x56b820u) + g[eax] * 4u;
    p.at(lookup(0x23)); g[eax] = g[ebx];
    p.at(lookup(0x25)); g[eax] = flags.logic(g[eax] & 0x1fu, 4);
    p.at(lookup(0x28)); g[esi] = g[eax] * 5u;
    p.at(lookup(0x2b)); g[esi] = flags.shift(g[esi], 3, 4);
    g[eax] = p.read(lookup(0x2e), g[edi], 4);
    flags.logic(p.read(lookup(0x30), g[eax] + g[esi] + 4u, 1) & 1u, 1);
    p.at(lookup(0x35));
    if (flags.zf) return Access::invalid;
    p.push(lookup(0x37), g[ebx]);
    p.call_routed(route, lookup(0x38), lookup(0x3d), Address::crt(0x3306f8u));
    g[ecx] = p.pop(lookup(0x3d));
    clear_stream_word(p, lookup(0x3e), g[ebp] - 4u);
    g[eax] = p.read(lookup(0x42), g[edi], 4);
    flags.logic(p.read(lookup(0x44), g[eax] + g[esi] + 4u, 1) & 1u, 1);
    p.at(lookup(0x49));
    return flags.zf ? Access::closed_after_lock : Access::open;
}

template<bool Literal, std::uint32_t Entry, bool Unwinding,
         SourcePhysicsContactImage Image = SourcePhysicsContactImage::TitleUpdate15, class State, class Route>
void release_descriptor_finalizer(State &state, Route route) {
    constexpr auto pc = native_crt_image::Addresses<Image>::crt;
    Port<State, true, Literal> p{state, nullptr, nullptr, {}};
    if constexpr (Unwinding)
        p.gp[ebx] = p.read(pc(Entry - 3u), p.gp[ebp] + 8u, 4);
    p.push(pc(Entry), p.gp[ebx]);
    p.call_routed(route, pc(Entry + 1u), pc(Entry + 6u), pc(0x330798u));
    p.gp[ecx] = p.pop(pc(Entry + 6u));
    p.ret(pc(Entry + 7u), 0);
}

template<bool Literal, bool Unwinding, SourcePhysicsContactImage Image = SourcePhysicsContactImage::TitleUpdate15,
         class State, class Route>
void release_descriptor_initialization_lock(State &state, Route route) {
    constexpr auto pc = native_crt_image::Addresses<Image>::crt;
    Port<State, true, Literal> p{state, nullptr, nullptr, {}};
    if constexpr (Unwinding)
        p.gp[edi] = p.read(pc(0x33078cu), p.gp[ebp] + 8u, 4);
    p.push(pc(0x33078fu), 0xau);
    p.call_routed(route, pc(0x330791u), pc(0x330796u), pc(0x330bdeu));
    p.gp[ecx] = p.pop(pc(0x330796u));
    p.ret(pc(0x330797u), 0);
}

template<bool Literal, SourcePhysicsContactImage Image = SourcePhysicsContactImage::TitleUpdate15,
         class State, class Route>
void release_descriptor_lock(State &state, Route route) {
    using Address = native_crt_image::Addresses<Image>;
    constexpr auto pc = Address::crt;
    Port<State, true, Literal> p{state, nullptr, nullptr, {}};
    auto &g = p.gp;
    g[eax] = p.read(pc(0x330798u), g[esp] + 4u, 4);
    p.at(pc(0x33079cu)); g[ecx] = g[eax];
    p.at(pc(0x33079eu)); g[eax] = p.flags.logic(g[eax] & 0x1fu, 4);
    p.at(pc(0x3307a1u)); g[ecx] = p.flags.right(g[ecx], 5, 4, true);
    g[ecx] = p.read(pc(0x3307a4u), Address::data(0x573740u, 0x56b820u) + g[ecx] * 4u, 4);
    p.at(pc(0x3307abu)); g[eax] *= 5u;
    p.at(pc(0x3307aeu)); g[eax] = g[ecx] + g[eax] * 8u + 0xcu;
    p.push(pc(0x3307b2u), g[eax]);
    call_cell(p, pc(0x3307b3u), pc(0x3307b9u), Address::data(0x41b67cu, 0x417bdcu), route);
    p.ret(pc(0x3307b9u), 0);
}

template<bool Literal, SourcePhysicsContactImage Image = SourcePhysicsContactImage::TitleUpdate15,
         class State, class Route>
void acquire_descriptor_lock(State &state, Route route) {
    using Address = native_crt_image::Addresses<Image>;
    constexpr auto pc = Address::crt;
    constexpr auto table = Address::data(0x573740u, 0x56b820u);
    Port<State, true, Literal> p{state, nullptr, nullptr, {}};
    auto &g = p.gp;
    auto &flags = p.flags;
    p.push(pc(0x3306f8u), 8u);
    p.push(pc(0x3306fau), Address::data(0x41fe90u, 0x41c420u));
    p.call_routed(route, pc(0x3306ffu), pc(0x330704u), pc(0x32a6e4u));
    g[edi] = p.read(pc(0x330704u), g[ebp] + 8u, 4);
    p.at(pc(0x330707u)); g[ecx] = g[edi];
    p.at(pc(0x330709u)); g[ecx] = flags.right(g[ecx], 5, 4, true);
    p.at(pc(0x33070cu)); g[eax] = g[edi];
    p.at(pc(0x33070eu)); g[eax] = flags.logic(g[eax] & 0x1fu, 4);
    p.at(pc(0x330711u)); g[eax] *= 5u;
    g[ecx] = p.read(pc(0x330714u), table + g[ecx] * 4u, 4);
    p.at(pc(0x33071bu)); g[esi] = g[ecx] + g[eax] * 8u;
    p.at(pc(0x33071eu)); g[ebx] = flags.logic(0, 4);
    flags.minus(p.read(pc(0x330720u), g[esi] + 8u, 4), g[ebx], 4);
    p.at(pc(0x330723u));
    if (flags.zf) {
        p.push(pc(0x330725u), 0xau);
        p.call_routed(route, pc(0x330727u), pc(0x33072cu), pc(0x330c90u));
        g[ecx] = p.pop(pc(0x33072cu));
        p.store(pc(0x33072du), g[ebp] - 4u, 4, g[ebx]);
        flags.minus(p.read(pc(0x330730u), g[esi] + 8u, 4), g[ebx], 4);
        p.at(pc(0x330733u));
        if (flags.zf) {
            p.push(pc(0x330735u), 0xfa0u);
            p.at(pc(0x33073au)); g[eax] = g[esi] + 0xcu;
            p.push(pc(0x33073du), g[eax]);
            p.call_routed(route, pc(0x33073eu), pc(0x330743u), pc(0x33274fu));
            g[ecx] = p.pop(pc(0x330743u));
            g[ecx] = p.pop(pc(0x330744u));
            p.at(pc(0x330745u)); flags.logic(g[eax], 4);
            p.at(pc(0x330747u));
            if (flags.zf) {
                p.push(pc(0x330749u), 0xffffffffu);
                p.at(pc(0x33074bu)); g[eax] = g[ebp] - 0x10u;
                p.push(pc(0x33074eu), g[eax]);
                p.call_routed(route, pc(0x33074fu), pc(0x330754u), pc(0x32ad46u));
                g[ecx] = p.pop(pc(0x330754u));
                g[ecx] = p.pop(pc(0x330755u));
                p.at(pc(0x330756u)); g[eax] = flags.logic(0, 4);
                p.at(pc(0x330758u));
                p.call_routed(route, pc(0x330786u), pc(0x33078bu), pc(0x32a71fu));
                p.ret(pc(0x33078bu), 0);
                return;
            }
            const auto initialized = p.read(pc(0x33075au), g[esi] + 8u, 4);
            physics_step_detail::w(state.memory, state.observe, pc(0x33075au), g[esi] + 8u, 4,
                                   flags.increment(initialized, 4, false));
        }
        set_all_bits(p, pc(0x33075du), g[ebp] - 4u);
        p.call_routed(route, pc(0x330761u), pc(0x330766u), pc(0x33078fu));
    }
    p.at(pc(0x330766u)); g[eax] = g[edi];
    p.at(pc(0x330768u)); g[eax] = flags.right(g[eax], 5, 4, true);
    p.at(pc(0x33076bu)); g[edi] = flags.logic(g[edi] & 0x1fu, 4);
    p.at(pc(0x33076eu)); g[ecx] = g[edi] * 5u;
    g[eax] = p.read(pc(0x330771u), table + g[eax] * 4u, 4);
    p.at(pc(0x330778u)); g[eax] += g[ecx] * 8u + 0xcu;
    p.push(pc(0x33077cu), g[eax]);
    call_cell(p, pc(0x33077du), pc(0x330783u), Address::data(0x41b680u, 0x417be0u), route);
    p.at(pc(0x330783u)); g[eax] = flags.logic(0, 4);
    p.at(pc(0x330785u)); g[eax] = flags.increment(g[eax], 4, false);
    p.call_routed(route, pc(0x330786u), pc(0x33078bu), pc(0x32a71fu));
    p.ret(pc(0x33078bu), 0);
}

template<bool Literal, bool Retire, SourcePhysicsContactImage Image = SourcePhysicsContactImage::TitleUpdate15,
         class State, class Route>
void descriptor_handle(State &state, Route route) {
    using Address = native_crt_image::Addresses<Image>;
    constexpr auto pc = [](std::uint32_t lookup) { return Address::crt(lookup - (Retire ? 0x49u : 0u)); };
    constexpr auto error = [](std::uint32_t lookup) { return Address::crt(lookup - (Retire ? 0x41u : 0u)); };
    Port<State, true, Literal> p{state, nullptr, nullptr, {}};
    auto &g = p.gp;
    auto &flags = p.flags;
    g[eax] = p.read(pc(0x3306b7u), g[esp] + 4u, 4);
    flags.minus(g[eax], p.read(pc(0x3306bbu), Address::data(0x573724u, 0x56b804u), 4), 4);
    p.at(pc(0x3306c1u));
    if (flags.cf) {
        p.at(pc(0x3306c3u)); g[ecx] = g[eax];
        p.at(pc(0x3306c5u)); g[eax] = flags.logic(g[eax] & 0x1fu, 4);
        p.at(pc(0x3306c8u)); g[ecx] = flags.right(g[ecx], 5, 4, true);
        g[ecx] = p.read(pc(0x3306cbu), Address::data(0x573740u, 0x56b820u) + g[ecx] * 4u, 4);
        p.at(pc(0x3306d2u)); g[eax] *= 5u;
        p.at(pc(0x3306d5u)); g[eax] = g[ecx] + g[eax] * 8u;
        flags.logic(p.read(pc(0x3306d8u), g[eax] + 4u, 1) & 1u, 1);
        p.at(pc(0x3306dcu));
        if (!flags.zf) {
            if constexpr (Retire) {
                flags.minus(p.read(Address::crt(0x330695u), g[eax], 4), 0xffffffffu, 4);
                p.at(Address::crt(0x330698u));
                if (!flags.zf) {
                    set_all_bits(p, Address::crt(0x33069au), g[eax]);
                    p.at(Address::crt(0x33069du)); g[eax] = flags.logic(0, 4);
                    p.ret(Address::crt(0x33069fu), 0);
                    return;
                }
            } else {
                g[eax] = p.read(pc(0x3306deu), g[eax], 4);
                p.ret(pc(0x3306e0u), 0);
                return;
            }
        }
    }
    p.call_routed(route, error(0x3306e1u), error(0x3306e6u), Address::crt(0x32f1e5u));
    p.store(error(0x3306e6u), g[eax], 4, 9u);
    p.call_routed(route, error(0x3306ecu), error(0x3306f1u), Address::crt(0x32f1eeu));
    clear_stream_word(p, error(0x3306f1u), g[eax]);
    p.at(error(0x3306f4u)); g[eax] = flags.logic(0xffffffffu, 4);
    p.ret(error(0x3306f7u), 0);
}

template<bool Literal, SourcePhysicsContactImage Image = SourcePhysicsContactImage::TitleUpdate15,
         class State, class Route>
void write_descriptor(State &state, Route route) {
    using Address = native_crt_image::Addresses<Image>;
    constexpr auto pc = Address::crt;
    Port<State, true, Literal> p{state, nullptr, nullptr, {}};
    auto &g = p.gp;
    const auto access = lock_open_descriptor<0x330ac1u, Image>(p, route, Address::data(0x4201f0u, 0x41c780u));
    if (access == Access::invalid) {
        p.call_routed(route, pc(0x330b50u), pc(0x330b55u), pc(0x32f1e5u));
        p.store(pc(0x330b55u), g[eax], 4, 9u);
        p.call_routed(route, pc(0x330b5bu), pc(0x330b60u), pc(0x32f1eeu));
        clear_stream_word(p, pc(0x330b60u), g[eax]);
        p.at(pc(0x330b63u)); g[eax] = p.flags.logic(0xffffffffu, 4);
    } else {
        if (access == Access::open) {
            push_word(p, pc(0x330b0cu), g[ebp] + 0x10u);
            push_word(p, pc(0x330b0fu), g[ebp] + 0xcu);
            p.push(pc(0x330b12u), g[ebx]);
            p.call_routed(route, pc(0x330b13u), pc(0x330b18u), pc(0x330936u));
            p.at(pc(0x330b18u)); g[esp] = p.flags.plus(g[esp], 0xcu, 4);
            p.store(pc(0x330b1bu), g[ebp] - 0x1cu, 4, g[eax]);
            p.at(pc(0x330b1eu));
        } else {
            p.call_routed(route, pc(0x330b20u), pc(0x330b25u), pc(0x32f1e5u));
            p.store(pc(0x330b25u), g[eax], 4, 9u);
            p.call_routed(route, pc(0x330b2bu), pc(0x330b30u), pc(0x32f1eeu));
            clear_stream_word(p, pc(0x330b30u), g[eax]);
            set_all_bits(p, pc(0x330b33u), g[ebp] - 0x1cu);
        }
        set_all_bits(p, pc(0x330b37u), g[ebp] - 4u);
        p.call_routed(route, pc(0x330b3bu), pc(0x330b40u), pc(0x330b48u));
        g[eax] = p.read(pc(0x330b40u), g[ebp] - 0x1cu, 4);
        p.at(pc(0x330b43u));
    }
    p.call_routed(route, pc(0x330b66u), pc(0x330b6bu), pc(0x32a71fu));
    p.ret(pc(0x330b6bu), 0);
}

template<bool Literal, SourcePhysicsContactImage Image = SourcePhysicsContactImage::TitleUpdate15,
         class State, class Route>
void commit_descriptor(State &state, Route route) {
    using Address = native_crt_image::Addresses<Image>;
    constexpr auto pc = Address::crt;
    Port<State, true, Literal> p{state, nullptr, nullptr, {}};
    auto &g = p.gp;
    auto &flags = p.flags;
    const auto access = lock_open_descriptor<0x3319abu, Image>(p, route, Address::data(0x4202a0u, 0x41c830u));
    if (access == Access::invalid) {
        p.call_routed(route, pc(0x331a51u), pc(0x331a56u), pc(0x32f1e5u));
        p.store(pc(0x331a56u), g[eax], 4, 9u);
        p.at(pc(0x331a5cu)); g[eax] = flags.logic(0xffffffffu, 4);
    } else {
        bool invalid_after_lock = access == Access::closed_after_lock;
        if (!invalid_after_lock) {
            p.push(pc(0x3319fau), g[ebx]);
            p.call_routed(route, pc(0x3319fbu), pc(0x331a00u), pc(0x3306b7u));
            g[ecx] = p.pop(pc(0x331a00u));
            p.push(pc(0x331a01u), g[eax]);
            p.call_routed(route, pc(0x331a02u), pc(0x331a07u), Address::xapi(0x2dc5a0u));
            p.at(pc(0x331a07u)); flags.logic(g[eax], 4);
            p.at(pc(0x331a09u));
            if (flags.zf) {
                p.call_routed(route, pc(0x331a0bu), pc(0x331a10u), Address::xapi(0x2dbc2eu));
                p.store(pc(0x331a10u), g[ebp] - 0x1cu, 4, g[eax]);
                p.at(pc(0x331a13u));
            } else {
                clear_stream_word(p, pc(0x331a15u), g[ebp] - 0x1cu);
            }
            flags.minus(p.read(pc(0x331a19u), g[ebp] - 0x1cu, 4), 0, 4);
            p.at(pc(0x331a1du));
            invalid_after_lock = !flags.zf;
            if (invalid_after_lock) {
                p.call_routed(route, pc(0x331a1fu), pc(0x331a24u), pc(0x32f1eeu));
                g[ecx] = p.read(pc(0x331a24u), g[ebp] - 0x1cu, 4);
                p.store(pc(0x331a27u), g[eax], 4, g[ecx]);
            }
        }
        if (invalid_after_lock) {
            p.call_routed(route, pc(0x331a29u), pc(0x331a2eu), pc(0x32f1e5u));
            p.store(pc(0x331a2eu), g[eax], 4, 9u);
            set_all_bits(p, pc(0x331a34u), g[ebp] - 0x1cu);
        }
        set_all_bits(p, pc(0x331a38u), g[ebp] - 4u);
        p.call_routed(route, pc(0x331a3cu), pc(0x331a41u), pc(0x331a49u));
        g[eax] = p.read(pc(0x331a41u), g[ebp] - 0x1cu, 4);
        p.at(pc(0x331a44u));
    }
    p.call_routed(route, pc(0x331a5fu), pc(0x331a64u), pc(0x32a71fu));
    p.ret(pc(0x331a64u), 0);
}

template<bool Literal, SourcePhysicsContactImage Image = SourcePhysicsContactImage::TitleUpdate15,
         class State, class Route>
void close_descriptor(State &state, Route route) {
    using Address = native_crt_image::Addresses<Image>;
    constexpr auto pc = Address::crt;
    Port<State, true, Literal> p{state, nullptr, nullptr, {}};
    auto &g = p.gp;
    const auto access = lock_open_descriptor<0x3300b3u, Image>(p, route, Address::data(0x41fe70u, 0x41c400u));
    if (access == Access::invalid) {
        p.call_routed(route, pc(0x330132u), pc(0x330137u), pc(0x32f1e5u));
        p.store(pc(0x330137u), g[eax], 4, 9u);
        p.call_routed(route, pc(0x33013du), pc(0x330142u), pc(0x32f1eeu));
        clear_stream_word(p, pc(0x330142u), g[eax]);
        p.at(pc(0x330145u)); g[eax] = p.flags.logic(0xffffffffu, 4);
    } else {
        if (access == Access::open) {
            p.push(pc(0x3300feu), g[ebx]);
            p.call_routed(route, pc(0x3300ffu), pc(0x330104u), pc(0x330032u));
            g[ecx] = p.pop(pc(0x330104u));
            p.store(pc(0x330105u), g[ebp] - 0x1cu, 4, g[eax]);
            p.at(pc(0x330108u));
        } else {
            p.call_routed(route, pc(0x33010au), pc(0x33010fu), pc(0x32f1e5u));
            p.store(pc(0x33010fu), g[eax], 4, 9u);
            set_all_bits(p, pc(0x330115u), g[ebp] - 0x1cu);
        }
        set_all_bits(p, pc(0x330119u), g[ebp] - 4u);
        p.call_routed(route, pc(0x33011du), pc(0x330122u), pc(0x33012au));
        g[eax] = p.read(pc(0x330122u), g[ebp] - 0x1cu, 4);
        p.at(pc(0x330125u));
    }
    p.call_routed(route, pc(0x330148u), pc(0x33014du), pc(0x32a71fu));
    p.ret(pc(0x33014du), 0);
}

template<bool Literal, SourcePhysicsContactImage Image = SourcePhysicsContactImage::TitleUpdate15,
         class State, class Route>
void close_unlocked_descriptor(State &state, Route route) {
    using Address = native_crt_image::Addresses<Image>;
    constexpr auto pc = Address::crt;
    Port<State, true, Literal> p{state, nullptr, nullptr, {}};
    auto &g = p.gp;
    auto &flags = p.flags;
    p.push(pc(0x330032u), g[esi]);
    g[esi] = p.read(pc(0x330033u), g[esp] + 8u, 4);
    p.push(pc(0x330037u), g[edi]);
    p.push(pc(0x330038u), g[esi]);
    p.call_routed(route, pc(0x330039u), pc(0x33003eu), pc(0x3306b7u));
    p.at(pc(0x33003eu)); flags.minus(g[eax], 0xffffffffu, 4);
    g[ecx] = p.pop(pc(0x330041u));
    p.at(pc(0x330042u));
    bool call_close = !flags.zf;
    if (call_close) {
        p.at(pc(0x330044u)); flags.minus(g[esi], 1u, 4);
        p.at(pc(0x330047u));
        if (!flags.zf) {
            p.at(pc(0x330049u)); flags.minus(g[esi], 2u, 4);
            p.at(pc(0x33004cu));
        }
        if (flags.zf) {
            p.push(pc(0x33004eu), 2u);
            p.call_routed(route, pc(0x330050u), pc(0x330055u), pc(0x3306b7u));
            p.push(pc(0x330055u), 1u);
            p.at(pc(0x330057u)); g[edi] = g[eax];
            p.call_routed(route, pc(0x330059u), pc(0x33005eu), pc(0x3306b7u));
            p.at(pc(0x33005eu)); flags.minus(g[eax], g[edi], 4);
            g[ecx] = p.pop(pc(0x330060u));
            g[ecx] = p.pop(pc(0x330061u));
            p.at(pc(0x330062u));
            call_close = !flags.zf;
        }
    }
    bool failed_close = false;
    if (call_close) {
        p.push(pc(0x330064u), g[esi]);
        p.call_routed(route, pc(0x330065u), pc(0x33006au), pc(0x3306b7u));
        g[ecx] = p.pop(pc(0x33006au));
        p.push(pc(0x33006bu), g[eax]);
        p.call_routed(route, pc(0x33006cu), pc(0x330071u), Address::xapi(0x2dbe2au));
        p.at(pc(0x330071u)); flags.logic(g[eax], 4);
        p.at(pc(0x330073u));
        failed_close = flags.zf;
        if (failed_close) {
            p.call_routed(route, pc(0x330075u), pc(0x33007au), Address::xapi(0x2dbc2eu));
            p.at(pc(0x33007au)); g[edi] = g[eax];
            p.at(pc(0x33007cu));
        }
    }
    if (!failed_close) {
        p.at(pc(0x33007eu)); g[edi] = flags.logic(0, 4);
    }
    p.push(pc(0x330080u), g[esi]);
    p.call_routed(route, pc(0x330081u), pc(0x330086u), pc(0x33066eu));
    p.at(pc(0x330086u)); g[eax] = g[esi];
    p.at(pc(0x330088u)); g[eax] = flags.right(g[eax], 5, 4, true);
    g[eax] = p.read(pc(0x33008bu), Address::data(0x573740u, 0x56b820u) + g[eax] * 4u, 4);
    p.at(pc(0x330092u)); g[esi] = flags.logic(g[esi] & 0x1fu, 4);
    p.at(pc(0x330095u)); flags.logic(g[edi], 4);
    g[ecx] = p.pop(pc(0x330097u));
    p.at(pc(0x330098u)); g[ecx] = g[esi] * 5u;
    p.store(pc(0x33009bu), g[eax] + g[ecx] * 8u + 4u, 1, 0);
    p.at(pc(0x3300a0u));
    if (!flags.zf) {
        p.push(pc(0x3300a2u), g[edi]);
        p.call_routed(route, pc(0x3300a3u), pc(0x3300a8u), pc(0x32f1f7u));
        g[ecx] = p.pop(pc(0x3300a8u));
        p.at(pc(0x3300a9u)); g[eax] = flags.logic(0xffffffffu, 4);
        p.at(pc(0x3300acu));
    } else {
        p.at(pc(0x3300aeu)); g[eax] = flags.logic(0, 4);
    }
    g[edi] = p.pop(pc(0x3300b0u));
    g[esi] = p.pop(pc(0x3300b1u));
    p.ret(pc(0x3300b2u), 0);
}
} // namespace halo2::native_tu15_crt_descriptor
