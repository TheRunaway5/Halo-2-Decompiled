#pragma once
#include "physics/runtime/native_tu15_update_shape_base.hpp"

namespace halo2::native_update_common::actions {

// TU1.5 instance properties, constraint iteration and body teardown.
// Method slots are re-read from the instance at each call. The instance,
// arrays and counts may change when a reference is released.
template<Word Entry, class State, class Route>
struct PropertyService : ShapeCalls<Entry, State, Route> {
    using Base = ShapeCalls<Entry, State, Route>;
    using Base::f; using Base::s; using Base::g; using Base::flags;
    using Base::call; using Base::pop; using Base::leave; using Base::indirect;
    struct Property { Word key, value; };
    struct Array { Word values, count, capacity; };
    struct Instance {
        std::byte fields[112];
        Array bodies, constraints;
    };
    static_assert(offsetof(Instance, constraints) == 124 && sizeof(Property) == 8);

    Word set_property() {
        constexpr Word key = Entry == 0x1d75e0 ? 0x2002 : 0x2003;
        f.push(Entry, g[ecx]);
        g[ecx] = f.read(Entry + 1, g[esi] + 52);
        g[eax] = flags.logic(0, 4);
        flags.logic(g[ecx], 4);
        if (!flags.zf && flags.sf == flags.of) {
            g[edx] = f.read(Entry + 10, g[esi] + 48);
            const Fields properties(s.memory, g[edx], g[ecx] <= 512 ? g[ecx]*sizeof(Property) : 0);
            do {
                if (!flags.minus(f.field(Entry + 16, properties, g[edx] - properties.base), key, 4)) {
                    f.reached(0);
                    f.push(Entry + 34, key);
                    g[eax] = g[esp] + 4;
                    f.push(Entry + 43, g[eax]);
                    g[ecx] = g[esi];
                    call(Entry + 46, 0x31c450);
                    break;
                }
                g[eax] = flags.increment(g[eax], 4, false);
                g[edx] = flags.plus(g[edx], sizeof(Property), 4);
                flags.minus(g[eax], g[ecx], 4);
            } while (flags.sf != flags.of);
        }
        g[ecx] = f.read(Entry + 51, g[esp] + 8);
        f.push(Entry + 55, g[ecx]);
        f.push(Entry + 56, key);
        g[ecx] = g[esi];
        call(Entry + 63, 0x31c5e0);
        return leave(Entry + 68, 4, ecx);
    }

    Word crate() {
        g[eax] = f.read(0x1dd950, g[esi] + 8);
        f.object_table(0x1dd953);
        f.push(0x1dd95c, g[edi]);
        f.push(0x1dd95d, 1);
        f.push(0x1dd95f, 0);
        g[eax] = flags.logic(g[eax] & 0xffff, 4);
        f.push(0x1dd966, 0);
        g[eax] *= 3;
        g[edi] = f.body(0x1dd96b, g[edx], g[eax]);
        f.push(0x1dd96f, g[esi]);
        call(0x1dd970, 0x1ddbf0);
        f.store(0x1dd975, g[esi] + 28, g[eax], 1);
        flags.minus(g[eax], 1, 1);
        g[eax] = f.read(0x1dd97a, g[edi] + 0x12c);
        const bool multiple = !flags.zf && flags.sf == flags.of;
        g[eax] = flags.logic(multiple ? g[eax] & ~1u : g[eax] | 1, 4);
        f.store(multiple ? 0x1dd990 : 0x1dd985, g[edi] + 0x12c, g[eax]);
        return leave(multiple ? 0x1dd996 : 0x1dd98b, 0, edi);
    }

