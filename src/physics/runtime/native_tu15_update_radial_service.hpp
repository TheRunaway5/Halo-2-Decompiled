#pragma once
#include "physics/runtime/native_tu15_update_service.hpp"
#include <algorithm>
#include <bit>

namespace halo2::native_update_common::actions {
using moves::add_ss;

// D91D0. The spatial query supplies the first group of up to 64 handles.
// Players can qualify under a separate radius. Each accepted object sees
// its own copy of the request. Both listeners wrap the entire entry.
template<Word Entry, class State, class Route>
struct RadialService : Service<Entry, State, Route> {
    static_assert(Entry == 0xd91d0);
    using Base = Service<Entry, State, Route>;
    using Base::f; using Base::s; using Base::g; using Base::flags; using Base::leave;
    using Base::object_offset; using Base::tag; using Base::tag_offset; using Base::call;
    decltype((s.xmm)) x = s.xmm;
    static constexpr Word players = 0x4f54f4, definition = 16, index = 20, count = 24;
    static constexpr Word preferred = 28, last = 32, cursor = 52, objects = 0xc0;

    void query() {
        f.push(0xd91d0, g[ebp]);
        g[ebp] = g[esp];
        g[esp] = flags.logic(g[esp] & ~7u, 4);
        g[esp] = flags.minus(g[esp], 0x1b4, 4);
        g[ecx] = f.read(0xd91dc, moves::animation::globals::tag_instances);
        f.push(0xd91e2, g[ebx]);
        f.push(0xd91e3, g[esi]);
        f.push(0xd91e4, g[edi]);
        g[edi] = f.read(0xd91e5, g[ebp] + 8);
        g[eax] = tag_offset(f.read(0xd91e8, g[edi]));
        g[esi] = tag(0xd91f2, g[ecx], g[eax]);
        {
            const Fields radii(s.memory, g[esi] + 0x58, 20);
            x[0] = _mm_set_ss(fp::f(f.field(0xd91f6, radii, 0)));
            flags.scalar_compare(x[0], _mm_set_ss(fp::f(f.field(0xd91fb, radii, 16))), false);
        }
        f.store(0xd91ff, g[esp] + definition, g[esi]);
        {
            const Fields radii(s.memory, g[esi], 108);
            const auto scalar = [&](Word pc, Word offset) {
                return _mm_set_ss(fp::f(f.field(pc, radii, offset)));
            };
            if (flags.cf || flags.zf) x[0] = scalar(0xd9207, 104);
            x[1] = scalar(0xd920c, 4);
            flags.scalar_compare(x[1], x[0], false);
            if (!flags.cf && !flags.zf) {
                x[0] = x[1];
            } else {
                x[0] = scalar(0xd921b, 88);
                flags.scalar_compare(x[0], scalar(0xd9220, 104), false);
                if (flags.cf || flags.zf) x[0] = scalar(0xd9228, 104);
            }
            g[eax] = f.field(0xd922d, radii, 12);
        }
        s.set(eax, flags.logic(g[eax] & 2, 1), 1);
        f.push(0xd9232, 64);
        s.set(eax, flags.minus(0, g[eax], 1), 1);
        f.write_scalar(0xd9236, g[esp] + 24, x[0]);
        g[ecx] = f.read(0xd923c, g[esp] + 24);
        g[edx] = g[esp] + objects + 4;
        f.push(0xd9247, g[edx]);
        f.push(0xd9248, g[ecx]);
        g[ebx] = g[edi] + 36;
        f.push(0xd924c, g[ebx]);
        g[eax] = flags.borrow(g[eax], g[eax], 4);
        g[edx] = g[edi] + 28;
        f.push(0xd9252, g[edx]);
        g[eax] = flags.logic(g[eax] & 3, 4);
        f.push(0xd9256, g[eax]);
        f.push(0xd9257, 0);
        call(0xd9259, 0xbd080);
        g[ecx] = f.read(0xd925e, g[edi] + 4);
        x[4] = f.scalar(0xd9261, g[esp] + 20);
        g[eax] = signed_word(g[eax]);
        g[ecx] = flags.logic(g[ecx] | 1, 4);
        f.store(0xd926d, g[esp] + count, g[eax]);
        g[eax] = flags.logic(none, 4);
        f.store(0xd9274, g[edi] + 4, g[ecx]);
        x[0] = f.scalar(0xd9277, g[esi] + 100);
        flags.scalar_compare(x[0], x[4], false);
        f.store(0xd927f, g[esp] + last, g[eax]);
        f.store(0xd9283, g[esp] + preferred, g[eax]);
    }

