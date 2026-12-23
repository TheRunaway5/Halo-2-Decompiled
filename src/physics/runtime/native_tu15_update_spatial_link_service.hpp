#pragma once
#include "physics/runtime/native_tu15_update_service.hpp"

namespace halo2::native_update_common::actions {

// The payload is copied into every matching partition. Preserve the
// source's forward or reverse order even when the payload overlaps a link.
template<Word Entry, class State, class Route>
struct SpatialLinkService : Service<Entry, State, Route> {
    using Base = Service<Entry, State, Route>;
    using Base::f; using Base::s; using Base::g; using Base::flags;
    using Base::call; using Base::pop; using Base::leave; using Base::object_offset;
    static constexpr Word objects = moves::object::globals::object_headers;
    struct Link { Word header, object, next; };
    struct Record { std::byte fields[88]; Word object; std::byte data[180]; };
    static_assert(sizeof(Link) == 12 && sizeof(Record) == 272);

    template<unsigned Width>
    void copy(Word pc) {
        while (g[ecx]) {
            const Word bits = f.read(pc, g[esi], Width);
            f.store(pc, g[edi], bits, Width);
            const Word delta = (s.other_flags & 1024) ? 0u - Width : Width;
            g[esi] += delta;
            g[edi] += delta;
            --g[ecx];
        }
    }

    Word payload() {
        g[eax] = f.read(0x29fff0, g[eax]);
        flags.minus(g[eax], none, 4);
        f.push(0x29fff5, g[esi]);
        g[esi] = g[ecx];
        if (flags.zf) return leave(0x2a003a, 8, esi);
        const Fields table(s.memory, g[edx] + 36, 36);
        g[ecx] = f.field(0x29fffa, table, 0);
        g[edx] = f.field(0x29fffd, table, 32);
        f.push(0x2a0000, g[edi]);
        do {
            g[eax] = flags.logic(g[eax] & 0xffff, 4);
            g[eax] = flags.product(g[eax], g[ecx]);
            g[edi] = f.read(0x2a0009, g[edx] + g[eax] + offsetof(Link, object));
            g[eax] = flags.plus(g[eax], g[edx], 4);
            if (!flags.minus(g[edi], g[esi], 4)) {
                const Fields args(s.memory, g[esp] + 12, 8);
                g[ecx] = f.field(0x2a0020, args, 0);
                g[esi] = f.field(0x2a0024, args, 4);
                g[edx] = g[ecx];
                g[ecx] = flags.right(g[ecx], 2, 4, false);
                g[edi] = g[eax] + sizeof(Link);
                copy<4>(0x2a0030);
                g[ecx] = flags.logic(g[edx] & 3, 4);
                copy<1>(0x2a0037);
                return leave(0x2a0039, 8, edi, esi);
            }
            g[eax] = f.read(0x2a0013, g[eax] + offsetof(Link, next));
            flags.minus(g[eax], none, 4);
        } while (!flags.zf);
        return leave(0x2a001b, 8, edi, esi);
    }

    Word visit() {
        f.push(0x1d30a0, g[ebp]);
        g[ebp] = f.read(0x1d30a1, g[esp] + 12);
        f.push(0x1d30a5, g[esi]);
        g[esi] = g[eax];
        while (flags.minus(g[esi], none, 4)) {
            g[eax] = f.read(0x1d30b0, g[edi] + 8);
            g[ecx] = f.read(0x1d30b3, g[eax] + 68);
            g[edx] = f.read(0x1d30b6, g[edi] + 4);
            g[esi] = flags.logic(g[esi] & 0xffff, 4);
            g[esi] = flags.product(g[esi], f.read(0x1d30bf, g[eax] + 36));
            g[eax] = signed_word(f.read(0x1d30c3, g[ecx] + g[esi] + 4, 2));
            g[esi] = flags.plus(g[esi], g[ecx], 4);
            g[ecx] = f.read(0x1d30ca, g[edi]);
            f.push(0x1d30cc, g[ebx]);
            g[eax] = g[ecx] + g[eax]*4;
            g[ecx] = f.read(0x1d30d0, g[esp] + 16);
            f.push(0x1d30d4, g[ebp]);
            call(0x1d30d5, 0x29fff0);
            g[esi] = f.read(0x1d30da, g[esi] + 8);
        }
        return leave(0x1d30e2, 8, esi, ebp);
    }

