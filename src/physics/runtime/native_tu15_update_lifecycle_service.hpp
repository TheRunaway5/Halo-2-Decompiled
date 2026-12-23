#pragma once
#include "physics/runtime/native_tu15_update_service.hpp"

namespace halo2::native_update_common::actions {

// Object factory and deletion services exposed through LiveSupport.
// Here the factory's query is still an observable child, including the
// matrix and tag data it writes into the caller's 0x54-byte workspace.
template<Word Entry, class State, class Route>
struct LifecycleService : Service<Entry, State, Route> {
    using Base = Service<Entry, State, Route>;
    using Base::f; using Base::s; using Base::g; using Base::flags;
    using Base::call; using Base::pop; using Base::leave;
    using Base::object_offset; using Base::tag_offset; using Base::tag;
    static constexpr Word headers = moves::object::globals::object_headers;
    static constexpr Word schedule = 0x4eabc4;
    struct RigidBody {
        std::byte prefix[30];
        std::int16_t motion;
        std::byte rest[112];
    };
    static_assert(sizeof(RigidBody) == 144);

    void stationary(Word pc) {
        const Word address = g[edi] + 0x12c;
        f.store(pc, address, flags.logic(f.read(pc, address) | 2, 4));
    }
    void crate_flags() {
        if (!flags.minus(g[ecx], none, 4)) return;
        g[edx] = f.read(0x11e35e, 0x4f0414);
        g[ecx] = tag_offset(g[ecx]);
        g[ecx] = tag(0x11e36d, g[edx], g[ecx]);
        if (flags.logic(f.read(0x11e371, g[ecx] + 0xbc, 1) & 1, 1)) stationary(0x11e37a);
        g[ecx] = f.read(0x11e381, g[ecx] + 0x38);
        if (!flags.minus(g[ecx], none, 4)) return;
        g[ecx] = tag_offset(g[ecx]);
        g[ecx] = tag(0x11e392, g[edx], g[ecx]);
        g[ecx] = f.read(0x11e396, g[ecx] + 0x24);
        if (!flags.minus(g[ecx], none, 4)) return;
        g[ecx] = tag_offset(g[ecx]);
        g[ecx] = tag(0x11e3a7, g[edx], g[ecx]);
        const Fields bodies(s.memory, g[ecx] + 0x38, 8);
        g[edx] = f.field(0x11e3ab, bodies, 0);
        s.set(eax, flags.logic(0, 1), 1);
        flags.logic(g[edx], 4);
        if (!flags.zf && flags.sf == flags.of) {
            g[ecx] = f.field(0x11e3b4, bodies, 4);
            g[ecx] = flags.plus(g[ecx], offsetof(RigidBody, motion), 4);
            // Never skip a later read if one moving body was found.
            do {
                const Word batch = std::min(g[edx], Word(4096 / sizeof(RigidBody)));
                const Fields entries(s.memory, g[ecx], (batch - 1)*sizeof(RigidBody) + 2);
                for (Word i = 0; i < batch; ++i) {
                    s.set(esi, f.template field<2>(0x11e3c0, entries, i*sizeof(RigidBody)), 2);
                    if (flags.minus(g[esi], 1, 2) && flags.minus(g[esi], 2, 2)) s.set(eax, 1, 1);
                    g[ecx] = flags.plus(g[ecx], sizeof(RigidBody), 4);
                    g[edx] = flags.increment(g[edx], 4, true);
                }
            } while (!flags.zf);
            if (flags.logic(g[eax], 1)) return;
        }
        stationary(0x11e3de);
    }
    Word crate() {
        g[esp] = flags.minus(g[esp], 0x54, 4);
        f.push(0x11e323, g[ebx]);
        f.push(0x11e324, g[ebp]);
        g[ebp] = f.read(0x11e325, g[esp] + 0x60);
        g[ecx] = flags.logic(g[ebp] & 0xffff, 4);
        g[eax] = g[ecx]*3;
        f.object_table(0x11e334);
        f.push(0x11e33d, g[esi]);
        f.push(0x11e33e, g[edi]);
        g[edi] = f.body(0x11e33f, g[edx], g[eax]);
        g[eax] = f.read(0x11e343, g[esp] + 0x6c);
        f.store(0x11e347, g[edi] + 0x12c, 0);
        g[ecx] = f.read(0x11e351, g[eax]);
        s.set(ebx, flags.logic(0, 1), 1);
        crate_flags();

        g[eax] = g[ebp];
        g[esi] = g[esp] + 16;
        call(0x11e3eb, 0x212c70);
        bool available = false;
        if (flags.logic(g[eax], 1)) {
            g[ecx] = f.read(0x11e3f4, g[esp] + 0x58);
            g[eax] = f.read(0x11e3f8, g[ecx] + 0x38);
            flags.logic(g[eax], 4);
            available = !flags.zf && flags.sf == flags.of;
        }
        f.reached(available);
        s.set(eax, available ? 1 : g[ebx], 1);
        const Fields saved(s.memory, g[esp], 0x68);
        g[edi] = f.pop(0x11e403, saved);
        g[esi] = f.pop(0x11e404, saved);
        g[ebp] = f.pop(0x11e405, saved);
        g[ebx] = f.pop(0x11e406, saved);
        return f.finish(0x11e40a, 0x54, 12, saved);
    }

