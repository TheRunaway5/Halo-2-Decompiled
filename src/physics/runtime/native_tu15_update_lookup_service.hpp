#pragma once
#include "physics/runtime/native_tu15_update_shape_base.hpp"

namespace halo2::native_update_common::actions {

template<Word Entry, class State, class Route>
struct LookupService : ShapeCalls<Entry, State, Route> {
    using Base = ShapeCalls<Entry, State, Route>;
    using Base::f; using Base::s; using Base::g; using Base::flags;
    using Base::call; using Base::pop; using Base::leave;
    struct Residency { std::byte slot[20]; Word last_used; };
    struct Pending { Word marker, item; };
    static_assert(sizeof(Residency) == 24 && sizeof(Pending) == 8);

    Word answer(Word pc, Word value) {
        const Fields saved(s.memory, g[esp], 12);
        g[esi] = f.pop(pc, saved);
        s.set(eax, value, 1);
        g[ebx] = f.pop(pc + 3, saved);
        f.pop(pc + 4, saved);
        return 0;
    }
    Word touch() {
        g[edx] = f.read(0x12f720, 0x4f2d28);
        f.push(0x12f726, g[ebx]);
        f.push(0x12f727, g[esi]);
        g[esi] = g[eax];
        s.set(eax, f.read(0x12f72a, g[edx] + 0x29, 1), 1);
        s.set(ebx, flags.logic(0, 1), 1);
        if (!flags.logic(g[eax], 1)) return answer(0x12f7b2, g[ebx]);
        g[eax] = f.read(0x12f733, g[esi] + 40);
        if (flags.minus(g[eax], none, 4)) {
            g[edx] = f.read(0x12f73b, 0x4f2d24);
            g[edx] = f.read(0x12f741, g[edx] + 68);
            g[eax] = flags.logic(g[eax] & 0xffff, 4);
            g[ecx] = g[edx] + g[eax]*40;
            g[edx] = f.read(0x12f74f, 0x4f2d34);
            g[esi] = f.read(0x12f755, g[edx] + 100);
            g[esi] = f.read(0x12f758, g[esi] + 68);
            g[edx] = f.read(0x12f75b, g[edx] + 56);
            g[eax] *= 3;
            f.store(0x12f761, g[esi] + g[eax]*8 + offsetof(Residency, last_used), g[edx]);
            s.set(eax, f.read(0x12f765, g[ecx] + 3, 1), 1);
            if (flags.logic(g[eax], 1)) return answer(0x12f76c, 1);
        } else if (!flags.logic(f.read(0x12f771, g[esi] + 15, 1) & 4, 1)) {
            call(0x12f777, 0x16e6a0);
            if (flags.minus(g[eax], none, 4)) {
                g[ecx] = f.read(0x12f781, g[edx] + 68);
                g[eax] = flags.logic(g[eax] & 0xffff, 4);
                f.store(0x12f789, g[ecx] + g[eax]*sizeof(Pending) + offsetof(Pending, item), g[esi]);
                const Word state = g[esi] + 15;
                f.store(0x12f78d, state, flags.logic(f.read(0x12f78d, state, 1) | 4, 1), 1);
                return answer(0x12f791, g[ebx]);
            }
            call(0x12f796, 0x33b590);
            flags.minus(g[eax], f.read(0x12f79b, 0x56e1f4), 4);
            if (!flags.cf && !flags.zf) {
                call(0x12f7a3, 0x33b590);
                g[eax] = flags.plus(g[eax], 30000, 4);
                f.store(0x12f7ad, 0x56e1f4, g[eax]);
            }
        }
        return answer(0x12f7b2, g[ebx]);
    }

