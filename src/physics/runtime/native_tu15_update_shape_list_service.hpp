#pragma once
#include "physics/runtime/native_tu15_update_shape_base.hpp"

namespace halo2::native_update_common::actions {
template<Word Entry, class State, class Route>
struct ShapeListService : ShapeCalls<Entry, State, Route> {
    using Base = ShapeCalls<Entry, State, Route>;
    using Base::f; using Base::s; using Base::g; using Base::flags; using Base::x;
    using Base::call; using Base::pop; using Base::leave;
    struct Pair { Word shape, filter; };
    struct Array { Word data, count, allocation; };
    struct List { std::byte header[12]; Array children; Pair embedded[4]; };
    static_assert(offsetof(List, embedded) == 24 && sizeof(Pair) == 8);
    void retain(Word pc, Word shape) {
        const auto references = shape + 6;
        f.store(pc, references, flags.increment(f.read(pc, references, 2), 2, false), 2);
    }

    void copy() {
        g[edx] = f.read(0x306322, g[esp] + 12);
        f.push(0x306326, g[ebx]);
        g[ebx] = f.read(0x306327, g[esp] + 24);
        g[eax] = flags.minus(g[ebx], g[edx], 4);
        f.push(0x30632f, g[ebp]);
        f.store(0x306330, g[esp] + 24, g[eax]);
        do {
            g[eax] = f.read(0x306334, g[edx]);
            if (flags.logic(g[eax], 4)) {
                flags.logic(g[ebx], 4);
                g[ebp] = f.read(0x30633c, g[esi]);
                f.store(0x30633e, g[ebp] + 8*g[ecx], g[eax]);
                if (!flags.zf) {
                    g[eax] = f.read(0x306344, g[esp] + 24);
                    g[eax] = f.read(0x306348, g[eax] + g[edx]);
                } else g[eax] = flags.logic(0, 4);
                // Both source and destination arrays can alias the new
                // records. Resolve each pointer again after publication.
                g[ebp] = f.read(0x30634f, g[esi]);
                f.store(0x306351, g[ebp] + 8*g[ecx] + offsetof(Pair, filter), g[eax]);
                g[eax] = f.read(0x306355, g[edx]);
                retain(0x306357, g[eax]);
            }
            g[ecx] = flags.increment(g[ecx], 4, false);
            g[edx] = flags.plus(g[edx], 4, 4);
            flags.minus(g[ecx], g[edi], 4);
        } while (flags.sf != flags.of);
        const Fields saved(s.memory, g[esp], 8);
        g[ebp] = f.pop(0x306363, saved); g[ebx] = f.pop(0x306364, saved);
    }
    Word assign() {
        g[eax] = f.read(0x3062f0, g[ecx] + offsetof(List, children) + offsetof(Array, allocation));
        f.push(0x3062f3, g[esi]);
        g[esi] = g[ecx] + offsetof(List, children);
        f.push(0x3062f7, g[edi]);
        g[edi] = f.read(0x3062f8, g[esp] + 16);
        g[eax] = flags.logic(g[eax] & 0x7fffffff, 4);
        flags.minus(g[eax], g[edi], 4);
        if (flags.sf != flags.of) {
            g[eax] = flags.plus(g[eax], g[eax], 4);
            flags.minus(g[edi], g[eax], 4);
            if (flags.sf == flags.of) g[eax] = g[edi];
            f.push(0x30630d, sizeof(Pair)); f.push(0x30630f, g[eax]);
            f.push(0x306310, g[esi]);
            call(0x306311, 0x2e31e0);
            g[esp] = flags.plus(g[esp], 12, 4);
        }
        g[ecx] = flags.logic(0, 4);
        flags.logic(g[edi], 4);
        f.store(0x30631d, g[esi] + offsetof(Array, count), g[edi]);
        if (!flags.zf && flags.sf == flags.of) copy();
        return leave(0x306365, 12, edi, esi);
    }
    Word construct() {
        f.push(0x306370, none); f.push(0x306372, 0x37ef33);
        g[eax] = f.read(0x306377, s.fs_base);
        f.push(0x30637d, g[eax]);
        f.store(0x30637e, s.fs_base, g[esp]);
        f.push(0x306385, g[ecx]); f.push(0x306386, g[esi]);
        g[esi] = g[ecx];
        g[ecx] = 1;
        g[eax] = flags.logic(0, 4);
        f.store(0x306390, g[esp] + 4, g[esi]);
        f.store(0x306394, g[esi] + 6, g[ecx], 2);
        f.store(0x306398, g[esi] + 8, g[eax]);
        f.store(0x30639b, g[esi], 0x461de0);
        g[edx] = g[esi] + offsetof(List, embedded);
        f.store(0x3063a4, g[esp] + 16, g[eax]);
        f.store(0x3063a8, g[esi] + 12, g[edx]);
        f.store(0x3063ab, g[esi] + 16, g[eax]);
        f.store(0x3063ae, g[esi] + 20, 0x80000004);
        f.push(0x3063b5, g[eax]);
        g[eax] = f.read(0x3063b6, g[esp] + 32);
        f.store(0x3063ba, g[esp] + 20, g[ecx], 1);
        g[ecx] = f.read(0x3063be, g[esp] + 28);
        f.push(0x3063c2, g[eax]); f.push(0x3063c3, g[ecx]);
        g[ecx] = g[esi];
        call(0x3063c6, 0x3062f0);
        {
            const Fields saved(s.memory, g[esp], 12);
            g[ecx] = f.field(0x3063cb, saved, 8);
            g[eax] = g[esi];
            g[esi] = f.pop(0x3063d1, saved);
        }
        f.store(0x3063d2, s.fs_base, g[ecx]);
        return f.finish(0x3063dc, 16, 8, Fields(s.memory, g[esp] + 16, 4));
    }
    Word transformed() {
        f.push(0x2e88b0, g[ebp]);
        g[ebp] = g[esp];
        g[eax] = g[ecx];
        g[ecx] = f.read(0x2e88b5, g[ebp] + 8);
        f.store(0x2e88b8, g[eax] + 12, g[ecx]);
        f.store(0x2e88bb, g[eax] + 6, 1, 2);
        f.store(0x2e88c1, g[eax] + 8, 0);
        f.store(0x2e88c8, g[eax], 0x461488);
        x[0] = _mm_setzero_ps();
        for (Word i = 0; i < 3; ++i) this->store_vector(0x2e88d1 + 4*i, g[eax] + 16 + 16*i, x[0]);
        g[ecx] = fp::u(1.f);
        for (Word i = 0; i < 3; ++i) f.store(0x2e88e2 + 3*i, g[eax] + 16 + 20*i, g[ecx]);
        this->store_vector(0x2e88eb, g[eax] + 64, x[0]);
        g[ecx] = f.read(0x2e88ef, g[eax] + 12);
        g[esp] = flags.logic(g[esp] & ~15u, 4);
        retain(0x2e88f5, g[ecx]);
        g[esp] = g[ebp];
        return leave(0x2e88fb, 4, ebp);
    }

