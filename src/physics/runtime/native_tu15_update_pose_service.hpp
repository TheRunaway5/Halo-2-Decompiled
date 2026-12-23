#pragma once
#include "physics/runtime/native_tu15_update_service.hpp"

namespace halo2::native_update_common::actions {

// Animation queries used by the two channel refresh passes and the
// attachment sound request. The signed unit offsets are relative to the
// live object. Resolve them again after any lookup that can rebind a tag.
template<Word Entry, class State, class Route>
struct PoseService : Service<Entry, State, Route> {
    using Base = Service<Entry, State, Route>;
    using Base::f; using Base::s; using Base::g; using Base::flags; using Base::call;
    using Base::pop; using Base::leave; using Base::tag; using Base::tag_offset; using Base::object_offset;
    static constexpr Word tags = moves::animation::globals::tag_instances;
    static constexpr Word animation = 0x12a, graph = 0x68, related_count = 0x4c, related = 0x50;

    Word current_action() {
        g[edx] = flags.logic(none, 4);
        s.set(eax, flags.logic(0, 1), 1);
        if (flags.minus(g[ecx], g[edx], 4)) {
            g[ecx] = flags.logic(g[ecx] & 0xffff, 4);
            g[eax] = g[ecx] * 3;
            g[ecx] = f.read(0x11e022, moves::object::globals::object_headers);
            g[ecx] = f.read(0x11e028, g[ecx] + 0x44);
            g[ecx] = f.body(0x11e02b, g[ecx], g[eax]);
            g[eax] = flags.plus(signed_word(f.read(0x11e02f, g[ecx] + animation, 2)), g[ecx], 4);
            const Fields state(s.memory, g[eax], 0x80);
            flags.minus(f.field(0x11e038, state, graph), none, 4);
            g[ecx] = none;
            if (!flags.zf && flags.minus(f.field(0x11e03f, state, 0), none, 4) &&
                flags.minus(f.template field<2>(0x11e043, state, 6), none, 2))
                g[ecx] = f.field(0x11e049, state, 0x7c);
            flags.minus(g[ecx], 0xe0000c2, 4);
            s.set(eax, flags.zf, 1);
        }
        f.reached(g[eax] & 1);
        return leave(0x11e055, 0);
    }

    Word sound_mode() {
        f.push(0x1902a0, g[ecx]);
        g[edx] = f.read(0x1902a1, tags);
        g[ecx] = tag_offset(g[ecx]);
        g[ecx] = tag(0x1902b0, g[edx], g[ecx]);
        flags.logic(f.read(0x1902b4, g[ecx], 1) & 4, 1);
        f.store(0x1902b7, g[esp] + 3, g[eax], 1);
        f.reached(flags.zf);
        if (flags.zf) {
            {
                const Fields args(s.memory, g[esp] + 8, 8);
                g[edx] = f.field(0x1902bd, args, 4);
                g[ecx] = f.field(0x1902c1, args, 0);
            }
            f.push(0x1902c5, g[edx]);
            g[eax] = g[esp] + 7;
            f.push(0x1902ca, g[eax]);
            f.push(0x1902cb, g[ecx]);
            call(0x1902cc, 0x1902e0);
            s.set(eax, f.read(0x1902d1, g[esp] + 3, 1), 1);
        }
        return leave(0x1902d5, 8, ecx);
    }