    Word advance() {
        g[esp] = flags.minus(g[esp], 8, 4);
        f.store(0x1f3413, g[edi] + 6, flags.increment(f.read(0x1f3413, g[edi] + 6, 2), 2, false), 2);
        f.push(0x1f3417, g[esi]);
        g[esi] = g[edi] + 4;
        for (;;) {
            g[eax] = f.read(0x1f3420, g[edi]);
            g[ecx] = g[esp] + 4;
            g[edx] = g[esi];
            call(0x1f3428, 0x1f3460);
            g[ecx] = signed_word(f.read(0x1f342d, g[esi] + 2, 2));
            flags.minus(g[ecx], f.read(0x1f3431, g[eax]), 4);
            if (flags.sf != flags.of) {
                g[ecx] = flags.product(g[ecx], f.read(0x1f3435, g[esp] + 4));
                g[ecx] = flags.plus(g[ecx], f.read(0x1f343a, g[eax] + 4), 4);
                f.store(0x1f343d, g[esp] + 8, g[ecx]);
                if (!flags.zf) break;
            }
            g[eax] = flags.logic(0, 4);
            g[eax] = f.read(0x1f3445, g[esi], 2);
            flags.minus(g[eax], 5, 2);
            if (flags.sf == flags.of) break;
            g[eax] = flags.increment(g[eax], 4, false);
            f.store(0x1f344f, g[esi], g[eax], 2);
            f.store(0x1f3452, g[edi] + 6, 0, 2);
        }
        const Fields saved(s.memory, g[esp], 16);
        g[esi] = f.pop(0x1f345a, saved);
        return f.finish(0x1f345e, 8, 0, saved);
    }

    Word disabled() {
        f.push(0xdda10, g[esi]);
        g[esi] = g[eax];
        f.push(0xdda13, g[edi]);
        g[ecx] = g[esi];
        call(0xdda16, 0xd80a0);
        g[ecx] = f.read(0xdda1b, moves::object::globals::object_headers);
        g[ecx] = f.read(0xdda21, g[ecx] + 68);
        g[edx] = g[eax];
        g[esi] = flags.logic(g[esi] & 0xffff, 4);
        g[eax] = g[esi]*3;
        g[edi] = f.body(0xdda2f, g[ecx], g[eax]);
        s.set(eax, flags.logic(0, 1), 1);
        if (!flags.logic(g[edx], 4)) return leave(0xdda85, 8, edi, esi);
        g[esi] = f.read(0xdda39, g[edx] + 0xe0);
        g[ecx] = flags.logic(0, 4);
        flags.logic(g[esi], 4);
        if (flags.zf || flags.sf != flags.of) return leave(0xdda85, 8, edi, esi);
        g[edx] = f.read(0xdda45, g[edx] + 0xe4);
        f.push(0xdda4b, g[ebx]);
        g[edx] = flags.plus(g[edx], 16, 4);
        do {
            g[ebx] = signed_word(f.read(0xdda50, g[edx] + 2, 2));
            if (!flags.minus(g[ebx], f.read(0xdda54, g[esp] + 20), 4)) {
                g[ebx] = signed_word(f.read(0xdda5a, g[edx], 2));
                if (!flags.minus(g[ebx], f.read(0xdda5d, g[esp] + 16), 4)) {
                    g[edx] = f.read(0xdda71, g[edi] + 0xe0, 2);
                    g[eax] = flags.shift(1, g[ecx] & 255, 4);
                    g[ebx] = pop(0xdda7f);
                    s.set(eax, bool(flags.logic(g[eax] & g[edx], 4)), 1);
                    return leave(0xdda85, 8, edi, esi);
                }
            }
            g[ecx] = flags.increment(g[ecx], 4, false);
            g[edx] = flags.plus(g[edx], 20, 4);
            flags.minus(g[ecx], g[esi], 4);
        } while (flags.sf != flags.of);
        return leave(0xdda6b, 8, ebx, edi, esi);
    }

    bool drop_reference(Word pc, Word expected = 0) {
        const Word count = g[esi] + 6;
        f.store(pc, count, flags.increment(f.read(pc, count, 2), 2, true), 2);
        return !flags.minus(f.read(pc + 4, count, 2), expected, 2);
    }