    void schedule_count(Word pc, Word list, bool remove) {
        const Word address = list + 4;
        f.store(pc, address, flags.increment(f.read(pc, address, 2), 2, remove), 2);
    }
    Word postpone() {
        g[edx] = flags.right(g[eax], 14, 4, false);
        if (!flags.logic(g[edx] & 1, 1)) {
            g[eax] = flags.right(g[eax], 15, 4, false);
            if (!flags.logic(g[eax] & 1, 1)) {
                f.reached(0);
                g[eax] = f.read(0xbd9b8, schedule);
                g[edx] = f.read(0xbd9bd, g[eax] + 8);
                f.store(0xbd9c0, g[ecx] + 28, g[edx]);
                f.store(0xbd9c3, g[eax] + 8, g[esi]);
                const Word address = g[ecx] + 4;
                f.store(0xbd9c6, address, flags.logic(f.read(0xbd9c6, address) | 0x4000, 4));
                if (flags.logic(f.read(0xbd9cd, g[edi] + 2, 1) & 1, 1))
                    schedule_count(0xbd9d3, g[eax], false);
            }
        }
        g[eax] = f.read(0xbd9d7, 0x51df54);
        g[edx] = f.read(0xbd9dc, g[eax] + 8);
        g[eax] = f.read(0xbd9df, g[esp] + 16);
        g[eax] = flags.plus(g[eax], g[edx], 4);
        g[edx] = f.read(0xbd9e5, g[ecx] + 32);
        flags.minus(g[edx], g[eax], 4);
        g[edi] = pop(0xbd9ea);
        if (!flags.zf && flags.sf == flags.of) g[eax] = g[edx];
        f.store(0xbd9ee, g[ecx] + 32, g[eax]);
        return leave(0xbd9f1, 8, esi);
    }
    void unlink() {
        f.push(0xbd9fc, g[ebx]);
        g[ebx] = f.read(0xbd9fd, schedule);
        g[eax] = g[ebx] + 8;
        f.push(0xbda06, g[ebp]);
        flags.minus(f.read(0xbda07, g[eax]), g[esi], 4);
        while (!flags.zf) {
            g[eax] = object_offset(f.read(0xbda10, g[eax]));
            g[eax] = f.body(0xbda1a, g[edx], g[eax]);
            g[ebp] = f.read(0xbda1e, g[eax] + 28);
            g[eax] = flags.plus(g[eax], 28, 4);
            flags.minus(g[ebp], g[esi], 4);
        }
        g[edx] = f.read(0xbda28, g[ecx] + 28);
        f.store(0xbda2b, g[eax], g[edx]);
        f.store(0xbda2d, g[ecx] + 28, none);
        const Word address = g[ecx] + 4;
        f.store(0xbda34, address, flags.logic(f.read(0xbda34, address) & ~0x4000u, 4));
        if (flags.logic(f.read(0xbda3b, g[edi] + 2, 1) & 1, 1))
            schedule_count(0xbda41, g[ebx], true);
        g[ebp] = pop(0xbda45);
        g[ebx] = pop(0xbda46);
    }
    Word deletion() {
        f.push(0xbd980, g[esi]);
        g[esi] = g[eax];
        g[eax] = f.read(0xbd983, headers);
        g[edx] = f.read(0xbd988, g[eax] + 68);
        g[eax] = flags.logic(g[esi] & 0xffff, 4);
        g[ecx] = g[eax]*3;
        s.set(eax, f.read(0xbd995, g[esp] + 8, 1), 1);
        f.push(0xbd999, g[edi]);
        g[edi] = g[edx] + g[ecx]*4;
        g[ecx] = f.read(0xbd99d, g[edi] + 8);
        flags.logic(g[eax], 1);
        g[eax] = f.read(0xbd9a2, g[ecx] + 4);
        if (!flags.zf) return postpone();
        g[eax] = flags.right(g[eax], 14, 4, false);
        if (flags.logic(g[eax] & 1, 1)) {
            f.reached(1);
            unlink();
        }
        return leave(0xbda47, 8, edi, esi);
    }