    Word refresh() {
        f.object_table(0xbaba0);
        g[eax] = object_offset(g[esi]);
        s.set(ecx, f.read(0xbabb3, g[edx] + g[eax]*4 + 2, 1), 1);
        g[eax] = g[edx] + g[eax]*4;
        g[esp] = flags.minus(g[esp], 20, 4);
        flags.logic(g[ecx] & 0x40, 1);
        f.push(0xbabc0, g[ebp]);
        g[ebp] = f.read(0xbabc1, g[eax] + 8);
        if (!flags.zf) {
            g[eax] = f.read(0xbabc6, g[ebp] + 4);
            g[eax] = flags.right(g[eax], 9, 4, false);
            if (flags.logic(g[eax] & 1, 1)) {
                f.push(0xbabd0, g[ebx]);
                f.push(0xbabd1, g[edi]);
                g[edi] = g[esp] + 12;
                g[edx] = g[esi];
                call(0xbabd8, 0xba910);
                g[eax] = f.read(0xbabdd, g[ebp] + 0x60);
                f.push(0xbabe0, 20);
                g[ebx] = g[edi];
                f.push(0xbabe4, g[esi]);
                g[edi] = 0x4eabb0;
                call(0xbabea, 0x1d30a0);
                g[edi] = pop(0xbabef);
                g[ebx] = pop(0xbabf0);
            }
        }
        const Fields saved(s.memory, g[esp], 28);
        g[ebp] = f.pop(0xbabf1, saved);
        return f.finish(0xbabf5, 20, 0, saved);
    }

    bool other_record() {
        f.object_table(0xc52df);
        g[eax] = object_offset(g[edi]);
        g[eax] = f.body(0xc52f2, g[edx], g[eax]);
        f.store(0xc52f6, g[esp] + 24, g[eax]);
        s.set(ebx, flags.logic(0, 1), 1);
        g[eax] = flags.logic(none, 4);
        for (;;) {
            g[edx] = g[eax] + 1;
            g[ecx] = g[esi];
            call(0xc5305, 0x16ea60);
            if (!flags.minus(g[eax], none, 4)) break;
            const Fields array(s.memory, g[esi] + 36, 36);
            g[ecx] = f.field(0xc530f, array, 0);
            g[edx] = f.field(0xc5312, array, 32);
            g[ecx] = flags.product(g[ecx], g[eax]);
            g[ecx] = flags.plus(g[ecx], g[edx], 4);
            g[edx] = signed_word(f.read(0xc531a, g[ecx], 2));
            g[edx] = flags.shift(g[edx], 16, 4);
            g[edx] = flags.logic(g[edx] | g[eax], 4);
            if (flags.minus(g[edx], g[ebp], 4) &&
                !flags.minus(f.read(0xc5326, g[ecx] + offsetof(Record, object)), g[edi], 4)) {
                s.set(ebx, 1, 1);
                break;
            }
        }
        flags.logic(g[ebx], 1);
        g[eax] = f.read(0xc532f, g[esp] + 24);
        g[ecx] = f.read(0xc5333, g[eax] + 4);
        const bool found = !flags.zf;
        g[ecx] = flags.logic(found ? g[ecx] | 0x40 : g[ecx] & ~0x40u, 4);
        f.store(found ? 0xc533b : 0xc5351, g[eax] + 4, g[ecx]);
        return found;
    }

