#pragma once
#include "physics/runtime/native_tu15_update_service.hpp"

namespace halo2::native_update_common::actions {

template<Word Entry, class State, class Route>
struct CombatEvent : Service<Entry, State, Route> {
    using Base = Service<Entry, State, Route>;
    using Base::f; using Base::s; using Base::g; using Base::flags;
    using Base::call; using Base::pop; using Base::leave;
    using Base::tag; using Base::tag_offset;

    struct Pair { Word first, second, level; };
    struct Recent {
        Pair pairs[8];
        Word age[8], reserved[2];
    };
    static_assert(sizeof(Recent) == 0x88 && offsetof(Recent, age) == 0x60);
    static constexpr Word history = 0x50ebf8, playback = 0x52d684, instances = 0x4f0414;
    static constexpr Word part_stride = 0x4c, definition_parts = 0x70;

    Word remember() {
        flags.minus(g[esi], none, 4);
        if (!flags.zf) flags.minus(g[edi], none, 4);
        if (flags.zf) return leave(0x229783, 4);
        g[ecx] = f.read(0x2296d2, history);
        g[eax] = flags.product(g[eax], sizeof(Recent));
        const Fields ages(s.memory, g[ecx]+g[eax]+offsetof(Recent, age), sizeof(Recent::age));
        auto &x = s.xmm;
        constexpr Word sites[]{0x2296de,0x2296e4,0x2296fb,0x22970d,0x22971f,0x229731,0x229743,0x229755};
        const auto age = [&](Word i){return _mm_set_ss(fp::f(f.field(sites[i], ages, 4*i)));};
        x[0] = age(0);
        x[1] = age(1);
        g[eax] = flags.plus(g[eax], g[ecx], 4);
        g[ecx] = flags.logic(0, 4);
        // Keep the first slot on a tie or an unordered comparison. The
        // last test needs the index only, so a fault loading the caller's
        // argument still sees the previous maximum in the scalar lane.
        for (Word i=1; i<8; ++i) {
            if (i>1) x[1] = age(i);
            flags.scalar_compare(x[1], x[0], false);
            if (!flags.cf && !flags.zf) {
                g[ecx] = i;
                if (i != 7) x[0] = x[1];
            }
        }
        x[0] = f.scalar(0x229764, g[esp]+4);
        g[edx] = g[eax] + g[ecx]*sizeof(Pair);
        f.write_scalar(0x229770, g[edx]+offsetof(Pair, level), x[0]);
        x[0] = _mm_setzero_ps();
        f.store(0x229778, g[edx], g[esi]);
        f.store(0x22977a, g[edx]+offsetof(Pair, second), g[edi]);
        f.store(0x22977d, ages.base+4*g[ecx], 0);
        return leave(0x229783, 4);
    }

    void sample_level() {
        auto &x = s.xmm;
        g[eax] = f.read(0x22c847, g[edi]+0x48);
        g[edi] = flags.plus(g[edi], 0x44, 4);
        bool enabled = flags.logic(g[eax],4) != 0;
        if (enabled) {
            flags.minus(f.read(0x22c851, g[edi]), 0, 4);
            enabled = !flags.zf && flags.sf == flags.of;
        }
        if (!enabled) {
            x[0] = _mm_setzero_ps();
            return;
        }
        f.push(0x22c856, 0); f.push(0x22c858, 0);
        call(0x22c85a, 0x13de70);
        g[edi] = f.read(0x22c85f, g[edi]+4);
        const Fields bounds(s.memory, g[edi], 12);
        if (flags.logic(f.template field<1>(0x22c862, bounds, 1)&0xf0, 1)) return;
        x[3] = _mm_setzero_ps();
        flags.scalar_compare(x[3], x[0], false);
        x[2] = _mm_set_ss(fp::f(f.field(0x22c86e, bounds, 4)));
        x[1] = _mm_set_ss(fp::f(f.field(0x22c873, bounds, 8)));
        if (!flags.cf && !flags.zf) x[0] = x[3];
        else {
            x[3] = f.scalar(0x22c87a, 0x46a0d0);
            flags.scalar_compare(x[0], x[3], false);
            if (!flags.cf && !flags.zf) x[0] = x[3];
        }
        x[1] = moves::add_ss(mul_ss(_mm_sub_ss(x[1], x[2]), x[0]), x[2]);
        x[0] = x[1];
    }

    Word start() {
        g[eax] = f.read(0x22c7f0, g[esp]+4);
        g[ecx] = f.read(0x22c7f4, instances);
        g[esp] = flags.minus(g[esp], 16, 4);
        f.push(0x22c7fd, g[ebx]);
        f.push(0x22c7fe, g[ebp]);
        g[ebp] = f.read(0x22c7ff, g[esp]+32);
        f.push(0x22c803, g[edi]);
        g[edi] = flags.product(g[ebp], part_stride);
        g[eax] = tag_offset(g[eax]);
        g[edx] = tag(0x22c811, g[ecx], g[eax]);
        g[ecx] = f.read(0x22c815, g[edx]+definition_parts);
        g[eax] = f.read(0x22c818, g[ecx]+g[edi]+0x3c);
        g[edi] = flags.plus(g[edi], g[ecx], 4);
        call(0x22c81e, 0x1903a0);
        g[ebx] = g[eax];
        flags.minus(g[ebx], none, 4);
        if (!flags.zf) {
            f.push(0x22c82e, g[esi]);
            g[esi] = f.read(0x22c82f, playback);
            bool stop;
            {
                const Fields previous(s.memory, g[esi], 8);
                flags.minus(f.template field<1>(0x22c835, previous, 0), 0, 1);
                if (!flags.zf) {
                    g[ecx] = f.field(0x22c83a, previous, 4);
                    flags.minus(g[ecx], none, 4);
                }
                stop = !flags.zf;
            }
            if (stop) call(0x22c842, 0x223d70);
            sample_level();
            f.push(0x22c89e, 8);
            g[ecx] = g[ebx];
            f.store(0x22c8a2, g[esi], 1, 1);
            call(0x22c8a5, 0x223cd0);
            s.xmm[0] = _mm_setzero_ps();
            f.store(0x22c8ad, g[esi]+4, g[eax]);
            g[eax] = f.read(0x22c8b0, g[esp]+36);
            f.store(0x22c8b4, g[esi]+8, 0);
            f.store(0x22c8b9, g[esi]+12, g[eax]);
            f.store(0x22c8bc, g[esi]+16, g[ebp]);
            g[esi] = g[esp]+16;
            g[edx] = g[ebx];
            g[ecx] = flags.logic(none, 4);
            call(0x22c8c8, 0x229340);
            g[ecx] = g[esi];
            f.push(0x22c8cf, g[ecx]);
            f.store(0x22c8d0, g[esp]+20, 0, 2);
            call(0x22c8d7, 0x226130);
            g[esi] = pop(0x22c8dc);
        }
        const Fields args(s.memory, g[esp], 32);
        g[edi] = f.pop(0x22c8dd, args);
        g[ebp] = f.pop(0x22c8de, args);
        g[ebx] = f.pop(0x22c8df, args);
        return f.finish(0x22c8e3, 16, 8, args);
    }

    Word run() {
        if constexpr (Entry == 0x2296c0) return remember();
        if constexpr (Entry == 0x22c7f0) return start();
    }
};
} // namespace halo2::native_update_common::actions