    Word release_actor() {
        f.push(0xb1c90, g[ebx]);
        g[ebx] = g[eax];
        g[eax] = flags.logic(g[eax] & 0xffff, 4);
        f.push(0xb1c98, g[esi]);
        g[esi] = g[eax]*3;
        g[eax] = f.read(0xb1c9c, headers);
        g[ecx] = f.read(0xb1ca1, g[eax] + 68);
        g[esi] = flags.shift(g[esi], 2, 4);
        g[edx] = f.read(0xb1ca7, g[ecx] + g[esi] + 8);
        g[eax] = f.read(0xb1cab, g[edx] + 0xd4);
        if (flags.minus(g[eax], none, 4)) {
            call(0xb1cb6, 0xb7f00);
            g[eax] = f.read(0xb1cbb, headers);
            g[ecx] = f.read(0xb1cc0, g[eax] + 68);
            g[esi] = f.read(0xb1cc3, g[ecx] + g[esi] + 8);
            call(0xb1cc7, 0x10df30);
            f.store(0xb1ccc, g[esi] + 0xd4, none);
            f.store(0xb1cd6, g[esi] + 0xd8, 0, 1);
        }
        return leave(0xb1cdd, 0, esi, ebx);
    }
    Word clear_tracking() {
        f.object_table(0xc10c0);
        g[eax] = object_offset(g[edi]);
        g[eax] = f.body(0xc10d3, g[edx], g[eax]);
        if (!flags.minus(f.read(0xc10d7, g[eax] + 0xac, 2), none, 2)) return leave(0xc111c, 0);
        f.push(0xc10e1, g[esi]);
        g[esi] = f.read(0xc10e2, 0x4ecc20);
        f.store(0xc10e8, g[eax] + 0xac, none, 2);
        g[eax] = f.read(0xc10f1, g[esi] + 72);
        g[ecx] = flags.logic(0, 4);
        flags.logic(g[eax], 4);
        if (!flags.zf && flags.sf == flags.of) {
            g[edx] = f.read(0xc10fa, 0x4eaba0);
            g[eax] = flags.logic(0, 4);
            f.push(0xc1102, g[ebp]);
            do {
                const Word slot = g[edx] + g[eax]*4;
                if (!flags.minus(f.read(0xc1103, slot), g[edi], 4)) f.store(0xc1108, slot, none);
                g[ebp] = f.read(0xc110f, g[esi] + 72);
                g[ecx] = flags.increment(g[ecx], 4, false);
                g[eax] = signed_word(g[ecx]);
                flags.minus(g[eax], g[ebp], 4);
            } while (flags.sf != flags.of);
            g[ebp] = pop(0xc111a);
        }
        return leave(0xc111b, 0, esi);
    }
    Word clear_active() {
        if (!flags.minus(g[edx], none, 4)) return leave(0x10fde8, 0);
        g[ecx] = f.read(0x10fd95, headers);
        g[ecx] = f.read(0x10fd9b, g[ecx] + 68);
        g[eax] = object_offset(g[edx]);
        f.push(0x10fda8, g[esi]);
        g[esi] = f.body(0x10fda9, g[ecx], g[eax]);
        g[eax] = flags.logic(0, 4);
        g[eax] = f.read(0x10fdaf, g[esi] + 0xc0, 2);
        g[eax] = flags.right(g[eax], 9, 4, false);
        if (flags.logic(g[eax] & 1, 1)) {
            g[eax] = f.read(0x10fdbd, 0x51daf4);
            g[eax] = flags.plus(g[eax], 0x280, 4);
            g[ecx] = 32;
            // One span per run of non-matching entries. A store may
            // remap the table before the very next slot.
            while (g[ecx]) {
                const Fields slots(s.memory, g[eax], 4*g[ecx]);
                do {
                    const bool match = !flags.minus(f.field(0x10fdd0, slots, g[eax] - slots.base), g[edx], 4);
                    if (match) f.store(0x10fdd4, g[eax], none);
                    g[eax] = flags.plus(g[eax], 4, 4);
                    g[ecx] = flags.increment(g[ecx], 4, true);
                    if (match) break;
                } while (g[ecx]);
            }
            const Word address = g[esi] + 0xc1;
            f.store(0x10fde0, address, flags.logic(f.read(0x10fde0, address, 1) & 0xfd, 1), 1);
        }
        return leave(0x10fde7, 0, esi);
    }

    Word clear_reference() {
        static_assert(Entry == 0xff9f0 || Entry == 0xdeaa0);
        constexpr Word offset = Entry == 0xff9f0 ? 0x144 : 0x390;
        g[eax] = f.read(Entry, g[esp] + 4);
        f.object_table(Entry + 4);
        g[eax] = object_offset(g[eax]);
        g[eax] = f.body(Entry + 21, g[edx], g[eax]);
        const Word address = g[eax] + offset;
        g[ecx] = f.read(Entry + 25, address);
        if (!flags.minus(g[ecx], f.read(Entry + 31, g[esp] + 8), 4)) {
            if constexpr (Entry == 0xff9f0) {
                g[ecx] = flags.logic(none, 4);
                f.store(0xffa18, address, none);
                f.store(0xffa1e, address + 4, none, 2);
            } else f.store(0xdeac5, address, none);
        }
        return leave(entry(Entry).last, 8);
    }
    Word run() {
        if constexpr (Entry == 0x11e320) return crate();
        else if constexpr (Entry == 0xbd980) return deletion();
        else if constexpr (Entry == 0xb1c90) return release_actor();
        else if constexpr (Entry == 0xc10c0) return clear_tracking();
        else if constexpr (Entry == 0x10fd90) return clear_active();
        else return clear_reference();
    }
};
} // namespace halo2::native_update_common::actions
