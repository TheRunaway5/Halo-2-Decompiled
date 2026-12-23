#pragma once
#include "physics/runtime/native_tu15_update_service.hpp"
#include "physics/runtime/native_tu15_frame_wake_chain.hpp"

namespace halo2::native_update_common::actions {

// TU1.5 cluster creation and change notifications reached from link and
// release. Child and sibling objects are resolved after each callback.
template<Word Entry, class State, class Route>
struct ObjectService : Service<Entry, State, Route> {
    using Base = Service<Entry, State, Route>;
    using Base::f; using Base::s; using Base::g; using Base::flags; using Base::call;
    using Base::pop; using Base::leave; using Base::tag; using Base::tag_offset; using Base::object_offset;
    static constexpr Word headers = moves::object::globals::object_headers;
    static constexpr Word clusters = 0x52be5c, session = 0x4f3218, registry = 0x4dc04c;

    Word tree() {
        f.object_table(0x1cc290);
        f.push(0x1cc299, g[esi]);
        f.push(0x1cc29a, g[edi]);
        g[edi] = f.read(0x1cc29b, g[esp] + 16);
        g[eax] = object_offset(g[edi]);
        g[eax] = f.body(0x1cc2a9, g[edx], g[eax]);
        {
            const Fields data(s.memory, g[eax], 0xb8);
            flags.minus(f.field(0x1cc2ad, data, 0xb4), none, 4);
            g[esi] = f.field(0x1cc2b4, data, 0x10);
        }
        if (flags.zf) {
            f.reached(0);
            call(0x1cc2b9, 0x1496f0);
            f.push(0x1cc2be, g[edi]);
            call(0x1cc2bf, 0x1cc190);
            call(0x1cc2c4, 0x282c10);
            call(0x1cc2c9, 0x1496f0);
        }
        if (flags.minus(g[esi], none, 4)) {
            f.push(0x1cc2d3, g[ebx]);
            g[ebx] = f.read(0x1cc2d4, g[esp] + 16);
            do {
                f.object_table(0x1cc2e0);
                g[eax] = flags.logic(g[esi] & 0xffff, 4);
                flags.minus(g[esi], g[ebx], 4);
                g[eax] *= 3;
                g[edi] = f.body(0x1cc2f5, g[edx], g[eax]);
                if (flags.zf) { f.reached(1); break; }
                f.reached(2);
                f.push(0x1cc2fb, g[esi]);
                f.push(0x1cc2fc, g[ebx]);
                call(0x1cc2fd, 0x1cc290);
                g[esi] = f.read(0x1cc302, g[edi] + 12);
            } while (flags.minus(g[esi], none, 4));
            g[ebx] = pop(0x1cc30a);
        }
        return leave(0x1cc30b, 8, edi, esi);
    }

    void create_cluster() {
        g[eax] = g[ebp];
        call(0x1cc207, 0x1d7360);
        f.store(0x1cc20c, g[edi] + 0xb4, g[eax]);
        call(0x1cc212, 0x1d73d0);
        g[eax] = f.read(0x1cc217, g[edi] + 0xb4);
        g[ecx] = f.read(0x1cc21d, clusters);
        g[edx] = f.read(0x1cc223, g[ecx] + 0x44);
        g[eax] = flags.logic(g[eax] & 0xffff, 4);
        g[esi] = flags.plus(flags.shift(g[eax]*5, 5, 4), g[edx], 4);
        s.set(edx, flags.right(f.read(0x1cc233, g[edi] + 0xc0, 1), 6, 1, false), 1);
        if (flags.logic(g[edx] & 1, 1)) {
            g[ecx] = g[esi];
            call(0x1cc243, 0x1d97f0);
        }
        g[esi] = f.read(0x1cc248, g[esi] + 4);
        g[eax] = flags.right(g[esi], 14, 4, false);
        if (!flags.logic(g[eax] & 1, 1)) {
            g[ecx] = flags.right(g[esi], 20, 4, false);
            flags.logic(g[ecx] & 1, 1);
        }
        if (flags.zf) s.set(eax, flags.logic(0, 1), 1);
        else { g[eax] = flags.logic(0, 4); s.set(eax, 1, 1); }
        f.push(0x1cc266, g[eax]);
        g[eax] = flags.plus(f.read(0x1cc267, g[ebx] + 8), 0xc0, 4);
        g[ecx] = 12;
        call(0x1cc274, 0xc1e70);
    }
    bool eligible() {
        const Fields header(s.memory, g[ebx] + 2, 2);
        s.set(ecx, f.template field<1>(0x1cc1ac, header, 1), 1);
        g[edx] = flags.shift(1, g[ecx] & 255, 4);
        return flags.logic(g[edx] & 0x1883, 4) && !flags.logic(f.template field<1>(0x1cc1c2, header, 0) & 16, 1);
    }
    Word cluster() {
        g[eax] = f.read(0x1cc190, headers);
        f.push(0x1cc195, g[ebx]);
        f.push(0x1cc196, g[ebp]);
        g[ebp] = f.read(0x1cc197, g[esp] + 12);
        f.push(0x1cc19b, g[esi]);
        g[esi] = f.read(0x1cc19c, g[eax] + 0x44);
        g[eax] = flags.logic(g[ebp] & 0xffff, 4);
        g[ecx] = g[eax]*3;
        g[ebx] = g[esi] + g[ecx]*4;
        if (eligible()) {
            g[ecx] = g[ebp];
            call(0x1cc1ce, 0xbcfb0);
            g[eax] = object_offset(g[eax]);
            g[ecx] = g[esi] + g[eax]*4;
            g[eax] = f.read(0x1cc1de, g[ebx] + 8);
            const Word address = g[eax] + 0xc1;
            f.store(0x1cc1e1, address, flags.logic(f.read(0x1cc1e1, address, 1) & 0xef, 1), 1);
            g[eax] = flags.plus(g[eax], 0xc0, 4);
            if (flags.minus(f.read(0x1cc1ed, g[ecx] + 4, 2), none, 2)) {
                s.set(eax, f.read(0x1cc1f8, 0x48b870, 1), 1);
                flags.logic(g[eax], 1);
                f.push(0x1cc1ff, g[edi]);
                g[edi] = f.read(0x1cc200, g[ebx] + 8);
                f.reached(flags.zf);
                if (!flags.zf) create_cluster();
                g[eax] = g[ebp];
                call(0x1cc27b, 0x1cc520);
                g[edi] = pop(0x1cc280);
            }
        } else f.reached(2);
        return leave(0x1cc281, 4, esi, ebp, ebx);
    }