    Word query() {
        this->aligned_frame(44);
        g[edx] = f.read(0x1d8cd9, g[ebp] + 8);
        g[edx] = f.read(0x1d8cdc, g[edx] + 112);
        g[eax] = flags.shift(g[eax]*3, 5, 4);
        g[eax] += g[edx] + 64;
        g[edx] = f.read(0x1d8ce9, g[eax]);
        f.push(0x1d8ceb, g[ebx]);
        s.set(ebx, f.read(0x1d8cec, g[edx] + 64, 1), 1);
        if (!flags.logic(g[ebx], 1)) {
            for (Word i = 0; i < 3; ++i) {
                x[0] = f.scalar(i ? 0x1d8cfd + 11*(i - 1) : 0x1d8cf3, g[ecx] + 4*i);
                f.write_scalar(0x1d8cf7 + 11*i, g[esp] + 16 + 4*i, x[0]);
            }
            x[0] = _mm_setzero_ps();
            g[eax] = g[edx];
            f.write_scalar(0x1d8d18, g[esp] + 28, x[0]);
            g[ecx] = f.read(0x1d8d1e, g[eax] + 60);
            g[edx] = f.read(0x1d8d21, g[ecx]);
            g[eax] = g[esp] + 32;
            f.push(0x1d8d27, g[eax]);
            g[eax] = g[esp] + 20;
            f.push(0x1d8d2c, g[eax]);
            this->indirect(0x1d8d2d, 0x1d8d30, g[edx] + 88);
            for (Word i = 0; i < 3; ++i) {
                x[0] = f.scalar(i ? 0x1d8d3a + 11*(i - 1) : 0x1d8d30, g[esp] + 32 + 4*i);
                f.write_scalar(i ? 0x1d8d40 + 11*(i - 1) : 0x1d8d36, g[esi] + 4*i, x[0]);
            }
            g[ebx] = pop(0x1d8d50);
            g[esp] = g[ebp];
            return leave(0x1d8d53, 4, ebp);
        }
        g[ecx] = f.read(0x1d8d57, 0x474d04);
        g[edx] = f.read(0x1d8d5d, g[ecx]);
        f.store(0x1d8d5f, g[esi], g[edx]);
        g[eax] = f.read(0x1d8d61, g[ecx] + 4);
        f.store(0x1d8d64, g[esi] + 4, g[eax]);
        g[ecx] = f.read(0x1d8d67, g[ecx] + 8);
        f.store(0x1d8d6a, g[esi] + 8, g[ecx]);
        g[ebx] = pop(0x1d8d6d);
        g[esp] = g[ebp];
        return leave(0x1d8d70, 4, ebp);
    }
    Word run() {
        if constexpr (Entry == 0x3061f0) {
            g[eax] = f.read(0x3061f0, g[ecx] + 16);
            return leave(0x3061f3, 0);
        } else if constexpr (Entry == 0x3062f0) return assign();
        else if constexpr (Entry == 0x306370) return construct();
        else if constexpr (Entry == 0x2e88b0) return transformed();
        else { static_assert(Entry == 0x1d8cd0); return query(); }
    }
};
} // namespace halo2::native_update_common::actions