    Word refresh_channel() {
        f.push(0x116a10, g[ecx]);
        f.object_table(0x116a11);
        g[eax] = object_offset(g[eax]);
        g[eax] = f.body(0x116a22, g[edx], g[eax]);
        f.push(0x116a26, g[esi]);
        g[esi] = signed_word(f.read(0x116a27, g[eax] + animation, 2));
        {
            const Fields keys(s.memory, g[eax] + g[esi] + 0x74, 8);
            g[ecx] = f.field(0x116a2e, keys, 0);
            g[edx] = f.field(0x116a32, keys, 4);
        }
        f.push(0x116a36, g[edi]);
        g[edi] = signed_word(f.read(0x116a37, g[eax] + 0x33e, 2));
        g[esi] = flags.plus(g[esi], g[eax], 4);
        g[edi] = flags.plus(g[edi], g[eax], 4);
        g[eax] = f.read(0x116a42, g[esi] + graph);
        if (flags.minus(g[eax], none, 4)) {
            f.reached(1);
            f.push(0x116a4a, 0);
            f.push(0x116a4c, 0);
            f.push(0x116a4e, 0);
            f.push(0x116a50, g[edx]);
            f.push(0x116a51, g[ecx]);
            g[ecx] = f.read(0x116a52, g[esi] + 0x70);
            f.push(0x116a55, g[ecx]);
            g[ecx] = f.read(0x116a56, tags);
            g[edx] = g[esp] + 0x20;
            g[eax] = tag_offset(g[eax]);
            f.push(0x116a68, g[edx]);
            g[edx] = tag(0x116a69, g[ecx], g[eax]);
            f.push(0x116a6d, g[edx]);
            g[eax] = 0x10000551;
            call(0x116a73, 0x1e3f30);
            if (flags.minus(f.read(0x116a78, g[esp] + 10, 2), none, 2)) {
                f.reached(2);
                g[eax] = f.read(0x116a80, g[esp] + 8);
                f.push(0x116a84, g[ebx]);
                f.push(0x116a85, 1);
                f.push(0x116a87, none);
                f.push(0x116a89, none);
                f.push(0x116a8b, 0x10000551);
                f.push(0x116a90, g[eax]);
                g[ecx] = g[edi] + 0xdc;
                f.push(0x116a97, g[ecx]);
                g[ebx] = 0x803f;
                g[eax] = g[esi];
                call(0x116a9f, 0x1d36c0);
                flags.logic(g[eax], 1);
                g[ebx] = pop(0x116aa6);
                if (!flags.zf)
                    f.store(0x116aa9, g[edi], flags.logic(f.read(0x116aa9, g[edi], 1) & 0x7f, 1), 1);
            }
        } else f.reached(0);
        return leave(0x116aac, 0, edi, esi, ecx);
    }

    Word transition_limit() {
        auto &x = s.xmm;
        flags.minus(g[eax], 0x9000020, 4);
        x[0] = x[1] = f.scalar(0x115e95, 0x450170);
        if (flags.zf || !flags.minus(g[eax], 0x900001f, 4) || !flags.minus(g[eax], 0x90006b2, 4))
            x[0] = f.scalar(0x115eb0, 0x46a1e0);
        if (!flags.logic(g[edx], 1)) {
            s.set(edx, f.read(0x115ebc, g[esp] + 4, 1), 1);
            flags.logic(g[edx], 1);
        }
        if (!flags.zf) x[0] = x[1];
        const auto linked = [&](Word key) {
            return !flags.minus(key, 0xa000014, 4) || !flags.minus(key, 0x9000015, 4) ||
                   !flags.minus(key, 0x9000016, 4) || !flags.minus(key, 0xa000017, 4);
        };
        constexpr Word idle = 0x400000c;
        const bool reset = !flags.minus(g[ecx], idle, 4)
            ? linked(g[eax]) : linked(g[ecx]) && (linked(g[eax]) || !flags.minus(g[eax], idle, 4));
        f.reached(reset);
        if (reset) x[0] = x[1];
        x[1] = f.scalar(0x115f31, g[esp] + 8);
        flags.scalar_compare(x[0], x[1], false);
        if (flags.cf || flags.zf) x[0] = x[1];
        return leave(0x115f3f, 8);
    }

    // Both walks invoke the root first, then each related graph. A
    // callback can replace the list, resize it or change the owner.
    Word visit_graphs() {
        f.push(0x1e5da0, g[esi]);
        f.push(0x1e5da1, g[edi]);
        g[edi] = g[ebx];
        call(0x1e5da4, 0x1e5d60);
        g[eax] = f.read(0x1e5da9, g[ebx] + related_count);
        g[esi] = flags.logic(0, 4);
        flags.logic(g[eax], 4);
        f.reached(!flags.zf && flags.sf == flags.of);
        if (!flags.zf && flags.sf == flags.of) {
            f.push(0x1e5db2, g[ebp]);
            g[ebp] = flags.logic(0, 4);
            do {
                g[edi] = flags.logic(0, 4);
                flags.minus(g[esi], g[eax], 4);
                if (flags.sf != flags.of) {
                    g[eax] = flags.plus(f.read(0x1e5dbb, g[ebx] + related), g[ebp], 4);
                    g[eax] = f.read(0x1e5dc0, g[eax] + 4);
                    if (flags.minus(g[eax], none, 4)) {
                        g[ecx] = f.read(0x1e5dc8, tags);
                        g[eax] = tag_offset(g[eax]);
                        g[edi] = tag(0x1e5dd6, g[ecx], g[eax]);
                    }
                }
                call(0x1e5dda, 0x1e5d60);
                g[eax] = f.read(0x1e5ddf, g[ebx] + related_count);
                g[esi] = flags.increment(g[esi], 4, false);
                g[ebp] = flags.plus(g[ebp], 0x20, 4);
                flags.minus(g[esi], g[eax], 4);
            } while (flags.sf != flags.of);
            g[ebp] = pop(0x1e5dea);
        }
        return leave(0x1e5deb, 0, edi, esi);
    }

