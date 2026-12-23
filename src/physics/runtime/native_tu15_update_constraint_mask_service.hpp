#pragma once
#include "physics/runtime/native_tu15_update_service.hpp"

namespace halo2::native_update_common::actions {

// Expand the selected model regions across enabled body constraints until
// an entire pass adds no region. Callers can replace tags between passes.
template<Word Entry, class State, class Route>
struct ConstraintMaskService : Service<Entry, State, Route> {
    static_assert(Entry == 0xddd60);
    using Base = Service<Entry, State, Route>;
    using Base::f; using Base::s; using Base::g; using Base::flags; using Base::call;
    using Base::leave; using Base::pop; using Base::tag; using Base::tag_offset;
    struct BodySet { std::int8_t index[64]; Word count; };
    static_assert(sizeof(BodySet) == 68);
    static constexpr Word tags = 0x4f0414, frame_size = 0x447c;
    static constexpr Word changed = 19, left = 20, right = 24, mask = 28, iterator = 32;
    static constexpr Word model = 40, a = 44, stride = 48, b = 52, definition = 56, physics = 60;
    static constexpr Word missing = 64, sets = 72, fallback = 0x4448;
    static Word widen(Word value) { return Word(std::int8_t(value)); }
    Word read(Word pc, Word offset, Word size = 4) { return f.read(pc, g[esp] + offset, size); }
    void write(Word pc, Word offset, Word value, Word size = 4) { f.store(pc, g[esp] + offset, value, size); }
    bool less() const { return flags.sf != flags.of; }
    void find_regions() {
        g[ecx] = read(0xddf4a, physics);
        g[ecx] = f.read(0xddf4e, g[ecx] + 60);
        g[esi] = f.read(0xddf51, tags);
        g[eax] *= 9; g[edx] *= 9;
        g[eax] = flags.plus(flags.shift(g[eax], 4, 4), g[ecx], 4);
        g[edx] = flags.plus(flags.shift(g[edx], 4, 4), g[ecx], 4);
        g[ecx] = read(0xddf67, definition);
        g[ecx] = tag_offset(f.read(0xddf6b, g[ecx] + 56));
        g[esi] = tag(0xddf77, g[esi], g[ecx]);
        g[ecx] = f.read(0xddf7b, g[esi] + 112);
        g[ebx] = flags.logic(none, 4); g[edi] = flags.logic(0, 4);
        flags.logic(g[ecx], 4);
        write(0xddf85, missing, g[ebx]);
        if (!flags.zf && !flags.sf) {
            g[ebp] = f.read(0xddf8b, g[esi] + 116);
            s.set(eax, f.read(0xddf8e, g[eax] + 2, 2), 2);
            g[ebp] = flags.plus(g[ebp], 5, 4);
            do {
                s.set(ebx, widen(f.read(0xddf95, g[ebp], 1)), 2);
                if (!flags.minus(g[ebx] & 0xffff, g[eax] & 0xffff, 2)) {
                    g[ebx] = g[edi];
                    break;
                }
                g[edi] = flags.increment(g[edi], 4, false);
                g[ebp] = flags.plus(g[ebp], 16, 4);
                flags.minus(g[edi], g[ecx], 4);
                if (!less()) { g[ebx] = read(0xddfa7, missing); break; }
            } while (true);
        }
        g[edi] = f.read(0xddfaf, g[esi] + 112);
        g[ecx] = flags.logic(none, 4); g[eax] = flags.logic(0, 4);
        flags.logic(g[edi], 4);
        if (!flags.zf && !flags.sf) {
            g[esi] = f.read(0xddfbb, g[esi] + 116);
            s.set(edx, f.read(0xddfbe, g[edx] + 2, 2), 2);
            g[esi] = flags.plus(g[esi], 5, 4);
            do {
                s.set(ebp, widen(f.read(0xddfc5, g[esi], 1)), 2);
                if (!flags.minus(g[ebp] & 0xffff, g[edx] & 0xffff, 2)) { g[ecx] = g[eax]; break; }
                g[eax] = flags.increment(g[eax], 4, false);
                g[esi] = flags.plus(g[esi], 16, 4);
                flags.minus(g[eax], g[edi], 4);
            } while (less());
        }
    }
    bool connect() {
        find_regions();
        if (!flags.minus(g[ebx], none, 4) || !flags.minus(g[ecx], none, 4)) {
            g[ebx] = read(0xde033, mask);
            return false;
        }
        g[edx] = flags.shift(1, g[ecx] & 255, 4);
        g[ecx] = g[ebx];
        g[ebx] = read(0xddfed, mask);
        g[eax] = flags.shift(1, g[ecx] & 255, 4);
        g[ecx] = (g[eax] & g[ebx]) != 0;
        g[esi] = (g[edx] & g[ebx]) != 0;
        g[ecx] = flags.logic(g[ecx] ^ g[esi], 4);
        if (flags.zf) return false;
        {
            const Fields indices(s.memory, g[esp] + left, 8);
            g[esi] = f.field(0xde010, indices, 4);
            g[ebp] = f.field(0xde014, indices, 0);
        }
        g[edi] = read(0xde018, a);
        g[eax] = flags.logic(g[eax] | g[edx], 4);
        g[edx] = read(0xde01e, b);
        g[ebx] = flags.logic(g[ebx] | g[eax], 4);
        write(0xde024, mask, g[ebx]);
        write(0xde028, changed, 1, 1);
        return true;
    }
    void pair() {
        if (!flags.minus(g[edi], none, 4)) s.set(eax, read(0xddf07, fallback + g[ebp], 1), 1);
        else {
            g[edx] = flags.plus(flags.product(g[edi], sizeof(BodySet)), g[ebp], 4);
            s.set(eax, read(0xddf17, sets + g[edx], 1), 1);
        }
        flags.minus(g[ecx], none, 4);
        g[eax] = widen(g[eax]);
        if (flags.zf) s.set(ecx, read(0xddf23, fallback + g[esi], 1), 1);
        else {
            g[ecx] = flags.plus(flags.product(g[ecx], sizeof(BodySet)), g[esi], 4);
            s.set(ecx, read(0xddf31, sets + g[ecx], 1), 1);
        }
        flags.minus(g[eax], none, 4);
        g[edx] = widen(g[ecx]);
        if (!flags.zf && flags.minus(g[edx], none, 4)) {
            if (connect()) return;
            {
                const Fields indices(s.memory, g[esp] + left, 8);
                g[ebp] = f.field(0xde037, indices, 0);
                g[esi] = f.field(0xde03b, indices, 4);
            }
            g[edi] = read(0xde03f, a);
        }
        g[edx] = read(0xde043, b);
    }
    void visit_sets() {
        s.set(eax, f.read(0xdde86, g[esi] + 4, 2), 2);
        if (!flags.minus(g[eax], 0xffff, 2)) return;
        g[edx] = flags.logic(0, 4);
        s.set(edx, f.read(0xdde96, g[esi] + 6, 2), 2);
        flags.minus(g[edx], none, 2);
        write(0xdde9e, b, g[edx]);
        if (flags.zf) return;
        g[edi] = signed_word(g[eax]);
        g[ebp] = flags.logic(0, 4);
        write(0xddead, a, g[edi]);
        for (;;) {
            flags.minus(g[edi], none, 4);
            write(0xddeb4, left, g[ebp]);
            if (flags.zf) g[eax] = read(0xddeba, fallback + 64);
            else {
                g[eax] = flags.product(g[edi], sizeof(BodySet));
                g[eax] = read(0xddec8, sets + 64 + g[eax]);
            }
            flags.minus(g[ebp], g[eax], 4);
            if (!less()) break;
            g[esi] = flags.logic(0, 4);
            for (;;) {
                g[ecx] = signed_word(g[edx]);
                flags.minus(g[ecx], none, 4);
                write(0xddedf, right, g[esi]);
                if (flags.zf) g[eax] = read(0xddee5, fallback + 64);
                else {
                    g[eax] = flags.product(g[ecx], sizeof(BodySet));
                    g[eax] = read(0xddef3, sets + 64 + g[eax]);
                }
                flags.minus(g[esi], g[eax], 4);
                if (!less()) break;
                pair();
                g[esi] = flags.increment(g[esi], 4, false);
            }
            g[ebp] = flags.increment(g[ebp], 4, false);
        }
        g[ebp] = read(0xde053, 0x4490);
    }
    bool advance() {
        g[eax] = read(0xdde40, iterator);
        g[ecx] = g[esp] + stride; g[edx] = g[esp] + iterator + 4;
        call(0xdde4c, 0x1f3460);
        g[ecx] = signed_word(read(0xdde51, iterator + 6, 2));
        flags.minus(g[ecx], f.read(0xdde56, g[eax]), 4);
        if (!less()) return false;
        g[edx] = f.read(0xdde5e, g[eax] + 4);
        g[esi] = g[ecx];
        g[esi] = flags.product(g[esi], read(0xdde63, stride));
        g[esi] = flags.plus(g[esi], g[edx], 4);
        if (flags.zf) return false;
        f.push(0xdde70, g[ecx]);
        g[ecx] = signed_word(read(0xdde71, 40, 2));
        f.push(0xdde76, g[ecx]); g[eax] = g[ebp];
        call(0xdde79, 0xdda10);
        if (!flags.logic(g[eax], 1)) visit_sets();
        g[edi] = g[esp] + iterator;
        call(0xde05e, 0x1f3410);
        return true;
    }
    void expand() {
        f.push(0xdddda, g[esi]); f.push(0xddddb, 1); f.push(0xddddd, g[ebp]);
        g[esi] = g[esp] + 76;
        call(0xddde2, 0x184920);
        g[edx] = read(0xddde7, model);
        g[eax] = f.read(0xdddeb, g[edx] + 36);
        g[ecx] = f.read(0xdddee, tags);
        g[eax] = tag_offset(g[eax]);
        g[edx] = tag(0xdddfc, g[ecx], g[eax]);
        g[ebx] = flags.logic(g[ebx] | g[edi], 4);
        write(0xdde02, physics, g[edx]);
        write(0xdde06, mask, g[ebx]);
        do {
            g[eax] = read(0xdde10, model);
            g[ecx] = f.read(0xdde14, g[eax] + 36);
            g[edx] = f.read(0xdde17, tags);
            g[ecx] = tag_offset(g[ecx]);
            g[eax] = tag(0xdde26, g[edx], g[ecx]);
            g[edi] = g[esp] + iterator;
            write(0xdde2e, changed, 0, 1);
            write(0xdde33, iterator, g[eax]);
            call(0xdde37, 0x1f33c0);
            while (advance()) {}
            s.set(eax, read(0xde068, changed, 1), 1);
        } while (flags.logic(g[eax], 1));
        g[esi] = pop(0xde074);
    }
    Word run() {
        g[eax] = frame_size;
        call(0xddd65, 0x32a660);
        f.object_table(0xddd6a);
        f.push(0xddd73, g[ebx]); f.push(0xddd74, g[ebp]);
        g[ebp] = read(0xddd75, 0x4488);
        g[eax] = this->object_offset(g[ebp]);
        g[eax] = f.body(0xddd86, g[edx], g[eax]);
        g[ecx] = f.read(0xddd8a, g[eax]);
        g[edx] = f.read(0xddd8c, tags);
        g[ecx] = tag_offset(g[ecx]);
        g[eax] = tag(0xddd9b, g[edx], g[ecx]);
        g[ecx] = read(0xddd9f, 0x448c);
        f.push(0xddda6, g[edi]);
        g[edi] = flags.shift(1, g[ecx] & 255, 4);
        write(0xdddae, 52, g[eax]);
        g[eax] = f.read(0xdddb2, g[eax] + 56);
        flags.minus(g[eax], none, 4);
        g[ebx] = g[edi];
        if (!flags.zf) {
            g[eax] = tag_offset(g[eax]);
            g[eax] = tag(0xdddc8, g[edx], g[eax]);
            flags.minus(f.read(0xdddcc, g[eax] + 36), none, 4);
            write(0xdddd0, 36, g[eax]);
            if (!flags.zf) expand();
        }
        g[edi] = pop(0xde075); g[ebp] = pop(0xde076);
        g[eax] = g[ebx]; g[ebx] = pop(0xde079);
        g[esp] = flags.plus(g[esp], frame_size, 4);
        return leave(0xde080, 8);
    }
};
} // namespace halo2::native_update_common::actions