    Word erase() {
        f.push(0xc5290, g[ebx]);
        f.push(0xc5291, g[ebp]);
        g[ebp] = f.read(0xc5292, g[esp] + 12);
        g[eax] = flags.product(flags.logic(g[ebp] & 0xffff, 4), sizeof(Record));
        f.push(0xc52a3, g[esi]);
        g[esi] = f.read(0xc52a4, 0x4ecbdc);
        g[ecx] = f.read(0xc52aa, g[esi] + 68);
        g[ebx] = g[eax] + g[ecx];
        s.set(eax, f.read(0xc52b0, g[ebx] + 2, 1), 1);
        flags.logic(g[eax] & 8, 1);
        f.push(0xc52b5, g[edi]);
        if (!flags.zf && flags.logic(g[eax] & 2, 1)) {
            g[edx] = g[ebx] + 16;
            f.push(0xc52bf, g[edx]);
            f.push(0xc52c0, g[ebp]);
            g[edi] = 0x4ecbe0;
            call(0xc52c6, 0x1d30f0);
            const Word address = g[ebx] + 2;
            f.store(0xc52cb, address, flags.logic(f.read(0xc52cb, address, 1) & 0xf7, 1), 1);
        }
        g[edi] = f.read(0xc52cf, g[ebx] + offsetof(Record, object));
        bool found = false;
        if (flags.minus(g[edi], none, 4)) {
            s.set(eax, f.read(0xc52d7, g[esp] + 24, 1), 1);
            if (flags.logic(g[eax], 1)) found = other_record();
        }
        g[eax] = g[ebp];
        g[edx] = g[esi];
        call(found ? 0xc5342 : 0xc5358, 0x16e8a0);
        return leave(found ? 0xc5347 : 0xc535d, 8, edi, esi, ebp, ebx);
    }

    bool occupied() {
        do {
            const Word bit = flags.logic(g[edx] & 31, 4);
            g[ebx] = flags.shift(1, bit, 4);
            g[ecx] = flags.right(g[edx], 5, 4, true);
            const Fields word(s.memory, g[eax] + g[ecx]*4, 4);
            const Word bits = f.field(0x10e566, word, 0);
            if (!word.bytes.empty() && !f.trace) {
                // Ordinary bitmap storage is stable through this test.
                // Limit the skip to this word and the live slot count.
                const Word limit = std::min(31u - bit, g[esi] - g[edx] - 1);
                const Word skip = std::min(Word(std::countr_zero(bits >> bit)), limit);
                g[edx] += skip;
                g[ebx] <<= skip;
            }
            if (flags.logic(bits & g[ebx], 4)) return true;
            g[edx] = flags.increment(g[edx], 4, false);
            flags.minus(g[edx], g[esi], 4);
        } while (flags.sf != flags.of);
        return false;
    }