    void apply_related() {
        f.store(0x1e5fe9, g[esp] + 12, g[ebp]);
        do {
            g[esi] = flags.logic(0, 4);
            flags.minus(g[ebp], g[eax], 4);
            if (flags.sf != flags.of) {
                g[eax] = f.read(0x1e5ff6, g[ebx] + related);
                g[eax] = flags.plus(g[eax], f.read(0x1e5ff9, g[esp] + 12), 4);
                g[eax] = f.read(0x1e5ffd, g[eax] + 4);
                if (flags.minus(g[eax], none, 4)) {
                    g[edx] = f.read(0x1e6005, tags);
                    g[eax] = tag_offset(g[eax]);
                    g[esi] = tag(0x1e6013, g[edx], g[eax]);
                }
            }
            {
                const Fields args(s.memory, g[esp] + 0x14, 16);
                g[eax] = f.field(0x1e6017, args, 12);
                g[ecx] = f.field(0x1e601b, args, 4);
                g[edx] = f.field(0x1e601f, args, 0);
            }
            f.push(0x1e6023, g[eax]);
            s.set(eax, f.read(0x1e6024, g[esp] + 0x20, 1), 1);
            f.push(0x1e6028, g[ecx]);
            f.push(0x1e6029, g[edx]);
            call(0x1e602a, 0x1e5f20);
            g[edx] = f.read(0x1e602f, g[esp] + 12);
            g[eax] = f.read(0x1e6033, g[ebx] + related_count);
            g[ebp] = flags.increment(g[ebp], 4, false);
            g[edx] = flags.plus(g[edx], 0x20, 4);
            flags.minus(g[ebp], g[eax], 4);
            f.store(0x1e603c, g[esp] + 12, g[edx]);
        } while (flags.sf != flags.of);
    }

    Word apply_graphs() {
        f.push(0x1e5fb0, g[ecx]);
        f.push(0x1e5fb1, g[edi]);
        g[edi] = g[eax];
        s.set(eax, f.read(0x1e5fb4, g[esp] + 0x14, 1), 1);
        if (!flags.logic(g[eax], 1)) {
            s.set(ecx, f.read(0x1e5fbc, g[esp] + 0x18, 1), 1);
            if (!flags.logic(g[ecx], 1)) return leave(0x1e6044, 16, edi, ecx);
        }
        {
            const Fields args(s.memory, g[esp] + 0x10, 12);
            g[ecx] = f.field(0x1e5fc8, args, 8);
            g[edx] = f.field(0x1e5fcc, args, 0);
        }
        f.push(0x1e5fd0, g[ebp]);
        f.push(0x1e5fd1, g[esi]);
        f.push(0x1e5fd2, g[ecx]);
        g[ecx] = f.read(0x1e5fd3, g[esp] + 0x18);
        f.push(0x1e5fd7, g[edx]);
        f.push(0x1e5fd8, g[ecx]);
        g[esi] = g[ebx];
        call(0x1e5fdb, 0x1e5f20);
        g[eax] = f.read(0x1e5fe0, g[ebx] + related_count);
        g[ebp] = flags.logic(0, 4);
        flags.minus(g[eax], g[ebp], 4);
        f.reached(!flags.zf && flags.sf == flags.of);
        if (!flags.zf && flags.sf == flags.of) apply_related();
        return leave(0x1e6042, 16, esi, ebp, edi, ecx);
    }