    bool compare_permutation() {
        s.set(eax, f.read(0x1ce180, g[edi], 1), 1);
        s.set(ecx, f.read(0x1ce182, g[esi] + g[edi], 1), 1);
        if (!flags.minus(g[eax], g[ecx], 1)) return true;
        if (!flags.minus(g[eax], 0xff, 1)) s.set(eax, g[ecx], 1);
        else if (flags.minus(g[ecx], 0xff, 1)) {
            g[esi] = f.read(0x1ce192, g[edx]);
            g[eax] = tick::sx8(g[eax]);
            s.set(eax, f.read(0x1ce197, g[esi] + g[eax]*8 + 6, 1), 1);
            g[ecx] = tick::sx8(g[ecx]);
            if (flags.minus(g[eax], f.read(0x1ce19e, g[esi] + g[ecx]*8 + 6, 1), 1)) return false;
            g[esi] = f.read(0x1ce1a4, g[esp] + 16);
            return true;
        }
        g[ecx] = tick::sx8(g[eax]);
        g[eax] = f.read(0x1ce1af, g[edx]);
        return flags.minus(f.read(0x1ce1b1, g[eax] + g[ecx]*8 + 6, 1), 0xff, 1) == 0;
    }

    Word permutations() {
        f.push(0x1ce0e0, g[ecx]);
        f.object_table(0x1ce0e1);
        f.push(0x1ce0ea, g[edi]);
        g[edi] = g[eax];
        g[eax] = object_offset(f.read(0x1ce0ed, g[esp] + 12));
        g[eax] = f.body(0x1ce0f9, g[edx], g[eax]);
        g[ecx] = f.read(0x1ce0fd, g[eax] + 0xb4);
        if (!flags.minus(g[ecx], none, 4)) return leave(0x1ce1d8, 4, edi, ecx);
        g[edx] = f.read(0x1ce10c, clusters);
        g[edx] = f.read(0x1ce112, g[edx] + 0x44);
        g[ecx] = flags.shift(flags.logic(g[ecx] & 0xffff, 4)*5, 5, 4);
        g[ecx] = flags.right(f.read(0x1ce121, g[edx] + g[ecx] + 4), 11, 4, false);
        if (!flags.logic(g[ecx] & 1, 1)) return leave(0x1ce1d8, 4, edi, ecx);
        g[edx] = f.read(0x1ce131, g[eax]);
        g[ecx] = f.read(0x1ce133, moves::animation::globals::tag_instances);
        g[edx] = tag_offset(g[edx]);
        g[edx] = tag(0x1ce142, g[ecx], g[edx]);
        g[edx] = tag_offset(f.read(0x1ce146, g[edx] + 0x38));
        g[edx] = tag(0x1ce152, g[ecx], g[edx]);
        g[ecx] = signed_word(f.read(0x1ce156, g[eax] + 0x11a, 2));
        f.push(0x1ce15d, g[ebx]);
        g[ebx] = f.read(0x1ce15e, g[edx] + 0x70);
        f.push(0x1ce161, g[ebp]);
        g[ecx] = flags.plus(g[ecx], g[eax], 4);
        g[ebp] = flags.logic(0, 4);
        flags.logic(g[ebx], 4);
        if (flags.zf || flags.sf != flags.of) return leave(0x1ce1d6, 4, ebp, ebx, edi, ecx);
        g[edx] = f.read(0x1ce16a, g[edx] + 0x74);
        f.push(0x1ce16d, g[esi]);
        g[edx] = flags.plus(g[edx], 12, 4);
        g[esi] = flags.minus(g[ecx], g[edi], 4);
        f.store(0x1ce175, g[esp] + 16, g[esi]);
        do {
            if (!compare_permutation()) {
                f.reached(1);
                g[ecx] = f.read(0x1ce1c9, g[esp] + 24);
                f.push(0x1ce1cd, 0);
                f.push(0x1ce1cf, g[ecx]);
                call(0x1ce1d0, 0x1cc310);
                return leave(0x1ce1d5, 4, esi, ebp, ebx, edi, ecx);
            }
            g[ebp] = flags.increment(g[ebp], 4, false);
            g[edx] = flags.plus(g[edx], 16, 4);
            g[edi] = flags.increment(g[edi], 4, false);
            flags.minus(g[ebp], g[ebx], 4);
        } while (flags.sf != flags.of);
        f.reached(0);
        return leave(0x1ce1c1, 4, esi, ebp, ebx, edi, ecx);
    }