    void dependent() {
        g[eax] = f.read(0x10e57c, g[edi] + 36);
        g[esi] = f.read(0x10e57f, g[edi] + 68);
        g[eax] = flags.product(g[eax], g[edx]);
        g[eax] = flags.plus(g[eax], g[esi], 4);
        g[esi] = signed_word(f.read(0x10e587, g[eax], 2));
        g[esi] = flags.shift(g[esi], 16, 4);
        g[esi] = flags.logic(g[esi] | g[edx], 4);
        g[ecx] = flags.logic(g[esi] & 0xffff, 4);
        g[ebp] = g[edx];
        g[edx] = g[ecx]*3;
        g[ecx] = f.read(0x10e59c, objects);
        g[ecx] = f.read(0x10e5a2, g[ecx] + 68);
        g[edx] = f.body(0x10e5a5, g[ecx], g[edx]);
        s.set(ecx, f.read(0x10e5a9, g[eax] + 2, 1), 1);
        if (!flags.logic(g[ecx] & 1, 1) || flags.logic(g[ecx] & 16, 1)) return;
        s.set(ecx, f.read(0x10e5b6, g[edx] + 0xc0, 2), 2);
        s.set(ebx, flags.right(g[ecx], 1, 1, false), 1);
        if (!flags.logic(g[ebx] & 1, 1)) {
            s.set(ecx, flags.right(g[ecx], 2, 1, false), 1);
            if (!flags.logic(g[ecx] & 1, 1)) return;
        }
        g[ecx] = f.read(0x10e5d2, g[esp] + 20);
        if (flags.minus(f.read(0x10e5d6, g[edx] + 0xb8), g[ecx], 4)) return;
        s.set(ecx, f.read(0x10e5e2, g[eax] + 3, 1), 1);
        g[edx] = flags.shift(1, g[ecx] & 255, 4);
        const bool detach = flags.logic(g[edx] & 0x1c, 1);
        if (!detach) {
            if (!flags.logic(g[edx] & 1, 1)) return;
            call(0x10e60e, 0xe7160);
        }
        f.push(detach ? 0x10e5f1 : 0x10e613, g[esi]);
        s.set(edx, flags.logic(0, 1), 1);
        call(detach ? 0x10e5f4 : 0x10e616, 0xbbbc0);
        g[eax] = g[esi];
        call(detach ? 0x10e5fb : 0x10e61d, 0xb9390);
    }
    Word remove_tracked() {
        const Word state = g[edx] + 0xc0;
        f.store(0x10e51e, state, flags.logic(f.read(0x10e51e, state, 1) & 0xf7, 1), 1);
        const Word count = g[eax] + 0x1d80;
        g[edx] = f.read(0x10e525, count);
        g[edx] = f.read(0x10e52b, g[eax] + 0x1cfc + g[edx]*4);
        f.store(0x10e532, g[eax] + 0x1d00 + g[ecx]*4, g[edx]);
        f.store(0x10e539, count, flags.increment(f.read(0x10e539, count), 4, true));
        g[edi] = g[ebx];
        g[ebp] = flags.logic(none, 4);
        for (;;) {
            g[edx] = g[ebp] + 1;
            flags.logic(g[edx], 4);
            if (flags.sf != flags.of) break;
            g[esi] = f.read(0x10e54b, g[edi] + 56);
            flags.minus(g[edx], g[esi], 4);
            if (flags.sf == flags.of) break;
            g[eax] = f.read(0x10e552, g[edi] + 72);
            if (!occupied()) return leave(0x10e570, 4, ebp, esi, edi, ebx);
            if (!flags.minus(g[edx], none, 4)) break;
            dependent();
        }
        return leave(0x10e517, 4, ebp, esi, edi, ebx);
    }
    Word dependencies() {
        f.push(0x10e4b0, g[ebx]);
        g[ebx] = f.read(0x10e4b1, objects);
        g[ecx] = f.read(0x10e4b7, g[ebx] + 68);
        f.push(0x10e4ba, g[edi]);
        g[edi] = f.read(0x10e4bb, g[esp] + 12);
        g[eax] = object_offset(g[edi]);
        g[edx] = f.body(0x10e4c9, g[ecx], g[eax]);
        g[eax] = f.read(0x10e4cd, g[edx]);
        g[ecx] = f.read(0x10e4cf, 0x4f0414);
        g[eax] = this->tag_offset(g[eax]);
        g[eax] = this->tag(0x10e4dd, g[ecx], g[eax]);
        s.set(ecx, flags.right(f.read(0x10e4e1, g[eax] + 2, 1), 6, 1, false), 1);
        if (!flags.logic(g[ecx] & 1, 1)) return leave(0x10e519, 4, edi, ebx);
        g[eax] = f.read(0x10e4ec, 0x51daf0);
        f.push(0x10e4f1, g[esi]);
        g[esi] = f.read(0x10e4f2, g[eax] + 0x1d80);
        g[ecx] = flags.logic(0, 4);
        flags.logic(g[esi], 4);
        if (flags.zf || flags.sf != flags.of) return leave(0x10e518, 4, esi, edi, ebx);
        g[esi] = g[eax] + 0x1d00;
        f.push(0x10e504, g[ebp]);
        do {
            if (!flags.minus(f.read(0x10e505, g[esi]), g[edi], 4)) return remove_tracked();
            g[ebp] = f.read(0x10e509, g[eax] + 0x1d80);
            g[ecx] = flags.increment(g[ecx], 4, false);
            g[esi] = flags.plus(g[esi], 4, 4);
            flags.minus(g[ecx], g[ebp], 4);
        } while (flags.sf != flags.of);
        return leave(0x10e517, 4, ebp, esi, edi, ebx);
    }

    Word run() {
        if constexpr (Entry == 0x29fff0) return payload();
        else if constexpr (Entry == 0x1d30a0) return visit();
        else if constexpr (Entry == 0xbaba0) return refresh();
        else if constexpr (Entry == 0xc5290) return erase();
        else { static_assert(Entry == 0x10e4b0); return dependencies(); }
    }
};
} // namespace halo2::native_update_common::actions
