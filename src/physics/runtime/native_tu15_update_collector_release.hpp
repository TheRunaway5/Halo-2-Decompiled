#pragma once
#include "physics/runtime/native_tu15_update_shape_base.hpp"

namespace halo2::native_update_common::actions {

// 31FAA0 is the common collector base destructor. Detach listeners in
// reverse order. A callback can replace either array, so each subsequent
// access observes the live descriptor and its sign-bit ownership flag.
template<Word Entry, class State, class Route>
struct CollectorRelease : ShapeCalls<Entry, State, Route> {
    using Base = ShapeCalls<Entry, State, Route>;
    using Base::f; using Base::s; using Base::g; using Base::flags;
    using Base::call; using Base::indirect;
    struct Array { Word elements, count, capacity; };
    static_assert(sizeof(Array) == 12);
    static constexpr Word listeners = 0x48, entries = 0x3c;
    static constexpr Word allocator = 0x48c938, free_method = 20;

    void detach() {
        while (!flags.sf) {
            g[eax] = f.read(0x31fad6, g[esi] + listeners);
            g[ecx] = f.read(0x31fad9, g[eax] + 4*g[edi]);
            if (flags.logic(g[ecx], 4)) {
                g[edx] = f.read(0x31fae0, g[ecx]);
                f.push(0x31fae2, g[esi]);
                indirect(0x31fae3, 0x31fae5, g[edx]);
            }
            g[edi] = flags.increment(g[edi], 4, true);
        }
    }

    void release(bool first) {
        const Word offset = first ? listeners : entries;
        g[eax] = f.read(first ? 0x31fae8 : 0x31fb0e, g[esi] + offset + offsetof(Array, capacity));
        flags.logic(g[eax], 4);
        f.store(first ? 0x31faed : 0x31fb13, g[esp] + 20, first ? 1 : 0, 1);
        if (flags.sf) return;
        f.reached(first ? 0 : 1);
        g[edx] = f.read(first ? 0x31faf4 : 0x31fb1a, g[esi] + offset);
        g[ecx] = f.read(first ? 0x31faf7 : 0x31fb1d, allocator);
        g[edi] = f.read(first ? 0x31fafd : 0x31fb23, g[ecx]);
        g[eax] = flags.logic(g[eax] & 0x7fffffff, 4);
        f.push(first ? 0x31fb04 : 0x31fb2a, 18);
        g[eax] = flags.shift(g[eax], 2, 4);
        f.push(first ? 0x31fb09 : 0x31fb2f, g[eax]);
        f.push(first ? 0x31fb0a : 0x31fb30, g[edx]);
        indirect(first ? 0x31fb0b : 0x31fb31, first ? 0x31fb0e : 0x31fb34, g[edi] + free_method);
    }

    Word run() {
        f.push(0x31faa0, none);
        f.push(0x31faa2, 0x37fd0e);
        g[eax] = f.read(0x31faa7, s.fs_base);
        f.push(0x31faad, g[eax]);
        f.store(0x31faae, s.fs_base, g[esp]);
        f.push(0x31fab5, g[ecx]);
        f.push(0x31fab6, g[esi]);
        g[esi] = g[ecx];
        f.push(0x31fab9, g[edi]);
        f.store(0x31faba, g[esp] + 8, g[esi]);
        f.store(0x31fabe, g[esi], 0x41d854);
        g[eax] = f.read(0x31fac4, g[esi] + listeners + offsetof(Array, count));
        g[edi] = g[eax] - 1;
        flags.logic(g[edi], 4);
        f.store(0x31facc, g[esp] + 20, 2);
        detach();
        release(true);
        release(false);
        g[ecx] = g[esi];
        f.store(0x31fb36, g[esp] + 20, none);
        call(0x31fb3e, 0x315400);
        {
            const Fields saved(s.memory, g[esp], 16);
            g[ecx] = f.field(0x31fb43, saved, 12);
            g[edi] = f.pop(0x31fb47, saved);
            g[esi] = f.pop(0x31fb48, saved);
        }
        f.store(0x31fb49, s.fs_base, g[ecx]);
        return f.finish(0x31fb53, 16, 0, Fields(s.memory, g[esp] + 16, 4));
    }
};
} // namespace halo2::native_update_common::actions
