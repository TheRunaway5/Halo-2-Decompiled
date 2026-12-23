#pragma once
#include "physics/runtime/native_tu15_update_service.hpp"

namespace halo2::native_update_common::actions {

template<Word Entry, class State, class Route>
struct EventService : Service<Entry, State, Route> {
    using Base = Service<Entry, State, Route>;
    using Base::f; using Base::s; using Base::g; using Base::flags;
    using Base::pop; using Base::leave; using Base::call;
    struct Indices { Word a, b, other_a, other_b; };
    static_assert(sizeof(Indices) == 16);

    // Compare both possible orders. The first comparison has already
    // supplied flags at the time the last operand is read.
    bool same_indices() {
        return (flags.zf && !flags.minus(g[edx], g[esi], 2)) ||
               (!flags.minus(g[edx], g[eax], 2) && !flags.minus(g[ecx], g[esi], 2));
    }
    Word compare_indices() {
        const Fields args(s.memory, g[esp] + 4, sizeof(Indices));
        g[ecx] = f.field(0x22e000, args, offsetof(Indices, a));
        s.set(eax, f.template field<2>(0x22e004, args, offsetof(Indices, other_a)), 2);
        flags.minus(g[ecx], g[eax], 2);
        g[edx] = f.field(0x22e00c, args, offsetof(Indices, b));
        f.push(0x22e010, g[esi]);
        s.set(esi, f.read(0x22e011, g[esp] + 20, 2), 2);
        const bool same = same_indices();
        s.set(eax, same ? 1 : flags.logic(0, 1), 1);
        return leave(same ? 0x22e029 : 0x22e02f, 16, esi);
    }
    bool matches(bool by_index) {
        if (bool(flags.logic(g[eax], 1)) != by_index) return false;
        if (by_index) {
            const Fields args(s.memory, g[esp] + 16, sizeof(Indices));
            g[ecx] = f.field(0x22e056, args, offsetof(Indices, a));
            g[eax] = f.field(0x22e05a, args, offsetof(Indices, other_a));
            flags.minus(g[ecx], g[eax], 2);
            g[edx] = f.field(0x22e061, args, offsetof(Indices, b));
            g[esi] = f.field(0x22e065, args, offsetof(Indices, other_b));
            return same_indices();
        }

        if ((flags.minus(g[edx], g[esi], 4) || flags.minus(g[edi], g[ecx], 4)) &&
            (flags.minus(g[edx], g[ecx], 4) || flags.minus(g[edi], g[esi], 4))) return false;
        const Fields args(s.memory, g[esp] + 16, sizeof(Indices));
        g[eax] = f.field(0x22e08e, args, offsetof(Indices, other_b));
        g[ecx] = f.field(0x22e092, args, offsetof(Indices, other_a));
        g[edx] = f.field(0x22e096, args, offsetof(Indices, b));
        f.push(0x22e09a, g[eax]);
        g[eax] = f.read(0x22e09b, g[esp] + 20);
        f.push(0x22e09f, g[ecx]);
        f.push(0x22e0a0, g[edx]);
        f.push(0x22e0a1, g[eax]);
        call(0x22e0a2, 0x22e000);
        if (!flags.logic(g[eax], 1)) return false;
        const Fields extra(s.memory, g[esp] + 32, 24);
        g[ecx] = f.field(0x22e0ab, extra, 16);
        if (flags.minus(g[ecx], f.field(0x22e0af, extra, 20), 4)) return false;
        g[edx] = f.field(0x22e0b5, extra, 0);
        return !flags.minus(g[edx], f.field(0x22e0b9, extra, 4), 4);
    }
    Word compare_event() {
        s.set(eax, f.read(0x22e040, g[esp] + 36, 1), 1);
        f.push(0x22e044, g[ebx]);
        s.set(ebx, f.read(0x22e045, g[esp] + 36, 1), 1);
        const bool by_index = flags.logic(g[ebx], 1);
        f.push(0x22e04b, g[esi]);
        g[esi] = f.read(0x22e04c, g[esp] + 12);
        const bool same = matches(by_index);
        f.reached(unsigned(by_index)*2 + same);
        g[esi] = pop(same ? 0x22e0bf : 0x22e0c6);
        s.set(eax, same ? 1 : flags.logic(0, 1), 1);
        return leave(same ? 0x22e0c2 : 0x22e0c9, 44, ebx);
    }

