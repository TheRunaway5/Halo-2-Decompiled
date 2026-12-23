#pragma once
#include "physics/runtime/native_tu15_update_shape_base.hpp"

namespace halo2::native_update_common::actions {

// Query instances and contact storage shared by the point queries.
template<Word Entry, class State, class Route>
struct CollectorService : ShapeCalls<Entry, State, Route> {
    using Base = ShapeCalls<Entry, State, Route>;
    using Base::f; using Base::s; using Base::g; using Base::flags; using Base::pop; using Base::leave;
    using Base::x; using Base::load_vector; using Base::store_vector; using Base::call; using Base::indirect;
    static constexpr Word local_storage = 0x80000000, methods = 0x41d8dc;
    struct Contact { float point[4], normal[4]; Word first, first_key, second, second_key; };
    static_assert(sizeof(Contact) == 48);

    Word initialize() {
        g[edx] = f.read(0x3153a0, g[esp] + 4);
        g[eax] = g[ecx];
        f.store(0x3153a6, g[eax] + 6, 1, 2);
        f.store(0x3153ac, g[eax], 0x41d840);
        g[ecx] = flags.logic(0, 4);
        flags.minus(g[edx], g[ecx], 4);
        f.store(0x3153b6, g[eax] + 8, 0);
        f.store(0x3153b9, g[eax] + 12, g[edx]);
        f.store(0x3153bc, g[eax] + 20, 0);
        f.store(0x3153bf, g[eax] + 24, 0);
        f.store(0x3153c2, g[eax] + 16, none);
        f.push(0x3153c9, g[esi]);
        g[esi] = f.read(0x3153ca, g[esp] + 12);
        f.store(0x3153ce, g[eax] + 36, g[esi]);
        f.store(0x3153d1, g[eax] + 28, 0);
        f.store(0x3153d4, g[eax] + 32, 0);
        for (Word i = 0; i < 4; ++i) f.store(0x3153d7 + 3*i, g[eax] + 40 + 4*i, 0);
        f.store(0x3153e3, g[eax] + 56, local_storage);
        f.store(0x3153ea, g[eax] + 44, g[eax]);
        g[esi] = pop(0x3153ed);
        if (!flags.zf) {
            f.reached(1);
            const auto references = f.read(0x3153f0, g[edx] + 6, 2);
            f.store(0x3153f0, g[edx] + 6, flags.increment(references, 2, false), 2);
        }
        return leave(0x3153f4, 8);
    }
    Word construct() {
        g[eax] = f.read(0x315ba0, g[esp] + 4);
        f.push(0x315ba4, g[esi]);
        f.push(0x315ba5, g[eax]);
        g[esi] = g[ecx];
        call(0x315ba8, 0x31c8b0);
        f.store(0x315bad, g[esi], methods);
        g[eax] = flags.logic(0, 4);
        f.store(0x315bb5, g[esi] + 0xc0, 0);
        f.store(0x315bbb, g[esi] + 0xc4, 0);
        f.store(0x315bc1, g[esi] + 0xc8, local_storage);
        g[eax] = g[esi];
        return leave(0x315bcd, 4, esi);
    }
    Word destroy() {
        f.push(0x315be0, none);
        f.push(0x315be2, 0x37f2c8);
        g[eax] = f.read(0x315be7, s.fs_base);
        f.push(0x315bed, g[eax]);
        f.store(0x315bee, s.fs_base, g[esp]);
        f.push(0x315bf5, g[ecx]);
        f.push(0x315bf6, g[esi]);
        g[esi] = g[ecx];
        f.store(0x315bf9, g[esp] + 4, g[esi]);
        f.store(0x315bfd, g[esi], methods);
        g[eax] = f.read(0x315c03, g[esi] + 0xc8);
        flags.logic(g[eax], 4);
        f.store(0x315c0b, g[esp] + 16, 0);
        if (!flags.sf) {
            f.reached(1);
            g[edx] = f.read(0x315c15, g[esi] + 0xc0);
            g[ecx] = f.read(0x315c1b, 0x48c938);
            f.push(0x315c21, g[edi]);
            g[edi] = f.read(0x315c22, g[ecx]);
            g[eax] = flags.logic(g[eax] & ~local_storage, 4);
            f.push(0x315c29, 18);
            g[eax] = flags.shift(g[eax], 2, 4);
            f.push(0x315c2e, g[eax]);
            f.push(0x315c2f, g[edx]);
            indirect(0x315c30, 0x315c33, g[edi] + 20);
            g[edi] = pop(0x315c33);
        }
        g[ecx] = g[esi];
        f.store(0x315c36, g[esp] + 16, none);
        call(0x315c3e, 0x31faa0);
        {
            const Fields saved(s.memory, g[esp], 12);
            g[ecx] = f.field(0x315c43, saved, 8);
            g[esi] = f.pop(0x315c47, saved);
        }
        f.store(0x315c48, s.fs_base, g[ecx]);
        return f.finish(0x315c52, 16, 0, Fields(s.memory, g[esp] + 16, 4));
    }
    Word identity() {
        f.push(0x31fcf0, g[esi]);
        g[esi] = g[ecx];
        call(0x31fcf3, 0x31fcd0);
        x[0] = _mm_setzero_ps();
        for (Word i = 0; i < 3; ++i) store_vector(0x31fcfb + i*4, g[esi] + 32 + i*16, x[0]);
        g[eax] = fp::u(1.f);
        for (Word i = 0; i < 3; ++i) f.store(0x31fd0c + i*3, g[esi] + 32 + i*20, g[eax]);
        store_vector(0x31fd15, g[esi] + 80, x[0]);
        g[eax] = g[esi];
        return leave(0x31fd1b, 0, esi);
    }
    Word append() {
        g[eax] = f.read(0x2e9050, g[ecx] + 24);
        f.push(0x2e9053, g[esi]);
        g[esi] = g[ecx] + 16;
        g[ecx] = f.read(0x2e9057, g[esi] + 4);
        g[eax] = flags.logic(g[eax] & ~local_storage, 4);
        if (!flags.minus(g[ecx], g[eax], 4)) {
            f.reached(1);
            f.push(0x2e9063, sizeof(Contact));
            f.push(0x2e9065, g[esi]);
            call(0x2e9066, 0x2e3250);
            g[esp] = flags.plus(g[esp], 8, 4);
        }
        {
            const Fields array(s.memory, g[esi], 8);
            g[ecx] = f.field(0x2e906e, array, 4);
            g[edx] = f.field(0x2e9071, array, 0);
        }
        g[eax] = flags.shift(g[ecx]*3, 4, 4);
        g[eax] = flags.plus(g[eax], g[edx], 4);
        g[ecx] = flags.increment(g[ecx], 4, false);
        f.store(0x2e907c, g[esi] + 4, g[ecx]);
        g[esi] = f.read(0x2e907f, g[esp] + 8);
        x[0] = load_vector(0x2e9083, g[esi]);
        store_vector(0x2e9086, g[eax], x[0]);
        x[0] = load_vector(0x2e9089, g[esi] + 16);
        store_vector(0x2e908d, g[eax] + offsetof(Contact, normal), x[0]);
        // Store the outermost body, but keep the key of the original leaf.
        g[ecx] = f.read(0x2e9091, g[esi] + 32);
        g[edx] = f.read(0x2e9094, g[ecx] + 12);
        while (flags.logic(g[edx], 4)) {
            g[ecx] = g[edx];
            g[edx] = f.read(0x2e90a2, g[ecx] + 12);
        }
        f.store(0x2e90a9, g[eax] + offsetof(Contact, first), g[ecx]);
        g[ecx] = f.read(0x2e90ac, g[esi] + 32);
        g[edx] = f.read(0x2e90af, g[ecx] + 4);
        f.store(0x2e90b2, g[eax] + offsetof(Contact, first_key), g[edx]);
        g[edx] = f.read(0x2e90b5, g[esi] + 36);
        g[ecx] = f.read(0x2e90b8, g[edx] + 12);
        while (flags.logic(g[ecx], 4)) {
            g[edx] = g[ecx];
            g[ecx] = f.read(0x2e90c2, g[edx] + 12);
        }
        f.store(0x2e90c9, g[eax] + offsetof(Contact, second), g[edx]);
        g[ecx] = f.read(0x2e90cc, g[esi] + 36);
        g[edx] = f.read(0x2e90cf, g[ecx] + 4);
        f.store(0x2e90d2, g[eax] + offsetof(Contact, second_key), g[edx]);
        return leave(0x2e90d5, 4, esi);
    }
    Word run() {
        if constexpr (Entry == 0x3153a0) return initialize();
        else if constexpr (Entry == 0x315ba0) return construct();
        else if constexpr (Entry == 0x315be0) return destroy();
        else if constexpr (Entry == 0x31fcf0) return identity();
        else { static_assert(Entry == 0x2e9050); return append(); }
    }
};
} // namespace halo2::native_update_common::actions