    Word clear_animation() {
        g[edx] = f.read(0xbc400, headers);
        g[edx] = f.read(0xbc406, g[edx] + 0x44);
        g[ecx] = object_offset(g[eax]);
        g[ecx] = f.body(0xbc414, g[edx], g[ecx]);
        g[edx] = signed_word(f.read(0xbc418, g[ecx] + 0x12a, 2));
        g[ecx] += g[edx] + 0x64;
        s.set(edx, flags.logic(0, 1), 1);
        f.store(0xbc425, g[ecx] + 1, g[edx], 1);
        f.store(0xbc428, g[ecx], g[edx], 1);
        f.store(0xbc42a, g[ecx] + 3, g[edx], 1);
        f.position(0xbc42d);
        if (!native_frame_wake_chain::transfer(f, 0xbc42du, 0u, g[eax], true))
            f.enter(0xb9390, [&](State &v) { this->route(v, 0xb9390, 0xbc42d); });
        return 0;
    }

    Word object_event() {
        f.object_table(0xb1c30);
        g[eax] = object_offset(g[eax]);
        g[eax] = f.body(0xb1c41, g[edx], g[eax]);
        g[eax] = f.read(0xb1c45, g[eax] + 0xd4);
        if (flags.minus(g[eax], none, 4)) {
            g[ecx] = f.read(0xb1c50, g[esp] + 4);
            f.push(0xb1c54, g[ecx]);
            f.push(0xb1c55, g[eax]);
            call(0xb1c56, 0xb7e50);
        }
        return leave(0xb1c5b, 4);
    }

    Word registered() {
        g[eax] = f.read(0xb18b0, session);
        s.set(ecx, f.read(0xb18b5, g[eax] + 12, 1), 1);
        f.push(0xb18b8, g[ebx]);
        s.set(ebx, flags.logic(0, 1), 1);
        if (!flags.minus(g[ecx], 4, 1)) {
            g[ecx] = g[esp] + 8;
            f.push(0xb18c4, g[ecx]);
            g[ecx] = f.read(0xb18c5, g[esp] + 12);
            f.push(0xb18c9, g[edx]);
            call(0xb18ca, 0xb1900);
            if (flags.logic(g[eax], 1)) {
                g[eax] = f.read(0xb18d3, g[esp] + 8);
                g[ecx] = f.read(0xb18d7, 0x4f54f4);
                g[edx] = f.read(0xb18dd, g[ecx] + 0x44);
                g[eax] = flags.product(flags.logic(g[eax] & 0xffff, 4), 0x21c);
                flags.minus(f.read(0xb18eb, g[edx] + g[eax] + 0x28, 2), none, 2);
                g[ebx] = pop(0xb18f1);
                s.set(eax, !flags.zf, 1);
                return leave(0xb18f5, 4);
            }
        }
        s.set(eax, g[ebx], 1);
        return leave(0xb18fa, 4, ebx);
    }

    void collect_references() {
        g[ecx] = g[esp] + 12;
        f.push(0xb1aa6, g[ecx]);
        g[ecx] = f.read(0xb1aa7, g[esp] + 0x44);
        g[edx] = g[esp] + 0x20;
        f.push(0xb1aaf, g[edx]);
        g[eax] = g[esp] + 16;
        f.push(0xb1ab4, g[eax]);
        f.push(0xb1ab5, 4);
        f.push(0xb1ab7, 1);
        g[esi] = flags.logic(0, 4);
        f.push(0xb1abb, g[ecx]);
        f.store(0xb1abc, g[esp] + 0x20, g[esi]);
        call(0xb1ac0, 0xb1b70);
        g[eax] = f.read(0xb1ac5, g[esp] + 8);
        flags.minus(g[eax], 1, 4);
    }