    Word indexed() {
        g[edx] = f.read(0x1715d0, 0x4f0414);
        g[ecx] = flags.product(g[ecx], 88);
        g[eax] = this->tag_offset(g[eax]);
        g[edx] = this->tag(0x1715e1, g[edx], g[eax]);
        g[eax] = f.read(0x1715e5, g[edx] + 0x144);
        g[eax] = signed_word(f.read(0x1715eb, g[eax] + g[ecx] + 52, 2));
        g[ecx] = f.read(0x1715f0, g[edx] + 0x13c);
        g[eax] = flags.plus(flags.product(g[eax], 200), g[ecx], 4);
        f.push(0x1715fe, g[esi]);
        g[esi] = g[eax] + 40;
        call(0x171602, 0x1307c0);
        return leave(0x171607, 0, esi);
    }
    Word selected() {
        // Same resource request, with a different selection array per entry.
        static_assert(Entry == 0x171750 || Entry == 0x1716f0);
        g[ecx] = f.read(Entry, 0x4ecc14);
        flags.logic(g[ecx], 4);
        s.set(eax, 1, 1);
        if (flags.zf) return leave(Entry + 0x53, 0);
        f.push(Entry + 0xc, g[esi]);
        g[esi] = f.read(Entry + 0xd, g[ecx] + 0x80);
        flags.logic(g[esi], 4);
        if (flags.zf || flags.sf != flags.of) return leave(Entry + 0x52, 0, esi);
        g[esi] = f.read(Entry + 0x17, 0x4ecc18);
        if (!flags.logic(g[esi], 4)) return leave(Entry + 0x52, 0, esi);
        g[ecx] = f.read(Entry + 0x21, g[ecx] + 0x84);
        f.push(Entry + 0x27, g[edi]);
        if (flags.minus(f.read(Entry + 0x28, g[ecx] + 28), none, 4)) {
            g[edi] = f.read(Entry + 0x2e, g[ecx] + 4);
            if (!flags.minus(g[edi], f.read(Entry + 0x31, g[esi] + 8), 4)) {
                g[eax] = g[edx]*3;
                g[edx] = f.read(Entry + 0x39, g[ecx] + (Entry == 0x171750 ? 84 : 100));
                g[eax] = f.read(Entry + 0x3c, g[edx] + g[eax]*4 + 2, 2);
                g[edx] = f.read(Entry + 0x41, g[ecx] + 68);
                g[eax] = flags.plus(flags.product(g[eax], 56), g[edx], 4);
                g[esi] = g[eax] + 12;
                call(Entry + 0x4c, 0x1307c0);
            }
        }
        return leave(Entry + 0x51, 0, edi, esi);
    }

    template<class Branch>
    Word collection(Branch branch) {
        g[eax] = f.read(0x185020, g[ecx]);
        f.push(0x185022, g[ebx]);
        s.set(ebx, flags.logic(0, 1), 1);
        this->indirect(0x185025, 0x185028, g[eax] + 20);
        g[eax] = flags.increment(g[eax], 4, true);
        flags.minus(g[eax], 23, 4);
        if (flags.cf || flags.zf) {
            g[ecx] = f.read(0x18502e, 0x18504c + g[eax], 1);
            switch (branch(f.read(0x185035, 0x185044 + g[ecx]*4), s.image)) {
            case 0x18503c: s.set(ebx, 1, 1); break;
            case 0x18503e: break;
            default: throw std::runtime_error("Required original solver dispatch target unavailable");
            }
        }
        s.set(eax, g[ebx], 1);
        return leave(0x185040, 0, ebx);
    }
    Word run() {
        if constexpr (Entry == 0x12f720) return touch();
        else if constexpr (Entry == 0x1715d0) return indexed();
        else return selected();
    }
};
template<class State, class Reference, class Route, class Branch>
Word classify_collection(State &s, Reference reference, Route route, Branch branch) {
    return execute<0x185020>(s, reference, [&](moves::Frame<State> &frame) {
        return LookupService<0x185020, State, Route>{{{frame, route}}}.collection(branch);
    });
}
} // namespace halo2::native_update_common::actions
