#pragma once
#include "physics/runtime/native_tu15_frame_stores.hpp"
#include "physics/runtime/native_tu15_update_service.hpp"

namespace halo2::native_update_common::actions {

template<Word Entry, class State, class Route>
struct PlacementService : Service<Entry, State, Route> {
    using Base = Service<Entry, State, Route>;
    using Base::f; using Base::s; using Base::g; using Base::flags;
    using Base::call; using Base::pop; using Base::leave; using Base::object_offset;
    static constexpr Word slots = 0x218;
    static constexpr Word capacity = 4;

    Word place() {
        g[esp] = flags.minus(g[esp], 32, 4);
        f.push(0xc6853, g[esi]);
        g[esi] = f.read(0xc6854, g[esp] + 40);
        f.push(0xc6858, g[edi]);
        g[edi] = g[esi];
        call(0xc685b, 0xcef90);
        g[eax] = flags.logic(0, 4);
        static constexpr native_frame_stores::Field clear[]{
            {0xc6862,0,4,0}, {0xc6866,4,4,0}, {0xc686a,8,4,0}, {0xc686e,12,4,0},
            {0xc6872,16,4,0}, {0xc6876,20,4,0}, {0xc687a,24,4,0}, {0xc687e,28,4,0}};
        native_frame_stores::publish(f, g[esp] + 8, clear);
        g[edi] = g[esp] + 8;
        g[eax] = g[esi];
        f.store(0xc6888, g[edi], 8);
        call(0xc6890, 0xe8e50);
        f.push(0xc6895, g[esi]);
        call(0xc6896, 0xcecf0);
        const Fields stack(s.memory, g[esp], 44);
        g[edi] = f.pop(0xc689b, stack);
        g[esi] = f.pop(0xc689c, stack);
        return f.finish(0xc68a0, 32, 4, stack);
    }

    bool duplicate() {
        g[edx] = f.read(0xceffe, 0x4f3218);
        if (flags.minus(f.read(0xcf004, g[edx] + 8), 2, 4)) return false;
        f.object_table(0xcf00a);
        g[eax] = object_offset(g[esi]);
        g[eax] = f.body(0xcf01d, g[edx], g[eax]);
        g[ecx] = f.read(0xcf021, g[eax]);
        f.push(0xcf023, g[ecx]);
        g[eax] = g[edi];
        call(0xcf026, 0xcfaa0);
        return flags.logic(g[eax], 1);
    }
    void add_item() {
        g[eax] = f.read(0xcefd1, g[ebx] + 0x1c4);
        g[eax] += g[ebp]*8;
        g[eax] = f.read(0xcefda, g[eax] + 4);
        if (!flags.minus(g[eax], none, 4)) return;
        f.push(0xcefe2, 0);
        f.push(0xcefe4, g[edi]);
        f.push(0xcefe5, g[eax]);
        g[esi] = g[esp] + 24;
        call(0xcefea, 0xb9960);
        g[ecx] = g[esi];
        f.push(0xceff1, g[ecx]);
        call(0xceff2, 0xb9b70);
        g[esi] = g[eax];
        if (!flags.minus(g[esi], none, 4)) return;
        if (!duplicate()) {
            f.push(0xcf02f, 1);
            f.push(0xcf031, g[esi]);
            f.push(0xcf032, g[edi]);
            call(0xcf033, 0xcf5a0);
            if (flags.logic(g[eax], 1)) return;
        }
        f.push(0xcf03c, g[esi]);
        call(0xcf03d, 0xba570);
    }
    Word starting_items() {
        f.object_table(0xcef90);
        g[eax] = object_offset(g[edi]);
        g[eax] = f.body(0xcefa3, g[edx], g[eax]);
        g[ecx] = f.read(0xcefa7, g[eax]);
        g[edx] = f.read(0xcefa9, 0x4f0414);
        g[esp] = flags.minus(g[esp], 0xc4, 4);
        g[ecx] = this->tag_offset(g[ecx]);
        f.push(0xcefbe, g[ebx]);
        g[ebx] = this->tag(0xcefbf, g[edx], g[ecx]);
        g[eax] = f.read(0xcefc3, g[ebx] + 0x1c0);
        f.push(0xcefc9, g[ebp]);
        g[ebp] = flags.logic(0, 4);
        flags.logic(g[eax], 4);
        if (!flags.zf && flags.sf == flags.of) {
            f.push(0xcefd0, g[esi]);
            do {
                add_item();
                g[eax] = f.read(0xcf042, g[ebx] + 0x1c0);
                g[ebp] = flags.increment(g[ebp], 4, false);
                flags.minus(g[ebp], g[eax], 4);
            } while (flags.sf != flags.of);
            g[esi] = pop(0xcf04d);
        }
        const Fields stack(s.memory, g[esp], 0xc4 + 12);
        g[ebp] = f.pop(0xcf04e, stack);
        g[ebx] = f.pop(0xcf04f, stack);
        return f.finish(0xcf056, 0xc4, 0, stack);
    }

