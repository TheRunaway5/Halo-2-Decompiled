#pragma once
#include "physics/runtime/native_tu15_frame_search.hpp"
#include "physics/runtime/native_tu15_update_service.hpp"

namespace halo2::native_update_common::actions {
// TU1.5 walks two ordered fallback lists. Wildcard expansion can advance
// the current graph and replace its keys. Use the child's live outputs
// on each retry and keep the three optional destinations in source order.
template<Word Entry, class State, class Route>
struct GraphFallback : Service<Entry, State, Route> {
    using Base = Service<Entry, State, Route>;
    using Base::f; using Base::s; using Base::g; using Base::flags;
    using Base::call; using Base::pop; using Base::leave; using Base::tag;

    Word local(Word pc, Word offset, Word size = 4) { return f.read(pc, g[esp] + offset, size); }
    void save(Word pc, Word offset, Word value, Word size = 4) { f.store(pc, g[esp] + offset, value, size); }

    void wildcard(bool first) {
        const Word pc = first ? 0x1e4a82 : 0x1e4afe;
        if (!first) g[ecx] = g[esp] + 0x18;
        f.push(pc, g[ecx]);
        g[edx] = g[esp] + 0x18;
        f.push(pc + 5, g[edx]);
        g[ebx] = g[esp] + 0x24;
        g[esi] = g[esp] + 0x28;
        if (first) {
            save(0x1e4a90, 0x1c, g[edi]);
            save(0x1e4a94, 0x20, g[edi]);
            save(0x1e4a98, 0x24, g[edi]);
            save(0x1e4a9c, 0x34, g[eax]);
        }
        call(first ? 0x1e4aa0 : 0x1e4b0c, 0x2a0100);
    }

    void candidate() {
        g[ecx] = local(0x1e4ab4, 0x4c);
        const native_frame_search::Saved unset{g[esp] + 0x48, 2, {g[edi], g[edi]}, 2};
        if (!native_frame_search::lookup(f, g, {g[eax] + 0x14, g[ecx], 12, 0x1e4ace}, unset)) {
            f.push(0x1e4ab8, 12);
            f.push(0x1e4aba, g[ecx]);
            g[eax] = flags.plus(g[eax], 0x14, 4);
            f.push(0x1e4abe, g[eax]);
            save(0x1e4abf, 0x54, g[edi], 2);
            save(0x1e4ac4, 0x56, g[edi], 2);
            call(0x1e4ac9, 0x1e5810);
        }
        if (flags.logic(g[eax], 4)) {
            f.reached(0);
            g[edx] = f.read(0x1e4ad2, g[eax] + 8);
            g[eax] = local(0x1e4ad5, 0x50);
            g[ecx] = f.read(0x1e4ad9, g[edx] + g[eax] * 8 + 4);
            g[edx] = local(0x1e4add, 0x54);
            g[eax] = f.read(0x1e4ae1, g[ecx] + g[edx] * 4);
            save(0x1e4ae4, 0x48, g[eax]);
        }
        g[ebp] = local(0x1e4ae8, 0x48);
        g[eax] = flags.right(g[ebp], 16, 4, false);
        flags.minus(g[eax], g[edi], 2);
        save(0x1e4af4, 0x10, g[ebp]);
    }

    void copy_key(Word pc, Word arguments, Word key, unsigned reg) {
        g[eax] = local(pc, arguments);
        if (flags.logic(g[eax], 4)) {
            g[reg] = local(pc + 8, key);
            f.store(pc + 12, g[eax], g[reg]);
        }
    }