    void release_reference(Word pc, unsigned temporary) {
        f.push(pc - 1, g[esi]);
        call(pc, 0x283450);
        g[esp] = flags.plus(g[esp], 4, 4);
        if (flags.logic(g[eax], 1)) f.store(pc + 12, g[esi] + 6, 1, 2);
        else {
            g[temporary] = f.read(pc + 20, g[esi]);
            f.push(pc + 22, 1);
            g[ecx] = g[esi];
            indirect(pc + 26, pc + 28, g[temporary]);
        }
        g[eax] = f.read(pc + 28, g[esp] + 28);
    }

    void clear_property(Word pc, Word key, unsigned temporary, Word buffer) {
        g[eax] = flags.logic(0, 4);
        flags.logic(g[ecx], 4);
        if (!flags.zf && flags.sf == flags.of) {
            g[ecx] = f.read(pc, g[esi] + 48);
            do {
                if (!flags.minus(f.read(pc + 3, g[ecx]), key, 4)) {
                    f.push(pc + 24, key);
                    g[temporary] = g[esp] + buffer;
                    f.push(pc + 33, g[temporary]);
                    g[ecx] = g[esi];
                    call(pc + 36, 0x31c450);
                    break;
                }
                g[edx] = f.read(pc + 11, g[esi] + 52);
                g[eax] = flags.increment(g[eax], 4, false);
                g[ecx] = flags.plus(g[ecx], 8, 4);
                flags.minus(g[eax], g[edx], 4);
            } while (flags.sf != flags.of);
        }
        g[eax] = flags.logic(none, 4);
        f.push(pc + 44, g[eax]);
        f.push(pc + 45, key);
        g[ecx] = g[esi];
        call(pc + 52, 0x31c5e0);
    }

    bool protected_body() {
        // The guest compares both ends as signed addresses. A disabled
        // region still protects its first byte.
        constexpr Word base = 0x80061000;
        flags.minus(g[esi], base, 4);
        if (flags.sf != flags.of) g[eax] = base;
        else {
            s.set(eax, f.read(0x1d8597, 0x556588, 1), 1);
            g[ecx] = f.read(0x1d859c, 0x5565ac);
            g[edx] = base + ((g[eax] & 255u) ? g[ecx] : 0);
            flags.minus(g[esi], g[edx], 4);
            if (flags.zf || flags.sf != flags.of) return true;
            g[eax] = g[edx];
        }
        return !flags.minus(g[eax], g[esi], 4);
    }

    void release_constraints() {
        g[ebp] = flags.logic(0, 4);
        do {
            g[edi] = f.read(0x1d8490, g[eax] + offsetof(Instance, constraints));
            g[esi] = f.read(0x1d8493, g[edi] + g[ebp] + 8);
            g[edi] = flags.plus(g[edi], g[ebp], 4);
            if (drop_reference(0x1d8499)) release_reference(0x1d84a5, eax);
            f.store(0x1d84c5, g[edi] + 8, 0);
            g[ecx] = f.read(0x1d84cc, g[eax] + 0x80);
            g[ebx] = flags.increment(g[ebx], 4, false);
            g[ebp] = flags.plus(g[ebp], 12, 4);
            flags.minus(g[ebx], g[ecx], 4);
        } while (flags.sf != flags.of);
    }
    void release_bodies() {
        g[ebp] = flags.logic(0, 4);
        do {
            g[edi] = f.read(0x1d84f0, g[eax] + offsetof(Instance, bodies));
            g[esi] = f.read(0x1d84f3, g[edi] + g[ebp] + 64);
            g[ecx] = f.read(0x1d84f7, g[esi] + 52);
            g[edi] = flags.plus(g[edi], g[ebp], 4);
            clear_property(0x1d8502, 0x2001, ecx, 20);
            g[ecx] = f.read(0x1d853b, g[esi] + 52);
            clear_property(0x1d8544, 0x2002, edx, 24);
            if (drop_reference(0x1d857d)) {
                if (protected_body()) f.store(0x1d85c3, g[esi] + 6, 1, 2);
                else {
                    g[eax] = f.read(0x1d85cb, g[esi]);
                    f.push(0x1d85cd, 1);
                    g[ecx] = g[esi];
                    indirect(0x1d85d1, 0x1d85d3, g[eax]);
                }
            }
            f.store(0x1d85d3, g[edi] + 64, 0);
            g[eax] = f.read(0x1d85da, g[edi] + 80);
            flags.logic(g[eax], 4);
            if (!flags.sf) {
                g[ecx] = f.read(0x1d85e1, 0x48c938);
                g[edx] = f.read(0x1d85e7, g[ecx]);
                f.push(0x1d85e9, 18);
                g[eax] = flags.logic(g[eax] & 0x7fffffff, 4);
                f.push(0x1d85f0, g[eax]);
                g[eax] = f.read(0x1d85f1, g[edi] + 72);
                f.push(0x1d85f4, g[eax]);
                indirect(0x1d85f5, 0x1d85f8, g[edx] + 20);
            }
            g[ecx] = f.read(0x1d85f8, g[esp] + 28);
            g[eax] = f.read(0x1d85fc, g[ecx] + 0x74);
            g[ebx] = flags.increment(g[ebx], 4, false);
            g[ebp] = flags.plus(g[ebp], 96, 4);
            flags.minus(g[ebx], g[eax], 4);
            g[eax] = g[ecx];
        } while (flags.sf != flags.of);
    }