    // The upper bit is independent of the 15-bit count. Apply signed
    // bounds after the 32-bit increment, including overflow and ties.
    template<bool Player>
    Word bounded(Word delta) {
        g[ecx] = flags.logic(g[eax] & 0x7fff, 4);
        g[ecx] = flags.plus(g[ecx], delta, 4);
        flags.minus(g[ecx], g[edx], 4);
        if (flags.sf != flags.of) g[ecx] = g[edx];
        else {
            auto &upper = g[Player ? ebp : edi];
            if constexpr (Player) upper = f.read(0x19b23b, g[esp] + 16);
            flags.minus(g[ecx], upper, 4);
            if (!flags.zf && flags.sf == flags.of) g[ecx] = upper;
        }
        return flags.logic((g[eax] & 0x8000) | (g[ecx] & 0x7fff), 4);
    }
    Word apply_statistic() {
        f.push(0x19b1d0, g[ecx]);
        f.push(0x19b1d1, g[ebx]);
        g[ebx] = g[ecx];
        s.set(ecx, f.read(0x19b1d4, 0x51dfa0, 1), 1);
        flags.logic(g[ecx], 1);
        f.push(0x19b1dc, g[esi]);
        g[esi] = g[edx];
        if (flags.zf) return leave(0x19b2a0, 4, esi, ebx, ecx);
        s.set(ecx, f.read(0x19b1e5, 0x51dfa1, 1), 1);
        if (flags.logic(g[ecx], 1)) return leave(0x19b2a0, 4, esi, ebx, ecx);
        g[ecx] = flags.shift(g[ebx], 4, 4);
        flags.minus(g[eax], none, 4);
        g[edx] = f.read(0x19b1fb, 0x47a388 + g[ecx], 2);
        f.push(0x19b202, g[edi]);
        g[edi] = f.read(0x19b203, 0x47a38a + g[ecx], 2);
        f.store(0x19b20a, g[esp] + 12, g[edi]);
        if (!flags.zf) {
            f.reached(0);
            g[eax] = flags.plus(flags.product(g[eax], 437), g[ebx], 4);
            g[edi] = 0x51eef4 + g[eax]*2;
            g[eax] = flags.logic(0, 4);
            g[eax] = f.read(0x19b221, g[edi], 2);
            f.push(0x19b224, g[ebp]);
            g[ebp] = f.read(0x19b225, g[esp] + 24);
            g[ebp] = bounded<true>(g[ebp]);
            f.store(0x19b251, g[edi], g[ebp], 2);
            g[edi] = f.read(0x19b254, g[esp] + 16);
            g[ebp] = pop(0x19b258);
        }
        if (flags.minus(g[esi], none, 4)) {
            f.reached(1);
            g[esi] = flags.plus(flags.product(g[esi], 45), g[ebx], 4);
            g[ebx] = f.read(0x19b263, g[esp] + 20);
            g[eax] = flags.logic(0, 4);
            g[eax] = f.read(0x19b269, 0x522994 + g[esi]*2, 2);
            g[esi] = 0x522994 + g[esi]*2;
            g[edx] = bounded<false>(g[ebx]);
            f.store(0x19b29c, g[esi], g[edx], 2);
        }
        return leave(0x19b29f, 4, edi, esi, ebx, ecx);
    }

    Word run() {
        if constexpr (Entry == 0x22e040) return compare_event();
        else if constexpr (Entry == 0x22e000) return compare_indices();
        else { static_assert(Entry == 0x19b1d0); return apply_statistic(); }
    }
};
} // namespace halo2::native_update_common::actions