    Word transition() {
        g[esp] = flags.minus(g[esp], 0x2c, 4);
        f.push(0x1e4a43, g[edi]);
        g[edi] = flags.logic(none, 4);
        flags.minus(g[eax], g[edi], 4);
        save(0x1e4a49, 4, g[edi], 2);
        save(0x1e4a4e, 6, g[edi], 2);
        if (flags.zf) {
            f.reached(1);
            g[edx] = local(0x1e4b5e, 4);
            g[eax] = local(0x1e4b62, 0x38);
            f.store(0x1e4b66, g[eax], g[edx]);
            g[edi] = pop(0x1e4b68);
            g[esp] = flags.plus(g[esp], 0x2c, 4);
            return leave(0x1e4b6c, 36);
        }
        g[ecx] = local(0x1e4a59, 0x34);
        f.push(0x1e4a5d, g[ebx]);
        save(0x1e4a5e, 0x18, g[ecx]);
        g[ecx] = flags.logic(0, 4);
        f.push(0x1e4a64, g[ebp]);
        f.push(0x1e4a65, g[esi]);
        save(0x1e4a66, 0x30, 0);
        save(0x1e4a6a, 0x34, 0);
        save(0x1e4a6e, 0x38, 0);
        g[ecx] = g[esp] + 0x18;
        save(0x1e4a76, 0x24, g[edx]);
        save(0x1e4a7a, 0x28, g[eax]);
        g[eax] = local(0x1e4a7e, 0x48);
        wildcard(true);
        g[ebp] = local(0x1e4aa5, 0x10);
        while (flags.logic(g[eax], 4)) {
            candidate();
            if (!flags.zf) break;
            f.reached(2);
            wildcard(false);
        }
        copy_key(0x1e4b13, 0x58, 0x14, ecx);
        copy_key(0x1e4b21, 0x5c, 0x18, edx);
        copy_key(0x1e4b2f, 0x60, 0x1c, ecx);
        if (flags.minus(local(0x1e4b3d, 0x12, 2), g[edi], 2)) {
            f.reached(3);
            g[edx] = local(0x1e4b44, 0x40);
            f.push(0x1e4b48, g[ebp]);
            call(0x1e4b49, 0x1e5c80);
        }
        g[eax] = local(0x1e4b4e, 0x44);
        g[esi] = pop(0x1e4b52);
        f.store(0x1e4b53, g[eax], g[ebp]);
        g[ebp] = pop(0x1e4b55);
        g[ebx] = pop(0x1e4b56);
        g[edi] = pop(0x1e4b57);
        g[esp] = flags.plus(g[esp], 0x2c, 4);
        return leave(0x1e4b5b, 36);
    }

    void try_pair() {
        g[eax] = g[esp] + 0x1c;
        f.push(0x1d3e6d, g[eax]);
        g[eax] = signed_word(local(0x1d3e6e, 0x44, 2));
        g[ecx] = g[esp] + 0x24;
        f.push(0x1d3e77, g[ecx]);
        g[ecx] = local(0x1d3e78, 0x44);
        g[edx] = g[esp] + 0x2c;
        f.push(0x1d3e80, g[edx]);
        g[edx] = f.read(0x1d3e81, g[esi] + 0x78);
        g[edi] = signed_word(g[ebp]);
        f.push(0x1d3e87, g[edi]);
        f.push(0x1d3e88, g[eax]);
        f.push(0x1d3e89, g[ecx]);
        g[ecx] = local(0x1d3e8a, 0x2c);
        f.push(0x1d3e8e, g[edx]);
        g[edx] = f.read(0x1d3e8f, g[esi] + 0x70);
        g[eax] = g[esp] + 0x44;
        f.push(0x1d3e96, g[eax]);
        g[eax] = f.read(0x1d3e97, g[esi] + 0x74);
        f.push(0x1d3e9a, g[ecx]);
        g[ebx] = flags.increment(g[ebx], 4, false);
        call(0x1d3e9c, 0x1e4a40);
        g[edx] = f.read(0x1d3ea1, g[eax]);
        g[eax] = flags.right(g[edx], 16, 4, false);
        flags.minus(g[eax], none, 2);
        save(0x1d3eac, 0x2c, g[edx]);
    }

