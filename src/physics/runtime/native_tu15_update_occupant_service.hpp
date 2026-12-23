#pragma once
#include "physics/runtime/native_tu15_update_service.hpp"

namespace halo2::native_update_common::actions {

template<Word Entry, class State, class Route>
struct OccupantService : Service<Entry, State, Route> {
    using Base = Service<Entry, State, Route>;
    using Base::f; using Base::s; using Base::g; using Base::flags; using Base::call;
    static constexpr Word driver = 0x248, gunner = 0x24c;
    struct Seat {
        Word flags;
        std::byte reserved[58];
        std::int16_t linked;
        std::byte rest[112];
    };
    static_assert(sizeof(Seat) == 0xb0 && offsetof(Seat, linked) == 0x3e);

    void parent() {
        g[edi] = f.read(0xced4f, g[esi] + 20);
        if (!flags.minus(g[edi], g[ebp], 4) ||
            flags.minus(f.read(0xced56, g[esi] + 0x12c), g[ebp], 4)) return;
        g[ecx] = f.read(0xced5e, g[edx] + 68);
        g[eax] = flags.logic(g[edi] & 0xffff, 4);
        f.store(0xced68, g[esp] + 28, g[edx]);
        g[eax] *= 3;
        s.set(ecx, f.read(0xced6f, g[ecx] + g[eax]*4 + 3, 1), 1);
        g[edx] = flags.shift(1, g[ecx] & 255, 4);
        flags.logic(g[edx] & 3, 1);
        g[edx] = f.read(0xced7d, g[esp] + 28);
        if (!flags.zf) f.store(0xced83, g[esi] + gunner, g[edi]);
    }
    void consider_gunner() {
        if (flags.zf) return;
        g[eax] = f.read(0xcef15, g[esi] + gunner);
        if (!flags.minus(g[eax], none, 4) || !flags.minus(g[eax], f.read(0xcef20, g[esi] + driver), 4))
            f.store(0xcef28, g[esi] + gunner, g[ebp]);
    }
    void claim() {
        s.set(eax, f.read(0xcee91, g[esp] + 19, 1), 1);
        if (flags.logic(g[eax], 1)) {
            g[eax] = f.read(0xcee99, g[esi] + 0x134);
            g[eax] = flags.right(g[eax], 1, 4, false);
            if (!flags.logic(g[eax] & 1, 1)) {
                g[ecx] = f.read(0xceea5, g[esi] + driver);
                g[eax] = flags.logic(none, 4);
                if (!flags.minus(g[ecx], g[eax], 4)) {
                    flags.logic(g[ebx], 1);
                    f.store(0xceeb4, g[esi] + driver, g[ebp]);
                    if (!flags.zf && !flags.minus(f.read(0xceebc, g[esi] + gunner), g[eax], 4))
                        f.store(0xcef28, g[esi] + gunner, g[ebp]);
                    return;
                }
            }
        }
        flags.logic(g[ebx], 1);
        consider_gunner();
    }
    void inherit() {
        s.set(eax, f.read(0xcee5a, g[eax] + offsetof(Seat, linked), 2), 2);
        if (!flags.minus(g[eax], none, 2)) return;
        g[eax] = flags.product(signed_word(g[eax]), sizeof(Seat));
        g[eax] = flags.plus(g[eax], g[edi], 4);
        g[eax] = f.read(0xcee6f, g[eax]);
        g[edx] = flags.right(g[eax], 2, 4, false);
        if (flags.logic(g[edx] & 1, 1)) f.store(0xcee7b, g[esp] + 19, 1, 1);
        g[eax] = flags.right(g[eax], 3, 4, false);
        if (flags.logic(g[eax] & 1, 1)) s.set(ebx, 1, 1);
    }
    // First pass admits ordinary occupants. Linked seats are reconsidered
    // on the second pass only when the child state has its high bit set.
    bool eligible() {
        bool allow = false;
        if (!flags.minus(f.read(0xcee33, g[esp] + 28), 0, 4)) {
            if (!flags.logic(g[edx], 1)) {
                g[ebp] = signed_word(f.read(0xcee42, g[ecx] + 0x346, 2));
                flags.logic(f.read(0xcee49, g[ecx] + g[ebp] + 8, 1) & 1, 1);
                g[ebp] = f.read(0xcee4e, g[esp] + 20);
                if (flags.zf) return true;
            }
        } else if (flags.logic(g[edx], 1)) {
            g[ecx] = signed_word(f.read(0xceec8, g[ecx] + 0x346, 2));
            g[ebp] = f.read(0xceecf, g[esp] + 24);
            g[ecx] = f.read(0xceed3, g[ecx] + g[ebp] + 4);
            g[ebp] = f.read(0xceed7, g[esp] + 20);
            g[ecx] = flags.right(g[ecx], 31, 4, false);
            allow = flags.logic(g[ecx] & 1, 1);
        }
        s.set(ecx, allow ? 1 : flags.logic(0, 1), 1);
        if (flags.logic(g[edx], 1)) inherit();
        return flags.logic(g[ecx], 1);
    }

