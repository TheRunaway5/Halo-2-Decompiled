#pragma once
#include "physics/runtime/native_tu15_update_service.hpp"

namespace halo2::native_update_common::actions {

// TU1.5 16918F returns the signed marker count in AX. Child routines can
// rewrite the argument frame, switch tracing or replace an effect collector.
// Preserve those boundaries even when no geometry is produced.
template<Word Entry, class State, class Route>
struct FirstPersonMarkers : Service<Entry, State, Route> {
    static_assert(Entry == 0x16918f);
    using Base = Service<Entry, State, Route>;
    using Base::f; using Base::s; using Base::g; using Base::flags;
    using Base::call; using Base::pop;
    static constexpr Word hands = 0xa0000b6, users = 0x4f6498, tags = 0x4f0414;
    static constexpr Word user_stride = 0x20cc, slot_stride = 0x1010;

    Word argument(Word pc, Word offset) { return f.read(pc, g[ebp] + offset); }
    Word signed_half(Word pc, Word address) {
        const Word value = f.read(pc, address, 2);
        return (value ^ 0x8000u) - 0x8000u;
    }
    bool valid(Word value) {
        flags.minus(value, none, 4);
        return !flags.zf;
    }

    bool select_slot() {
        f.push(0x1691ae, argument(0x1691ae, 8));
        call(0x1691b1, 0x169112);
        g[esi] = g[eax];
        if (!valid(g[esi])) return false;
        call(0x1691c1, 0x158290);
        if (flags.logic(g[eax], 4)) return false;
        f.push(0x1691ce, argument(0x1691ce, 8));
        g[ecx] = g[esi];
        call(0x1691d3, 0x16945e);
        return valid(g[eax]);
    }

    bool weapon_model() {
        g[eax] = argument(0x169205, -8u);
        g[eax] = f.read(0x169208, g[eax]);
        g[ecx] = f.read(0x16920a, tags);
        g[edx] = f.read(0x169210, g[ebx] + 8);
        g[eax] = this->tag_offset(g[eax]);
        g[esi] = this->tag(0x16921b, g[ecx], g[eax]);
        call(0x16921f, 0x11e060);
        if (!flags.logic(g[eax], 4)) return false;
        flags.logic(f.read(0x16922c, g[edi], 1) & 2, 1);
        g[esi] = f.read(0x16922f, g[eax] + 4);
        if (flags.zf || !valid(g[esi]) || !valid(f.read(0x169239, g[eax] + 12))) return false;
        g[eax] = signed_half(0x16923f, g[ebp] + 20);
        f.push(0x169243, g[eax]);
        f.push(0x169244, argument(0x169244, 16));
        g[eax] = g[edi] + 0x308;
        f.push(0x16924d, 0);
        f.push(0x16924f, g[eax]);
        f.push(0x169250, 64);
        g[eax] = g[edi] + 0xfc;
        f.push(0x169258, g[eax]);
        f.push(0x169259, f.read(0x169259, g[edi] + 0xf4));
        g[edi] = argument(0x16925f, 12);
        return true;
    }

    bool hands_model() {
        g[ecx] = f.read(0x169264, g[ebx] + 8);
        g[edx] = f.read(0x169267, 0x4ecc1c);
        g[ecx] = flags.product(g[ecx], 0xbc);
        flags.logic(f.read(0x169273, g[edi], 1) & 4, 1);
        g[edx] = f.read(0x169276, g[edx] + 0x13c);
        g[esi] = f.read(0x16927c, g[ecx] + g[edx] + 4);
        if (flags.zf || !valid(g[esi])) return false;
        g[ecx] = signed_half(0x169287, g[ebp] + 20);
        f.push(0x16928b, g[ecx]);
        f.push(0x16928c, argument(0x16928c, 16));
        g[ecx] = g[edi] + 0x308;
        f.push(0x169295, 0);
        f.push(0x169297, g[ecx]);
        f.push(0x169298, 64);
        g[ecx] = g[edi] + 0x1fc;
        f.push(0x1692a0, g[ecx]);
        f.push(0x1692a1, f.read(0x1692a1, g[edi] + 0xf8));
        g[edi] = g[eax];
        return true;
    }

    void collect() {
        g[esi] = flags.product(g[esi], user_stride);
        g[eax] = flags.product(g[eax], slot_stride);
        g[esi] = flags.plus(g[esi], f.read(0x1691ed, users), 4);
        f.push(0x1691f3, g[ebx]);
        g[ebx] = g[esi];
        f.push(0x1691f6, g[edi]);
        g[edi] = g[ebx] + g[eax] + 12;
        g[eax] = hands;
        flags.minus(argument(0x169200, 12), hands, 4);
        if (flags.zf ? hands_model() : weapon_model()) {
            f.push(0x1692a9, 0);
            call(0x1692ab, 0x1e1360);
            f.store(0x1692b0, g[ebp] - 4, g[eax]);
        }
        g[eax] = signed_half(0x1692b3, g[ebp] - 4);
        flags.logic(g[eax], 4);
        if (!flags.zf && flags.sf == flags.of) {
            g[edx] = argument(0x1692bb, 16);
            g[ecx] = g[ebx] + 0x2060;
            g[edx] = flags.plus(g[edx], 56, 4);
            g[esi] = g[eax];
            do {
                f.push(0x1692c9, g[edx]);
                call(0x1692ca, 0x145560);
                g[edx] = flags.plus(g[edx], 112, 4);
                g[esi] = flags.increment(g[esi], 4, true);
            } while (!flags.zf);
        }
        g[edi] = pop(0x1692d5);
        g[ebx] = pop(0x1692d6);
    }

    Word run() {
        f.push(0x16918f, g[ebp]);
        g[ebp] = g[esp];
        f.push(0x169192, g[ecx]);
        f.push(0x169193, g[ecx]);
        g[eax] = argument(0x169194, 8);
        // The original AND reads first, even though its result is zero.
        f.read(0x169197, g[ebp] - 4);
        f.store(0x169197, g[ebp] - 4, flags.logic(0, 4));
        f.push(0x16919b, 4);
        call(0x16919d, 0xbcdf0);
        flags.logic(g[eax], 4);
        f.store(0x1691a4, g[ebp] - 8, g[eax]);
        if (!flags.zf) {
            f.push(0x1691ad, g[esi]);
            if (select_slot()) collect();
            g[esi] = pop(0x1692d7);
        }
        s.set(eax, f.read(0x1692d8, g[ebp] - 4, 2), 2);
        g[esp] = g[ebp];
        return this->leave(0x1692dc, 16, ebp);
    }
};
} // namespace halo2::native_update_common::actions
