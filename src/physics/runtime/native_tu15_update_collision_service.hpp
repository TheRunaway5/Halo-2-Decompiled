#pragma once
#include "physics/runtime/native_tu15_update_shape_base.hpp"

namespace halo2::native_update_common::actions {

// TU1.5 305F00. Iterate child shapes, optionally applying the collection
// filter. Resolve every virtual method at its call site: a filter or a
// shape may replace the iterator, the collector, or their method tables.
template<Word Entry, class State, class Route>
struct CollisionService : ShapeCalls<Entry, State, Route> {
    static_assert(Entry == 0x305f00);
    using Base = ShapeCalls<Entry, State, Route>;
    using Base::f; using Base::s; using Base::g; using Base::flags; using Base::pop; using Base::leave;
    using Base::indirect;
    static constexpr Word current = 0x48c974, limit = 0x48c978;
    static constexpr Word first = 0x2c, next = 0x30, shape = 0x34, visit = 0x24;

    void profile(Word site, Word label) {
        f.store(site, g[ecx], label);
        f.position(site + 6);
        if (!s.services.timestamp_counter)
            throw std::runtime_error("Required original contact RDTSC owner unavailable");
        const auto ticks = s.services.timestamp_counter();
        if (f.trace) f.trace->timestamps.push_back(ticks);
        g[eax] = Word(ticks);
        g[edx] = Word(ticks >> 32);
        if (!admitted<Entry>(s, f.cursor)) throw moves::Resume{site + 8};
        f.store(site + 8, g[esp] + 24, g[eax]);
        g[eax] = f.read(site + 12, g[esp] + 24);
        f.store(site + 16, g[ecx] + 4, g[eax]);
        g[ecx] = flags.plus(g[ecx], 12, 4);
        f.store(site + 22, current, g[ecx]);
    }

    bool accepts() {
        g[ecx] = f.read(0x305fb0, g[ebx] + 0x24);
        g[edx] = f.read(0x305fb3, g[ecx]);
        f.push(0x305fb5, g[edi]);
        f.push(0x305fb6, g[esi]);
        f.push(0x305fb7, g[ebx]);
        g[eax] = g[esp] + 0x2b;
        f.push(0x305fbc, g[eax]);
        indirect(0x305fbd, 0x305fbf, g[edx]);
        return flags.minus(f.read(0x305fbf, g[eax], 1), 0, 1);
    }

    template<bool Filtered>
    void visit_shape() {
        // The original two paths differ in which metadata gets written
        // before reading the parent and how that read can fault.
        if constexpr (Filtered) {
            g[edx] = f.read(0x305fc4, g[esi]);
            g[eax] = g[esp] + 0x30;
            f.push(0x305fca, g[eax]);
            f.push(0x305fcb, g[edi]);
            g[ecx] = g[esi];
            indirect(0x305fce, 0x305fd1, g[edx] + shape);
            g[ecx] = f.read(0x305fd1, g[ebp] + 12);
            f.store(0x305fd4, g[esp] + 0x2c, g[ecx]);
            g[ecx] = f.read(0x305fd8, g[ecx] + 8);
            f.store(0x305fdb, g[esp] + 0x28, g[ecx]);
            g[ecx] = f.read(0x305fdf, g[ebp] + 16);
        } else {
            g[eax] = f.read(0x305f58, g[esi]);
            g[ecx] = g[esp] + 0x30;
            f.push(0x305f5e, g[ecx]);
            f.push(0x305f5f, g[edi]);
            g[ecx] = g[esi];
            indirect(0x305f62, 0x305f65, g[eax] + shape);
            g[ecx] = f.read(0x305f65, g[ebp] + 12);
            g[edx] = f.read(0x305f68, g[ecx] + 8);
            f.store(0x305f6b, g[esp] + 0x2c, g[ecx]);
            g[ecx] = f.read(0x305f6f, g[ebp] + 16);
        }
        constexpr Word args = Filtered ? 0x305fe2 : 0x305f72;
        constexpr Word data = Filtered ? 0x305fe8 : 0x305f7c;
        f.push(args, g[ecx]);
        g[ecx] = g[esp] + 0x24;
        f.push(args + 5, g[ecx]);
        if constexpr (!Filtered) f.store(0x305f78, g[esp] + 0x30, g[edx]);
        f.store(data, g[esp] + 0x28, g[eax]);
        f.store(data + 4, g[esp] + 0x2c, g[edi]);
        g[edx] = f.read(data + 8, g[eax]);
        f.push(data + 10, g[ebx]);
        g[ecx] = g[eax];
        indirect(data + 13, data + 16, g[edx] + visit);
    }

    template<bool Filtered>
    void iterate() {
        constexpr Word begin = Filtered ? 0x305f9d : 0x305f48;
        constexpr Word advance = Filtered ? 0x305ff8 : 0x305f8c;
        constexpr auto method = Filtered ? eax : edx;
        g[method] = f.read(begin, g[esi]);
        indirect(begin + 2, begin + 5, g[method] + first);
        g[edi] = g[eax];
        while (flags.minus(g[edi], none, 4)) {
            if constexpr (Filtered) {
                if (accepts()) visit_shape<true>();
                else f.reached(2);
            } else visit_shape<false>();
            g[edx] = f.read(advance, g[esi]);
            f.push(advance + 2, g[edi]);
            g[ecx] = g[esi];
            indirect(advance + 5, advance + 8, g[edx] + next);
            g[edi] = g[eax];
        }
    }

    Word run() {
        f.push(0x305f00, g[ebp]);
        g[ebp] = g[esp];
        g[esp] = flags.minus(flags.logic(g[esp] & ~15u, 4), 0x124, 4);
        g[eax] = f.read(0x305f0c, limit);
        f.push(0x305f11, g[ebx]);
        f.push(0x305f12, g[esi]);
        g[esi] = g[ecx];
        g[ecx] = f.read(0x305f15, current);
        flags.minus(g[ecx], g[eax], 4);
        f.push(0x305f1d, g[edi]);
        if (flags.cf) profile(0x305f20, 0x41d11c);
        g[ebx] = f.read(0x305f3c, g[ebp] + 8);
        g[eax] = f.read(0x305f3f, g[ebx] + 0x24);
        flags.logic(g[eax], 4);
        g[ecx] = g[esi];
        f.reached(!flags.zf);
        if (flags.zf) iterate<false>();
        else iterate<true>();
        {
            const Fields stats(s.memory, current, 8);
            g[ecx] = f.field(0x306007, stats, 0);
            flags.minus(g[ecx], f.field(0x30600d, stats, 4), 4);
        }
        if (flags.cf) profile(0x306015, 0x41c394);
        {
            const Fields saved(s.memory, g[esp], 12);
            g[edi] = f.pop(0x306031, saved);
            g[esi] = f.pop(0x306032, saved);
            g[ebx] = f.pop(0x306033, saved);
        }
        g[esp] = g[ebp];
        return leave(0x306036, 12, ebp);
    }
};
} // namespace halo2::native_update_common::actions