    void seated() {
        g[edi] = f.read(0xceddc, g[ebx] + 0x1cc);
        g[eax] = flags.product(signed_word(g[eax]), sizeof(Seat));
        g[ecx] = f.read(0xcedeb, g[eax] + g[edi]);
        g[eax] = flags.plus(g[eax], g[edi], 4);
        g[edx] = flags.right(g[ecx], 11, 4, false);
        s.set(edx, flags.logic(g[edx] & 1, 1), 1);
        if (!flags.zf) {
            g[ebx] = flags.right(g[ecx], 13, 4, false);
            if (!flags.logic(g[ebx] & 1, 1)) return;
        }
        g[ebx] = flags.right(g[ecx], 2, 4, false);
        s.set(ebx, flags.logic(g[ebx] & 1, 1), 1);
        f.store(0xcee10, g[esp] + 19, g[ebx], 1);
        g[ebx] = flags.right(g[ecx], 3, 4, false);
        g[ecx] = flags.right(g[ecx], 18, 4, false);
        s.set(ebx, flags.logic(g[ebx] & 1, 1), 1);
        flags.logic(g[ecx] & 1, 1);
        g[ecx] = f.read(0xcee22, g[esp] + 24);
        if (!flags.zf && flags.minus(f.read(0xcee28, g[ecx] + 0x13c), none, 4)) s.set(ebx, 1, 1);
        if (eligible()) claim();
    }

    void occupant() {
        s.set(eax, f.read(0xcedcb, g[edi] + 0x1fc, 2), 2);
        if (!flags.minus(g[eax], none, 2)) {
            g[ecx] = f.read(0xceef2, g[edi]);
            g[edx] = f.read(0xceef4, 0x4f0414);
            g[ecx] = this->tag_offset(g[ecx]);
            g[eax] = this->tag(0xcef03, g[edx], g[ecx]);
            g[ecx] = f.read(0xcef07, g[eax] + 0xbc);
            g[ecx] = flags.right(g[ecx], 25, 4, false);
            flags.logic(g[ecx] & 1, 1);
            consider_gunner();
        } else seated();
        f.push(0xcef2e, g[ebp]);
        call(0xcef2f, 0xcecf0);
        g[edx] = f.read(0xcef34, 0x4ecbd0);
        const Fields saved(s.memory, g[esp] + 24, 12);
        g[ebx] = f.field(0xcef3a, saved, 8);
        g[edi] = f.field(0xcef3e, saved, 0);
    }

    void traverse() {
        g[ebp] = f.read(0xced91, g[esi] + 16);
        flags.minus(g[ebp], none, 4);
        f.store(0xced97, g[esp] + 20, g[ebp]);
        while (!flags.zf) {
            g[ecx] = f.read(0xceda1, g[edx] + 68);
            g[eax] = this->object_offset(g[ebp]);
            g[edi] = f.body(0xcedae, g[ecx], g[eax]);
            s.set(ecx, f.read(0xcedb2, g[edi] + 0xaa, 1), 1);
            g[eax] = flags.shift(1, g[ecx] & 255, 4);
            f.store(0xcedbf, g[esp] + 24, g[edi]);
            if (flags.logic(g[eax] & 3, 1)) occupant();
            g[ebp] = f.read(0xcef42, g[edi] + 12);
            flags.minus(g[ebp], none, 4);
            f.store(0xcef48, g[esp] + 20, g[ebp]);
        }
    }

    Word run() {
        static_assert(Entry == 0xcecf0);
        g[esp] = flags.minus(g[esp], 24, 4);
        g[eax] = f.read(0xcecf3, g[esp] + 28);
        g[edx] = f.read(0xcecf7, 0x4ecbd0);
        g[ecx] = f.read(0xcecfd, g[edx] + 68);
        g[eax] = flags.logic(g[eax] & 0xffff, 4);
        f.push(0xced05, g[ebx]);
        g[eax] *= 3;
        f.push(0xced09, g[ebp]); f.push(0xced0a, g[esi]);
        g[esi] = f.body(0xced0b, g[ecx], g[eax]);
        g[eax] = f.read(0xced0f, g[esi]);
        g[ecx] = f.read(0xced11, 0x4f0414);
        g[eax] = this->tag_offset(g[eax]);
        g[ebx] = this->tag(0xced1f, g[ecx], g[eax]);
        g[eax] = f.read(0xced23, g[esi] + driver);
        g[ebp] = flags.logic(none, 4);
        f.store(0xced2c, g[esi] + driver, g[ebp]);
        f.store(0xced32, g[esi] + gunner, g[ebp]);
        g[ecx] = f.read(0xced38, g[ebx] + 0xbc);
        g[ecx] = flags.right(g[ecx], 26, 4, false);
        flags.logic(g[ecx] & 1, 1);
        f.push(0xced44, g[edi]);
        f.store(0xced45, g[esp] + 32, g[ebx]);
        f.store(0xced49, g[esp] + 36, g[eax]);
        if (!flags.zf) parent();
        f.store(0xced89, g[esp] + 28, 0);
        do {
            traverse();
            g[eax] = f.read(0xcef52, g[esp] + 28);
            g[eax] = flags.increment(g[eax], 4, false);
            flags.minus(g[eax], 2, 4);
            f.store(0xcef5a, g[esp] + 28, g[eax]);
        } while (flags.sf != flags.of);
        g[eax] = f.read(0xcef64, g[esi] + driver);
        g[edx] = f.read(0xcef6a, g[esp] + 36);
        flags.minus(g[edx], g[eax], 4);
        {
            const Fields saved(s.memory, g[esp], 16);
            g[edi] = f.pop(0xcef70, saved); g[esi] = f.pop(0xcef71, saved);
            g[ebp] = f.pop(0xcef72, saved); g[ebx] = f.pop(0xcef73, saved);
        }
        if (!flags.zf) {
            g[eax] = f.read(0xcef76, g[esp] + 28);
            call(0xcef7a, 0x1c49d0);
        }
        return f.finish(0xcef82, 24, 4, Fields(s.memory, g[esp] + 24, 4));
    }
};
} // namespace halo2::native_update_common::actions