    Word release() {
        g[eax] = f.read(0x1d8470, g[esp] + 4);
        g[ecx] = f.read(0x1d8474, g[eax] + 0x80);
        g[esp] = flags.minus(g[esp], 8, 4);
        f.push(0x1d847d, g[ebx]);
        f.push(0x1d847e, g[ebp]);
        f.push(0x1d847f, g[esi]);
        g[ebx] = flags.logic(0, 4);
        flags.logic(g[ecx], 4);
        f.push(0x1d8484, g[edi]);
        if (!flags.zf && flags.sf == flags.of) release_constraints();
        g[ecx] = f.read(0x1d84da, g[eax] + 0x74);
        g[ebx] = flags.logic(0, 4);
        flags.logic(g[ecx], 4);
        if (!flags.zf && flags.sf == flags.of) release_bodies();
        g[esi] = f.read(0x1d860d, g[eax] + 0x98);
        g[ecx] = flags.logic(0, 4);
        flags.minus(g[esi], g[ecx], 4);
        f.store(0x1d8617, g[eax] + 4, 0);
        f.store(0x1d861a, g[eax] + 28, 0, 1);
        f.store(0x1d861d, g[eax] + 24, 255, 1);
        f.store(0x1d8621, g[eax] + 25, 255, 1);
        f.store(0x1d8625, g[eax] + 0x74, 0);
        f.store(0x1d8628, g[eax] + 0x80, 0);
        if (!flags.zf) {
            if (drop_reference(0x1d8630, g[ecx])) release_reference(0x1d863b, edx);
            g[ecx] = flags.logic(0, 4);
            f.store(0x1d865d, g[eax] + 0x98, g[ecx]);
        }
        g[esi] = f.read(0x1d8663, g[eax] + 0x9c);
        if (flags.minus(g[esi], g[ecx], 4)) {
            if (drop_reference(0x1d866d, g[ecx])) release_reference(0x1d8678, eax);
            f.store(0x1d8698, g[eax] + 0x9c, 0);
        }
        const Fields saved(s.memory, g[esp], 28);
        g[edi] = f.pop(0x1d86a2, saved);
        g[esi] = f.pop(0x1d86a3, saved);
        g[ebp] = f.pop(0x1d86a4, saved);
        g[ebx] = f.pop(0x1d86a5, saved);
        return f.finish(0x1d86a9, 8, 4, saved);
    }
    Word run() {
        if constexpr (Entry == 0x1d75e0 || Entry == 0x1d7660) return set_property();
        else if constexpr (Entry == 0x1dd950) return crate();
        else if constexpr (Entry == 0x1f3410) return advance();
        else if constexpr (Entry == 0xdda10) return disabled();
        else { static_assert(Entry == 0x1d8470); return release(); }
    }
};
} // namespace halo2::native_update_common::actions