    bool next_active() {
        do {
            g[ecx] = flags.logic(g[eax] & 31, 4);
            g[esi] = flags.shift(1, g[ecx], 4);
            g[ecx] = flags.right(g[eax], 5, 4, true);
            const Fields bits(s.memory, g[edx] + g[ecx]*4, 4);
            const Word mask = f.field(0xd92c1, bits, 0);
            if (flags.logic(mask & g[esi], 4)) return true;
            if (!f.trace && bits.bytes.size() == 4) {
                // No callbacks before the next word. Skip only zero bits,
                // preserving the mask and comparison at the end of a run.
                const Word batch = g[eax] & ~31u;
                const Word next = batch + std::countr_zero(mask & (~0u << (g[eax] & 31)));
                const Word stop = std::min(next, g[edi]);
                g[eax] = stop - 1;
                g[esi] = 1u << (g[eax] & 31);
            }
            g[eax] = flags.increment(g[eax], 4, false);
            flags.minus(g[eax], g[edi], 4);
        } while (flags.sf != flags.of);
        return false;
    }
    bool next_player() {
        g[eax] = f.read(0xd9293, g[esp] + cursor);
        g[eax] = flags.increment(g[eax], 4, false);
        if (flags.sf) return false;
        g[ecx] = f.read(0xd929a, players);
        g[edi] = f.read(0xd92a0, g[ecx] + 56);
        flags.minus(g[eax], g[edi], 4);
        if (flags.sf == flags.of) return false;
        g[edx] = f.read(0xd92a7, g[ecx] + 72);
        if (next_active() && flags.minus(g[eax], none, 4)) {
            g[edx] = f.read(0xd93b9, players);
            {
                const Fields table(s.memory, g[edx] + 36, 36);
                g[ecx] = f.field(0xd93bf, table, 0);
                g[esi] = f.field(0xd93c2, table, 32);
            }
            g[ecx] = flags.product(g[ecx], g[eax]);
            g[ecx] = flags.plus(g[ecx], g[esi], 4);
            f.store(0xd93ca, g[esp] + cursor, g[eax]);
            if (!flags.zf) return true;
        }
        g[esi] = f.read(0xd92cf, g[esp] + definition);
        return false;
    }
    void bounds(bool extra) {
        x[3] = f.scalar(extra ? 0xd9473 : 0xd9420, g[eax] + 56);
        x[3] = _mm_sub_ss(x[3], f.scalar(extra ? 0xd9478 : 0xd9425, g[ebx] + 8));
        x[2] = f.scalar(extra ? 0xd947d : 0xd942a, g[eax] + 52);
        x[2] = _mm_sub_ss(x[2], f.scalar(extra ? 0xd9482 : 0xd942f, g[ebx] + 4));
        if (extra) g[esi] = f.read(0xd9487, g[esp] + definition);
        x[1] = f.scalar(extra ? 0xd948b : 0xd9434, g[eax] + 48);
        x[1] = _mm_sub_ss(x[1], f.scalar(extra ? 0xd9490 : 0xd9439, g[ebx]));
        if (extra) {
            x[0] = f.scalar(0xd9494, g[esi] + 100);
            x[0] = add_ss(x[0], f.scalar(0xd9499, g[eax] + 60));
        } else x[0] = f.scalar(0xd943d, g[eax] + 60);
        x[5] = mul_ss(x[3], x[3]);
        x[3] = mul_ss(x[2], x[2]);
        x[2] = mul_ss(x[1], x[1]);
        if (!extra) x[0] = add_ss(x[0], x[4]);
        x[5] = add_ss(add_ss(x[5], x[3]), x[2]);
        x[1] = mul_ss(x[0], x[0]);
        flags.scalar_compare(x[1], x[5], false);
    }
    void add_players() {
        f.store(0xd9289, g[esp] + cursor, g[eax]);
        while (next_player()) {
            g[edi] = f.read(0xd93d4, g[ecx] + 44);
            if (flags.minus(g[edi], none, 4)) {
                g[edx] = f.read(0xd93e0, moves::object::globals::object_headers);
                g[edx] = f.read(0xd93e6, g[edx] + 68);
                g[eax] = g[edi];
                do {
                    g[ecx] = g[eax];
                    g[eax] = object_offset(g[eax]);
                    g[eax] = f.body(0xd93fa, g[edx], g[eax]);
                    g[eax] = f.read(0xd93fe, g[eax] + 20);
                } while (flags.minus(g[eax], none, 4));
                g[ecx] = object_offset(g[ecx]);
                g[eax] = f.body(0xd940f, g[edx], g[ecx]);
                g[ecx] = f.read(0xd9413, g[esp] + count);
                flags.minus(g[ecx], 64, 4);
                if (flags.sf != flags.of) {
                    bounds(false);
                    if (flags.cf) {
                        bounds(true);
                        if (!flags.cf) {
                            f.reached(1);
                            g[eax] = g[ecx];
                            f.store(0xd94cd, g[esp] + objects + g[eax]*4, g[edi]);
                            g[eax] = flags.increment(g[eax], 4, false);
                            f.store(0xd94d5, g[esp] + count, g[eax]);
                        }
                        continue;
                    }
                }
            }
            g[esi] = f.read(0xd928f, g[esp] + definition);
        }
    }