    Word contains() {
        f.object_table(0xcfaa0);
        g[eax] = flags.logic(g[eax] & 0xffff, 4);
        f.push(0xcfaae, g[ebp]);
        g[ebp] = f.read(0xcfaaf, g[esp] + 8);
        g[eax] *= 3;
        g[ecx] = f.body(0xcfab6, g[edx], g[eax]);
        f.push(0xcfaba, g[esi]); f.push(0xcfabb, g[edi]);
        s.set(eax, flags.logic(0, 1), 1);
        g[edi] = flags.logic(0, 4);
        g[esi] = g[ecx] + slots;
        do {
            g[ecx] = f.read(0xcfac6, g[esi]);
            if (flags.minus(g[ecx], none, 4)) {
                g[ecx] = object_offset(g[ecx]);
                g[ecx] = f.body(0xcfad6, g[edx], g[ecx]);
                if (!flags.minus(f.read(0xcfada, g[ecx]), g[ebp], 4)) {
                    const Fields stack(s.memory, g[esp], 16);
                    g[edi] = f.pop(0xcfaed, stack);
                    g[esi] = f.pop(0xcfaee, stack);
                    g[ebp] = f.pop(0xcfaef, stack);
                    s.set(eax, 1, 1);
                    f.pop(0xcfaf2, stack);
                    g[esp] += 4;
                    return 0;
                }
            }
            g[edi] = flags.increment(g[edi], 4, false);
            g[esi] = flags.plus(g[esi], 4, 4);
            flags.minus(g[edi], capacity, 4);
        } while (flags.sf != flags.of);
        return leave(0xcfae7, 4, edi, esi, ebp);
    }
    Word available() {
        f.object_table(0xcfb00);
        g[eax] = object_offset(g[eax]);
        g[ecx] = f.body(0xcfb11, g[edx], g[eax]);
        g[edx] = flags.logic(none, 4);
        g[eax] = flags.logic(0, 4);
        g[ecx] = flags.plus(g[ecx], slots, 4);
        const Fields items(s.memory, g[ecx], 4*capacity);
        do {
            if (!flags.minus(f.field(0xcfb20, items, g[eax]*4), none, 4)) return leave(0xcfb31, 0);
            g[eax] = flags.increment(g[eax], 4, false);
            g[ecx] = flags.plus(g[ecx], 4, 4);
            flags.minus(g[eax], capacity, 4);
        } while (flags.sf != flags.of);
        s.set(eax, g[edx], 2);
        return leave(0xcfb31, 0);
    }

    Word next_slot() {
        f.push(0xce3a0, g[esi]);
        g[esi] = g[ecx];
        f.object_table(0xce3a3);
        g[eax] = object_offset(g[eax]);
        f.push(0xce3b4, g[edi]);
        g[edi] = f.body(0xce3b5, g[edx], g[eax]);
        g[eax] = flags.logic(none, 4);
        if (!flags.minus(g[esi], none, 2)) g[esi] = flags.logic(0, 4);
        g[ecx] = g[esi];
        do {
            g[edx] = signed_word(g[ecx]);
            flags.minus(f.read(0xce3d3, g[edi] + 0x23e + g[edx], 1), 0, 1);
            if (!flags.zf && flags.sf == flags.of) {
                flags.minus(g[ecx], g[esi], 2);
                g[eax] = g[ecx];
                if (!flags.zf || !flags.logic(g[ebx], 2)) break;
            }
            flags.logic(g[ebx], 2);
            if (flags.sf != flags.of)
                g[ecx] = flags.logic(g[ecx], 2) ? g[edx] - 1 : 1;
            else if (!flags.minus(g[ecx], 1, 2))
                g[ecx] = flags.logic(0, 4);
            else g[ecx] = g[edx] + 1;
        } while (flags.minus(g[ecx], g[esi], 2));
        return leave(0xce411, 0, edi, esi);
    }

    Word run() {
        if constexpr (Entry == 0xc6850) return place();
        else if constexpr (Entry == 0xcef90) return starting_items();
        else if constexpr (Entry == 0xcfaa0) return contains();
        else if constexpr (Entry == 0xcfb00) return available();
        else { static_assert(Entry == 0xce3a0); return next_slot(); }
    }
};
} // namespace halo2::native_update_common::actions