    void player_graph() {
        g[edx] = f.read(0x10b1c5, moves::object::globals::object_headers);
        g[edi] = flags.logic(g[edi] & 0xffff, 4);
        g[eax] = g[edi];
        g[ecx] = g[eax] * 3;
        g[eax] = f.read(0x10b1d6, g[edx] + 0x44);
        g[ebx] = f.body(0x10b1d9, g[eax], g[ecx]);
        if (!flags.minus(f.read(0x10b1dd, g[ebx] + animation, 2), none, 2)) return;
        g[edi] = signed_word(f.read(0x10b1e7, g[ebx] + animation, 2));
        {
            const Fields pair(s.memory, g[esi] + 0x288, 8);
            g[edx] = f.field(0x10b1ee, pair, 4);
            g[ecx] = f.field(0x10b1f4, pair, 0);
        }
        f.push(0x10b1fa, 0);
        f.push(0x10b1fc, 1);
        f.push(0x10b1fe, 0x7000101);
        g[edi] = flags.plus(g[edi], g[ebx], 4);
        call(0x10b205, 0x1d6430);
        g[eax] = f.read(0x10b20a, g[ebx] + 0x13c);
        if (!flags.minus(g[eax], none, 4)) return;
        g[ecx] = f.read(0x10b215, 0x4f54f4);
        g[edx] = f.read(0x10b21b, g[ecx] + 0x44);
        g[eax] = flags.product(flags.logic(g[eax] & 0xffff, 4), 0x21c);
        g[eax] = flags.plus(g[eax], g[edx], 4);
        {
            const Fields player(s.memory, g[eax] + 0x28, 0x61);
            if (!flags.minus(f.template field<2>(0x10b22b, player, 0), none, 2)) return;
            g[edx] = tick::sx8(f.template field<1>(0x10b232, player, 0x60));
        }
        call(0x10b239, 0x11e060);
        if (!flags.logic(g[eax], 4)) return;
        g[eax] = f.read(0x10b242, g[eax] + 12);
        if (!flags.minus(g[eax], none, 4)) return;
        g[edx] = f.read(0x10b24a, tags);
        g[eax] = tag_offset(g[eax]);
        g[ebx] = tag(0x10b258, g[edx], g[eax]);
        call(0x10b25c, 0x1e5da0);
    }

    Word resolve_graphs() {
        f.push(0x10b160, g[ebx]);
        f.push(0x10b161, g[esi]);
        g[eax] = flags.logic(g[eax] & 0xffff, 4);
        f.push(0x10b167, g[edi]);
        g[edi] = g[ecx];
        f.object_table(0x10b16a);
        g[ecx] = f.read(0x10b173, tags);
        g[eax] *= 3;
        g[eax] = f.body(0x10b17c, g[edx], g[eax]);
        g[edx] = tag_offset(f.read(0x10b180, g[eax]));
        g[esi] = tag(0x10b18b, g[ecx], g[edx]);
        g[eax] = f.read(0x10b18f, g[esi] + 0x38);
        if (flags.minus(g[eax], none, 4)) {
            g[eax] = tag_offset(g[eax]);
            g[eax] = tag(0x10b19f, g[ecx], g[eax]);
            g[eax] = f.read(0x10b1a3, g[eax] + 0x14);
            if (flags.minus(g[eax], none, 4)) {
                g[eax] = tag_offset(g[eax]);
                g[ebx] = tag(0x10b1b3, g[ecx], g[eax]);
                call(0x10b1b7, 0x1e5da0);
            }
        }
        f.reached(g[edi] != none);
        if (flags.minus(g[edi], none, 4)) player_graph();
        return leave(0x10b261, 0, edi, esi, ebx);
    }

    Word run() {
        if constexpr (Entry == 0x116a10) return refresh_channel();
        if constexpr (Entry == 0x11e010) return current_action();
        if constexpr (Entry == 0x1902a0) return sound_mode();
        if constexpr (Entry == 0x115e90) return transition_limit();
        if constexpr (Entry == 0x1e5fb0) return apply_graphs();
        if constexpr (Entry == 0x1e5da0) return visit_graphs();
        if constexpr (Entry == 0x10b160) return resolve_graphs();
    }
};
} // namespace halo2::native_update_common::actions