    bool unit() {
        if (!flags.logic(g[eax], 4)) return false;
        return flags.minus(f.read(0xd930a, g[eax] + 0x13c), none, 4) != 0;
    }
    void resolve() {
        g[ebx] = f.read(0xd92f0, g[esp] + objects + g[eax]*4);
        if (flags.logic(f.read(0xd92f7, g[esi] + 12, 1) & 2, 1)) {
            f.push(0xd92fd, 3);
            g[eax] = g[ebx];
            call(0xd9301, 0xbcdf0);
            if (!unit()) return;
        }
        if (!flags.minus(g[ebx], f.read(0xd9313, g[ebp] + 12), 4)) return;
        f.push(0xd9318, 3);
        g[eax] = g[ebx];
        call(0xd931c, 0xbcdf0);
        g[esi] = f.read(0xd9321, g[ebp] + 8);
        f.push(0xd9324, 0);
        f.push(0xd9326, g[ebx]);
        g[edx] = g[esp] + 64;
        g[ecx] = 34;
        g[edi] = g[esp] + 64;
        f.push(0xd9334, g[edx]);
        f.store(0xd9335, g[esp] + 48, g[eax]);

        // The copy may fault partway through a word sequence. Publish
        // both cursors and the remaining count only after the store.
        while (g[ecx]) {
            const Word value = f.read(0xd9339, g[esi]);
            f.store(0xd9339, g[edi], value);
            const Word step = (s.other_flags & 0x400) ? -4u : 4;
            g[esi] += step;
            g[edi] += step;
            --g[ecx];
        }
        call(0xd933b, 0xd9a30);
        g[eax] = f.read(0xd9340, g[esp] + 36);
        flags.logic(g[eax], 4);
        f.store(0xd9346, g[esp] + last, g[ebx]);
        if (!flags.zf) {
            bool accept = !flags.minus(f.read(0xd934c, g[esp] + preferred), none, 4);
            if (!accept) {
                f.push(0xd9353, 3);
                g[eax] = g[ebx];
                call(0xd9357, 0xbcdf0);
                accept = flags.logic(g[eax], 4) &&
                    flags.minus(f.read(0xd9360, g[eax] + 0x13c), none, 4);
            }
            if (accept) f.store(0xd9369, g[esp] + preferred, g[ebx]);
        }
        g[esi] = f.read(0xd936d, g[esp] + definition);
    }
    void visit() {
        g[ecx] = f.read(0xd92d3, g[esp] + count);
        g[eax] = flags.logic(0, 4);
        flags.logic(g[ecx], 4);
        f.store(0xd92db, g[esp] + index, g[eax]);
        if (flags.zf || flags.sf != flags.of) return;
        f.reached(2);
        do {
            resolve();
            {
                const Fields loop(s.memory, g[esp] + index, 8);
                g[eax] = f.field(0xd9371, loop, 0);
                g[ecx] = f.field(0xd9375, loop, 4);
            }
            g[eax] = flags.increment(g[eax], 4, false);
            flags.minus(g[eax], g[ecx], 4);
            f.store(0xd937c, g[esp] + index, g[eax]);
        } while (flags.sf != flags.of);
    }
    Word run() {
        query();
        if (!flags.cf && !flags.zf) {
            f.reached(0);
            add_players();
        }
        visit();
        g[eax] = f.read(0xd9386, 0x4f3218);
        if (flags.minus(f.read(0xd938b, g[eax] + 12, 1), 4, 1)) {
            g[ecx] = f.read(0xd9391, g[ebp] + 8);
            f.push(0xd9394, g[ecx]);
            call(0xd9395, 0x1870c0);
        }
        {
            const Fields saved(s.memory, g[esp], 36);
            g[eax] = f.field(0xd939a, saved, preferred);
            if (!flags.minus(g[eax], none, 4)) g[eax] = f.field(0xd93a3, saved, last);
            g[edi] = f.pop(0xd93a7, saved);
            g[esi] = f.pop(0xd93a8, saved);
            g[ebx] = f.pop(0xd93a9, saved);
        }
        g[esp] = g[ebp];
        return leave(0xd93ac, 8, ebp);
    }
};
} // namespace halo2::native_update_common::actions
