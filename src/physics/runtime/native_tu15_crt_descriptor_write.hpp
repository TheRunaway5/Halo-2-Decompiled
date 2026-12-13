#pragma once

#include "physics/runtime/native_tu15_crt_descriptor.hpp"

namespace halo2::native_tu15_crt_descriptor {

template<bool Literal, SourcePhysicsContactImage Image = SourcePhysicsContactImage::TitleUpdate15,
         class State, class Route>
void write_file_handle(State &state, Route route) {
    using Address = native_crt_image::Addresses<Image>;
    constexpr auto pc = Address::xapi;
    constexpr auto write_import = Address::data(0x41b658u, 0x417bb8u);
    constexpr auto wait_import = Address::data(0x41b6a8u, 0x417c08u);
    Port<State, true, Literal> p{state, nullptr, nullptr, {}};
    auto &g = p.gp;
    auto &flags = p.flags;
    p.push(pc(0x2dc21eu), g[ebp]);
    p.at(pc(0x2dc21fu)); g[ebp] = g[esp];
    p.at(pc(0x2dc221u)); g[esp] = flags.minus(g[esp], 0x10u, 4);
    p.push(pc(0x2dc224u), g[ebx]);
    p.push(pc(0x2dc225u), g[esi]);
    p.push(pc(0x2dc226u), g[edi]);
    g[edi] = p.read(pc(0x2dc227u), g[ebp] + 0x14u, 4);
    p.at(pc(0x2dc22au)); g[ebx] = flags.logic(0, 4);
    p.at(pc(0x2dc22cu)); flags.minus(g[edi], g[ebx], 4);
    p.at(pc(0x2dc22eu));
    if (!flags.zf) p.store(pc(0x2dc230u), g[edi], 4, g[ebx]);
    g[esi] = p.read(pc(0x2dc232u), g[ebp] + 0x18u, 4);
    p.at(pc(0x2dc235u)); flags.minus(g[esi], g[ebx], 4);
    p.at(pc(0x2dc237u));

    bool success;
    if (!flags.zf) {
        g[eax] = p.read(pc(0x2dc239u), g[esi] + 8u, 4);
        p.store(pc(0x2dc23cu), g[ebp] - 0x10u, 4, g[eax]);
        g[eax] = p.read(pc(0x2dc23fu), g[esi] + 0xcu, 4);
        p.store(pc(0x2dc242u), g[ebp] - 0xcu, 4, g[eax]);
        g[eax] = p.read(pc(0x2dc245u), g[esi] + 0x10u, 4);
        p.at(pc(0x2dc248u)); g[ecx] = g[ebp] - 0x10u;
        p.push(pc(0x2dc24bu), g[ecx]);
        push_word(p, pc(0x2dc24cu), g[ebp] + 0x10u);
        p.at(pc(0x2dc24fu)); g[ecx] = g[eax];
        push_word(p, pc(0x2dc251u), g[ebp] + 0xcu);
        p.at(pc(0x2dc254u)); g[ecx] = (g[ecx] & ~0xffu) | flags.logic(g[ecx] & 1u, 1);
        p.at(pc(0x2dc257u)); g[ecx] = (g[ecx] & ~0xffu) | flags.minus(0, g[ecx] & 0xffu, 1);
        p.push(pc(0x2dc259u), g[esi]);
        p.at(pc(0x2dc25au)); g[edi] = 0x103u;
        p.store(pc(0x2dc25fu), g[esi], 4, g[edi]);
        p.at(pc(0x2dc261u)); g[ecx] = flags.borrow(g[ecx], g[ecx], 4);
        p.at(pc(0x2dc263u)); g[ecx] = ~g[ecx];
        p.at(pc(0x2dc265u)); g[ecx] = flags.logic(g[ecx] & g[esi], 4);
        p.push(pc(0x2dc267u), g[ecx]);
        p.push(pc(0x2dc268u), g[ebx]);
        p.push(pc(0x2dc269u), g[eax]);
        push_word(p, pc(0x2dc26au), g[ebp] + 8u);
        call_cell(p, pc(0x2dc26du), pc(0x2dc273u), write_import, route);
        p.at(pc(0x2dc273u)); g[ecx] = 0xc0000000u;
        p.at(pc(0x2dc278u)); g[edx] = g[eax];
        p.at(pc(0x2dc27au)); g[edx] = flags.logic(g[edx] & g[ecx], 4);
        p.at(pc(0x2dc27cu)); flags.minus(g[edx], g[ecx], 4);
        p.at(pc(0x2dc27eu));
        success = !flags.zf;
        if (success) {
            p.at(pc(0x2dc280u)); flags.minus(g[eax], g[edi], 4);
            p.at(pc(0x2dc282u));
            success = !flags.zf;
        }
        if (success) {
            g[eax] = p.read(pc(0x2dc284u), g[ebp] + 0x14u, 4);
            p.at(pc(0x2dc287u)); flags.minus(g[eax], g[ebx], 4);
            p.at(pc(0x2dc289u));
            if (!flags.zf) {
                g[ecx] = p.read(pc(0x2dc28bu), g[esi] + 4u, 4);
                p.store(pc(0x2dc28eu), g[eax], 4, g[ecx]);
            }
        }
    } else {
        p.push(pc(0x2dc295u), g[ebx]);
        push_word(p, pc(0x2dc296u), g[ebp] + 0x10u);
        p.at(pc(0x2dc299u)); g[eax] = g[ebp] - 8u;
        push_word(p, pc(0x2dc29cu), g[ebp] + 0xcu);
        p.push(pc(0x2dc29fu), g[eax]);
        p.push(pc(0x2dc2a0u), g[ebx]);
        p.push(pc(0x2dc2a1u), g[ebx]);
        p.push(pc(0x2dc2a2u), g[ebx]);
        push_word(p, pc(0x2dc2a3u), g[ebp] + 8u);
        call_cell(p, pc(0x2dc2a6u), pc(0x2dc2acu), write_import, route);
        p.at(pc(0x2dc2acu)); flags.minus(g[eax], 0x103u, 4);
        p.at(pc(0x2dc2b1u));
        bool wait_failed = false;
        if (flags.zf) {
            p.push(pc(0x2dc2b3u), g[ebx]);
            p.push(pc(0x2dc2b4u), g[ebx]);
            push_word(p, pc(0x2dc2b5u), g[ebp] + 8u);
            call_cell(p, pc(0x2dc2b8u), pc(0x2dc2beu), wait_import, route);
            p.at(pc(0x2dc2beu)); flags.minus(g[eax], g[ebx], 4);
            p.at(pc(0x2dc2c0u));
            wait_failed = flags.sf != flags.of;
            if (!wait_failed) g[eax] = p.read(pc(0x2dc2c2u), g[ebp] - 8u, 4);
        }
        success = false;
        if (!wait_failed) {
            p.at(pc(0x2dc2c5u)); flags.minus(g[eax], g[ebx], 4);
            p.at(pc(0x2dc2c7u));
            success = flags.sf == flags.of;
        }
        if (success) {
            g[eax] = p.read(pc(0x2dc2c9u), g[ebp] - 4u, 4);
            p.store(pc(0x2dc2ccu), g[edi], 4, g[eax]);
            p.at(pc(0x2dc2ceu));
        } else {
            p.at(pc(0x2dc2d0u)); g[ecx] = g[eax];
            p.at(pc(0x2dc2d2u)); g[ecx] = flags.logic(g[ecx] & 0xc0000000u, 4);
            p.at(pc(0x2dc2d8u)); flags.minus(g[ecx], 0x80000000u, 4);
            p.at(pc(0x2dc2deu));
            if (flags.zf) {
                g[ecx] = p.read(pc(0x2dc2e0u), g[ebp] - 4u, 4);
                p.store(pc(0x2dc2e3u), g[edi], 4, g[ecx]);
            }
        }
    }
    if (success) {
        p.at(pc(0x2dc290u)); g[eax] = flags.logic(0, 4);
        p.at(pc(0x2dc292u)); g[eax] = flags.increment(g[eax], 4, false);
        p.at(pc(0x2dc293u));
    } else {
        p.push(pc(0x2dc2e5u), g[eax]);
        p.call_routed(route, pc(0x2dc2e6u), pc(0x2dc2ebu), pc(0x2dbc84u));
        p.at(pc(0x2dc2ebu)); g[eax] = flags.logic(0, 4);
    }
    g[edi] = p.pop(pc(0x2dc2edu));
    g[esi] = p.pop(pc(0x2dc2eeu));
    g[ebx] = p.pop(pc(0x2dc2efu));
    g[esp] = g[ebp];
    g[ebp] = p.pop(pc(0x2dc2f0u));
    p.ret(pc(0x2dc2f1u), 0x14u);
}

template<bool Literal, SourcePhysicsContactImage Image = SourcePhysicsContactImage::TitleUpdate15,
         class State, class Route>
void write_unlocked_descriptor(State &state, Route route) {
    using Address = native_crt_image::Addresses<Image>;
    constexpr auto pc = Address::crt;
    constexpr auto table = Address::data(0x573740u, 0x56b820u);
    Port<State, true, Literal> p{state, nullptr, nullptr, {}};
    auto &g = p.gp;
    auto &flags = p.flags;
    p.push(pc(0x330936u), g[ebp]);
    p.at(pc(0x330937u)); g[ebp] = g[esp];
    p.at(pc(0x330939u)); g[esp] = flags.minus(g[esp], 0x41cu, 4);
    p.push(pc(0x33093fu), g[edi]);
    p.at(pc(0x330940u)); g[edi] = flags.logic(0, 4);
    flags.minus(p.read(pc(0x330942u), g[ebp] + 0x10u, 4), g[edi], 4);
    p.store(pc(0x330945u), g[ebp] - 0x10u, 4, g[edi]);
    p.store(pc(0x330948u), g[ebp] - 0x14u, 4, g[edi]);
    p.at(pc(0x33094bu));
    const auto leave = [&] {
        g[edi] = p.pop(pc(0x330abeu));
        g[esp] = g[ebp];
        g[ebp] = p.pop(pc(0x330abfu));
        p.ret(pc(0x330ac0u), 0);
    };
    if (flags.zf) {
        p.at(pc(0x33094du)); g[eax] = flags.logic(0, 4);
        p.at(pc(0x33094fu));
        leave();
        return;
    }
    g[eax] = p.read(pc(0x330954u), g[ebp] + 8u, 4);
    p.push(pc(0x330957u), g[ebx]);
    g[ebx] = p.read(pc(0x330958u), g[ebp] + 8u, 4);
    p.at(pc(0x33095bu)); g[eax] = flags.logic(g[eax] & 0x1fu, 4);
    p.at(pc(0x33095eu)); g[ebx] = flags.right(g[ebx], 5, 4, true);
    p.push(pc(0x330961u), g[esi]);
    p.at(pc(0x330962u)); g[esi] = g[eax] * 5u;
    p.at(pc(0x330965u)); g[ebx] = table + g[ebx] * 4u;
    g[eax] = p.read(pc(0x33096cu), g[ebx], 4);
    p.at(pc(0x33096eu)); g[esi] = flags.shift(g[esi], 3, 4);
    flags.logic(p.read(pc(0x330971u), g[eax] + g[esi] + 4u, 1) & 0x20u, 1);
    p.at(pc(0x330976u));
    if (!flags.zf) {
        p.push(pc(0x330978u), 2u);
        p.push(pc(0x33097au), g[edi]);
        p.push(pc(0x33097bu), g[edi]);
        push_word(p, pc(0x33097cu), g[ebp] + 8u);
        p.call_routed(route, pc(0x33097fu), pc(0x330984u), pc(0x332a86u));
        p.at(pc(0x330984u)); g[esp] = flags.plus(g[esp], 0x10u, 4);
    }
    g[eax] = p.read(pc(0x330987u), g[ebx], 4);
    p.at(pc(0x330989u)); g[eax] = flags.plus(g[eax], g[esi], 4);
    flags.logic(p.read(pc(0x33098bu), g[eax] + 4u, 1) & 0x80u, 1);
    p.at(pc(0x33098fu));

    bool no_bytes = false;
    if (!flags.zf) {
        flags.minus(p.read(pc(0x330995u), g[ebp] + 0x10u, 4), g[edi], 4);
        g[eax] = p.read(pc(0x330998u), g[ebp] + 0xcu, 4);
        p.store(pc(0x33099bu), g[ebp] - 0xcu, 4, g[eax]);
        p.store(pc(0x33099eu), g[ebp] - 4u, 4, g[edi]);
        p.at(pc(0x3309a1u));
        no_bytes = flags.cf || flags.zf;
        if (!no_bytes) {
            // The scratch buffer holds CRLF-expanded batches. The return
            // subtracts inserted CR bytes from the total the file accepted.
            for (;;) {
                g[ecx] = p.read(pc(0x3309a7u), g[ebp] - 0xcu, 4);
                g[ecx] = flags.minus(g[ecx], p.read(pc(0x3309aau), g[ebp] + 0xcu, 4), 4);
                p.at(pc(0x3309adu)); g[eax] = g[ebp] - 0x41cu;
                p.store(pc(0x3309b3u), g[ebp] - 8u, 4, g[edi]);
                for (;;) {
                    flags.minus(g[ecx], p.read(pc(0x3309b6u), g[ebp] + 0x10u, 4), 4);
                    p.at(pc(0x3309b9u));
                    if (!flags.cf) break;
                    g[edx] = p.read(pc(0x3309bbu), g[ebp] - 0xcu, 4);
                    const auto cursor = p.read(pc(0x3309beu), g[ebp] - 0xcu, 4);
                    physics_step_detail::w(state.memory, state.observe, pc(0x3309beu), g[ebp] - 0xcu, 4, flags.increment(cursor, 4, false));
                    const auto byte = p.read(pc(0x3309c1u), g[edx], 1);
                    g[edx] = (g[edx] & ~0xffu) | byte;
                    p.at(pc(0x3309c3u)); g[ecx] = flags.increment(g[ecx], 4, false);
                    p.at(pc(0x3309c4u)); flags.minus(byte, 0xau, 1);
                    p.at(pc(0x3309c7u));
                    if (flags.zf) {
                        const auto cr = p.read(pc(0x3309c9u), g[ebp] - 0x14u, 4);
                        physics_step_detail::w(state.memory, state.observe, pc(0x3309c9u), g[ebp] - 0x14u, 4, flags.increment(cr, 4, false));
                        p.store(pc(0x3309ccu), g[eax], 1, 0xdu);
                        p.at(pc(0x3309cfu)); g[eax] = flags.increment(g[eax], 4, false);
                        const auto used = p.read(pc(0x3309d0u), g[ebp] - 8u, 4);
                        physics_step_detail::w(state.memory, state.observe, pc(0x3309d0u), g[ebp] - 8u, 4, flags.increment(used, 4, false));
                    }
                    p.store(pc(0x3309d3u), g[eax], 1, byte);
                    p.at(pc(0x3309d5u)); g[eax] = flags.increment(g[eax], 4, false);
                    const auto used = p.read(pc(0x3309d6u), g[ebp] - 8u, 4);
                    physics_step_detail::w(state.memory, state.observe, pc(0x3309d6u), g[ebp] - 8u, 4, flags.increment(used, 4, false));
                    flags.minus(p.read(pc(0x3309d9u), g[ebp] - 8u, 4), 0x400u, 4);
                    p.at(pc(0x3309e0u));
                    if (flags.sf == flags.of) break;
                }
                p.at(pc(0x3309e2u)); g[edi] = g[eax];
                p.at(pc(0x3309e4u)); g[eax] = g[ebp] - 0x41cu;
                p.at(pc(0x3309eau)); g[edi] = flags.minus(g[edi], g[eax], 4);
                p.push(pc(0x3309ecu), 0);
                p.at(pc(0x3309eeu)); g[eax] = g[ebp] - 0x18u;
                p.push(pc(0x3309f1u), g[eax]);
                p.push(pc(0x3309f2u), g[edi]);
                p.at(pc(0x3309f3u)); g[eax] = g[ebp] - 0x41cu;
                p.push(pc(0x3309f9u), g[eax]);
                g[eax] = p.read(pc(0x3309fau), g[ebx], 4);
                push_word(p, pc(0x3309fcu), g[eax] + g[esi]);
                p.call_routed(route, pc(0x3309ffu), pc(0x330a04u), Address::xapi(0x2dc21eu));
                p.at(pc(0x330a04u)); flags.logic(g[eax], 4);
                p.at(pc(0x330a06u));
                if (flags.zf) {
                    p.call_routed(route, pc(0x330a21u), pc(0x330a26u), Address::xapi(0x2dbc2eu));
                    p.store(pc(0x330a26u), g[ebp] - 4u, 4, g[eax]);
                    p.at(pc(0x330a29u)); g[edi] = flags.logic(0, 4);
                    break;
                }
                g[eax] = p.read(pc(0x330a08u), g[ebp] - 0x18u, 4);
                const auto written = p.read(pc(0x330a0bu), g[ebp] - 0x10u, 4);
                physics_step_detail::w(state.memory, state.observe, pc(0x330a0bu), g[ebp] - 0x10u, 4, flags.plus(written, g[eax], 4));
                p.at(pc(0x330a0eu)); flags.minus(g[eax], g[edi], 4);
                p.at(pc(0x330a10u));
                if (flags.sf != flags.of) {
                    p.at(pc(0x330a29u)); g[edi] = flags.logic(0, 4);
                    break;
                }
                g[eax] = p.read(pc(0x330a12u), g[ebp] - 0xcu, 4);
                g[eax] = flags.minus(g[eax], p.read(pc(0x330a15u), g[ebp] + 0xcu, 4), 4);
                p.at(pc(0x330a18u)); g[edi] = flags.logic(0, 4);
                flags.minus(g[eax], p.read(pc(0x330a1au), g[ebp] + 0x10u, 4), 4);
                p.at(pc(0x330a1du));
                if (!flags.cf) {
                    p.at(pc(0x330a1fu));
                    break;
                }
            }
        }
    } else {
        p.push(pc(0x330a57u), g[edi]);
        p.at(pc(0x330a58u)); g[ecx] = g[ebp] - 0x18u;
        p.push(pc(0x330a5bu), g[ecx]);
        push_word(p, pc(0x330a5cu), g[ebp] + 0x10u);
        push_word(p, pc(0x330a5fu), g[ebp] + 0xcu);
        push_word(p, pc(0x330a62u), g[eax]);
        p.call_routed(route, pc(0x330a64u), pc(0x330a69u), Address::xapi(0x2dc21eu));
        p.at(pc(0x330a69u)); flags.logic(g[eax], 4);
        p.at(pc(0x330a6bu));
        if (flags.zf) {
            p.call_routed(route, pc(0x330a78u), pc(0x330a7du), Address::xapi(0x2dbc2eu));
            p.store(pc(0x330a7du), g[ebp] - 4u, 4, g[eax]);
            p.at(pc(0x330a80u));
        } else {
            g[eax] = p.read(pc(0x330a6du), g[ebp] - 0x18u, 4);
            p.store(pc(0x330a70u), g[ebp] - 4u, 4, g[edi]);
            p.store(pc(0x330a73u), g[ebp] - 0x10u, 4, g[eax]);
            p.at(pc(0x330a76u));
        }
    }

    bool failed = false;
    if (!no_bytes) {
        g[eax] = p.read(pc(0x330a2bu), g[ebp] - 0x10u, 4);
        p.at(pc(0x330a2eu)); flags.minus(g[eax], g[edi], 4);
        p.at(pc(0x330a30u));
        if (!flags.zf) {
            g[eax] = flags.minus(g[eax], p.read(pc(0x330ab9u), g[ebp] - 0x14u, 4), 4);
        } else {
            flags.minus(p.read(pc(0x330a36u), g[ebp] - 4u, 4), g[edi], 4);
            p.at(pc(0x330a39u));
            no_bytes = flags.zf;
            if (!no_bytes) {
                p.push(pc(0x330a3bu), 5u);
                g[esi] = p.pop(pc(0x330a3du));
                flags.minus(p.read(pc(0x330a3eu), g[ebp] - 4u, 4), g[esi], 4);
                p.at(pc(0x330a41u));
                if (flags.zf) {
                    p.call_routed(route, pc(0x330a43u), pc(0x330a48u), pc(0x32f1e5u));
                    p.store(pc(0x330a48u), g[eax], 4, 9u);
                    p.call_routed(route, pc(0x330a4eu), pc(0x330a53u), pc(0x32f1eeu));
                    p.store(pc(0x330a53u), g[eax], 4, g[esi]);
                    p.at(pc(0x330a55u));
                } else {
                    push_word(p, pc(0x330a82u), g[ebp] - 4u);
                    p.call_routed(route, pc(0x330a85u), pc(0x330a8au), pc(0x32f1f7u));
                    g[ecx] = p.pop(pc(0x330a8au));
                    p.at(pc(0x330a8bu));
                }
                failed = true;
            }
        }
    }
    if (no_bytes) {
        g[eax] = p.read(pc(0x330a8du), g[ebx], 4);
        flags.logic(p.read(pc(0x330a8fu), g[eax] + g[esi] + 4u, 1) & 0x40u, 1);
        p.at(pc(0x330a94u));
        bool device_eof = false;
        if (!flags.zf) {
            g[eax] = p.read(pc(0x330a96u), g[ebp] + 0xcu, 4);
            flags.minus(p.read(pc(0x330a99u), g[eax], 1), 0x1au, 1);
            p.at(pc(0x330a9cu));
            device_eof = flags.zf;
        }
        if (device_eof) {
            p.at(pc(0x330a9eu)); g[eax] = flags.logic(0, 4);
            p.at(pc(0x330aa0u));
        } else {
            p.call_routed(route, pc(0x330aa2u), pc(0x330aa7u), pc(0x32f1e5u));
            p.store(pc(0x330aa7u), g[eax], 4, 0x1cu);
            p.call_routed(route, pc(0x330aadu), pc(0x330ab2u), pc(0x32f1eeu));
            p.store(pc(0x330ab2u), g[eax], 4, g[edi]);
            failed = true;
        }
    }
    if (failed) {
        p.at(pc(0x330ab4u)); g[eax] = flags.logic(0xffffffffu, 4);
        p.at(pc(0x330ab7u));
    }
    g[esi] = p.pop(pc(0x330abcu));
    g[ebx] = p.pop(pc(0x330abdu));
    leave();
}

} // namespace halo2::native_tu15_crt_descriptor