    void multiple_references() {
        g[edx] = g[esp] + 0x2c;
        f.push(0xb1b14, g[edx]);
        g[ecx] = g[esp] + 16;
        f.push(0xb1b19, g[ecx]);
        g[edx] = g[esp] + 0x24;
        f.push(0xb1b1e, g[edx]);
        call(0xb1b1f, 0xb7dc0);
        if (!flags.logic(g[eax], 1)) return;
        g[eax] = f.read(0xb1b28, registry);
        f.push(0xb1b2d, g[ebx]);
        g[ebx] = f.read(0xb1b2e, g[eax] + 4);
        g[eax] = f.read(0xb1b31, g[esp] + 12);
        g[ebx] = flags.plus(g[ebx], 0x2098, 4);
        flags.minus(g[eax], g[esi], 4);
        if (!flags.zf && flags.sf == flags.of) {
            do {
                {
                    const Fields refs(s.memory, g[esp] + g[esi]*4 + 16, 36);
                    g[edi] = f.field(0xb1b40, refs, 32);
                    g[eax] = f.field(0xb1b44, refs, 0);
                }
                f.push(0xb1b48, g[edi]);
                call(0xb1b49, 0xbd7b0);
                g[eax] = g[edi];
                g[ecx] = g[ebx];
                call(0xb1b52, 0x8e220);
                g[eax] = f.read(0xb1b57, g[esp] + 12);
                g[esi] = flags.increment(g[esi], 4, false);
                flags.minus(g[esi], g[eax], 4);
            } while (flags.sf != flags.of);
        }
        g[ebx] = pop(0xb1b60);
    }

    Word release_references() {
        g[eax] = f.read(0xb1a70, session);
        g[eax] = tick::sx8(f.read(0xb1a75, g[eax] + 12, 1));
        g[esp] = flags.minus(g[esp], 0x34, 4);
        // Only mode 5 reaches collection. The mode remains observable on
        // all exits, including the decremented zero returned in mode 4.
        if (g[eax] == 4 || g[eax] == 5) g[eax] = flags.minus(g[eax] - 2, 2, 4);
        else return f.finish(0xb1b66, 0x34, 4, Fields(s.memory, g[esp] + 0x34, 4));
        if (g[eax]) {
            f.push(0xb1aa0, g[esi]);
            f.push(0xb1aa1, g[edi]);
            collect_references();
            if (flags.zf) {
                f.reached(1);
                {
                    const Fields pair(s.memory, g[esp] + 12, 20);
                    g[edx] = f.field(0xb1ace, pair, 0);
                    g[eax] = f.field(0xb1ad2, pair, 16);
                }
                f.push(0xb1ad6, g[edx]);
                f.push(0xb1ad7, g[eax]);
                call(0xb1ad8, 0xb7d60);
                g[edi] = g[eax];
                if (flags.minus(g[edi], none, 4)) {
                    g[ecx] = f.read(0xb1ae4, registry);
                    g[esi] = f.read(0xb1aea, g[ecx] + 4);
                    g[eax] = f.read(0xb1aed, g[esp] + 12);
                    f.push(0xb1af1, g[edi]);
                    g[esi] = flags.plus(g[esi], 0x2098, 4);
                    call(0xb1af8, 0xbd7b0);
                    g[eax] = g[edi];
                    g[ecx] = g[esi];
                    call(0xb1b01, 0x8e220);
                    g[edi] = pop(0xb1b06);
                    g[esi] = pop(0xb1b07);
                    return f.finish(0xb1b0b, 0x34, 4, Fields(s.memory, g[esp] + 0x34, 4));
                }
            } else if (flags.sf == flags.of) {
                f.reached(2);
                multiple_references();
            } else f.reached(0);
            g[edi] = pop(0xb1b61);
            g[esi] = pop(0xb1b62);
        }
        return f.finish(0xb1b66, 0x34, 4, Fields(s.memory, g[esp] + 0x34, 4));
    }

    Word run() {
        if constexpr (Entry == 0x1cc290) return tree();
        if constexpr (Entry == 0x1cc190) return cluster();
        if constexpr (Entry == 0xbc400) return clear_animation();
        if constexpr (Entry == 0x1ce0e0) return permutations();
        if constexpr (Entry == 0xb1c30) return object_event();
        if constexpr (Entry == 0xb18b0) return registered();
        if constexpr (Entry == 0xb1a70) return release_references();
    }
};
} // namespace halo2::native_update_common::actions