    bool resolve() {
        g[ecx] = flags.logic(0, 4);
        for (;;) {
            flags.minus(g[ecx], 4, 4);
            if (flags.sf == flags.of) break;
            g[ebp] = local(0x1d3e59, 12);
            g[ecx] = flags.increment(g[ecx], 4, false);
            save(0x1d3e5e, 16, g[ecx]);
            g[ebx] = flags.logic(0, 4);
            for (;;) {
                flags.minus(g[ebx], 11, 4);
                if (flags.sf == flags.of) break;
                try_pair();
                if (!flags.zf) {
                    f.reached(0);
                    save(0x1d3ec3, 0x44, 0, 1);
                    break;
                }
                s.set(ebp, f.read(0x1d3eb2, 0x47c1d8 + g[edi] * 2, 2), 2);
                if (!flags.minus(g[ebp], local(0x1d3eba, 12, 2), 2)) break;
                f.reached(1);
            }
            if (!flags.minus(g[eax], none, 2)) {
                g[ecx] = signed_word(local(0x1d3ece, 0x40, 2));
                g[ecx] = signed_word(f.read(0x1d3ed3, 0x45012c + g[ecx] * 2, 2));
                flags.minus(g[ecx], local(0x1d3edb, 0x18, 2), 2);
                save(0x1d3ee0, 0x40, g[ecx]);
                if (flags.zf) return false;
                f.reached(2);
            }
            s.set(ecx, local(0x1d3ee6, 0x44, 1), 1);
            if (!flags.logic(g[ecx], 1)) break;
            g[ecx] = local(0x1d3e49, 16);
        }
        return flags.minus(g[eax], none, 2) != 0;
    }

    Word select() {
        g[esp] = flags.minus(g[esp], 0x28, 4);
        g[ecx] = f.read(0x1d3e03, g[esi] + 0x68);
        g[edx] = f.read(0x1d3e06, moves::animation::globals::tag_instances);
        g[ecx] = flags.logic(g[ecx] & 0xffff, 4);
        f.push(0x1d3e12, g[ebx]);
        g[ecx] = flags.shift(g[ecx], 4, 4);
        g[ecx] = tag(0x1d3e16, g[edx], g[ecx]);
        g[edx] = local(0x1d3e1a, 0x38);
        f.push(0x1d3e1e, g[ebp]);
        g[ebp] = local(0x1d3e1f, 0x40);
        s.set(eax, flags.logic(0xffff, 2), 2);
        save(0x1d3e27, 16, g[ecx]);
        f.push(0x1d3e2b, g[edi]);
        save(0x1d3e2c, 0x2c, 0xffff, 2);
        save(0x1d3e33, 0x2e, g[eax], 2);
        save(0x1d3e38, 0x18, g[edx]);
        save(0x1d3e3c, 12, g[ebp]);
        save(0x1d3e40, 0x44, 1, 1);
        if (resolve()) {
            g[eax] = local(0x1d3ef8, 0x3c);
            g[ebx] = flags.minus(g[eax], 0x0600008b, 4) ? 0x3f : 0x803f;
            const Fields args(s.memory, g[esp] + 0x2c, 0x18);
            g[edi] = f.field(0x1d3f0d, args, 0x14);
            g[edx] = f.field(0x1d3f11, args, 0);
            f.push(0x1d3f15, 2);
            f.push(0x1d3f17, g[ebp]);
            f.push(0x1d3f18, g[edi]);
            f.push(0x1d3f19, g[eax]);
            g[eax] = local(0x1d3f1a, 0x48);
            f.push(0x1d3f1e, g[edx]);
            f.push(0x1d3f1f, g[eax]);
            g[eax] = g[esi];
            call(0x1d3f22, 0x1d36c0);
            g[ecx] = local(0x1d3f27, 0x48);
            if (flags.logic(g[ecx], 4)) f.store(0x1d3f2f, g[ecx], g[edi], 2);
            g[ecx] = local(0x1d3f32, 0x4c);
            if (flags.logic(g[ecx], 4)) {
                f.reached(3);
                g[edi] = pop(0x1d3f3a);
                f.store(0x1d3f3b, g[ecx], g[ebp], 2);
                g[ebp] = pop(0x1d3f3e);
                g[ebx] = pop(0x1d3f3f);
                g[esp] = flags.plus(g[esp], 0x28, 4);
                return leave(0x1d3f43, 24);
            }
        } else {
            s.set(eax, flags.logic(0, 1), 1);
        }
        g[edi] = pop(0x1d3f48);
        g[ebp] = pop(0x1d3f49);
        g[ebx] = pop(0x1d3f4a);
        g[esp] = flags.plus(g[esp], 0x28, 4);
        return leave(0x1d3f4e, 24);
    }

    Word run() {
        if constexpr (Entry == 0x1d3e00) return select();
        if constexpr (Entry == 0x1e4a40) return transition();
    }
};
} // namespace halo2::native_update_common::actions
