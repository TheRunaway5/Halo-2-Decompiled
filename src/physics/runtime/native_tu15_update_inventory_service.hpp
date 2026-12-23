#pragma once
#include "physics/runtime/native_tu15_update_service.hpp"

namespace halo2::native_update_common::actions {

template<Word Entry, class State, class Route>
struct InventoryService : Service<Entry, State, Route> {
    using Base = Service<Entry, State, Route>;
    using Base::f; using Base::s; using Base::g; using Base::flags;
    using Base::call; using Base::pop; using Base::leave;

    struct Block { Word count, data; };
    struct Slots { Block quantities, triggers, channels; };
    struct Quantity {
        std::byte pad[6];
        std::int16_t initial, maximum, loaded, reserve;
        std::byte rest[78];
    };
    static_assert(sizeof(Quantity) == 92 && sizeof(Slots) == 24);
    static constexpr Word definitions = 0x2c0;
    Word count(Word pc, Word offset) { return f.read(pc, g[edi] + definitions + offset); }

    void quantities() {
        flags.minus(count(0x102b6c, offsetof(Slots, quantities)), g[eax], 4);
        f.store(0x102b72, g[esp] + 24, g[eax]);
        if (flags.zf || flags.sf != flags.of) return;
        do {
            g[ecx] = g[eax];
            g[eax] = flags.product(g[eax], sizeof(Quantity));
            g[ecx] = flags.shift(g[ecx], 4, 4);
            g[ebp] = g[esi] + 0x224 + g[ecx];
            g[eax] = flags.plus(g[eax], count(0x102b87, offsetof(Slots, quantities) + offsetof(Block, data)), 4);
            {
                const Fields bounds(s.memory, g[eax], offsetof(Quantity, reserve));
                s.set(ecx, f.template field<2>(0x102b8d, bounds, offsetof(Quantity, initial)), 2);
                g[edx] = flags.logic(0, 4);
                s.set(edx, f.template field<2>(0x102b93, bounds, offsetof(Quantity, loaded)), 2);
            }
            flags.minus(g[ecx], g[edx], 2);
            if (flags.zf || flags.sf != flags.of) g[edx] = g[ecx];
            f.store(0x102b9d, g[ebp] + 8, g[edx], 2);
            // The preceding store can replace the descriptor's backing
            // page, or write to the initial count itself.
            {
                const Fields bounds(s.memory, g[eax], offsetof(Quantity, rest));
                g[ecx] = signed_word(f.template field<2>(0x102ba1, bounds, offsetof(Quantity, initial)));
                g[eax] = signed_word(f.template field<2>(0x102ba5, bounds, offsetof(Quantity, reserve)));
            }
            g[edx] = signed_word(g[edx]);
            g[ecx] = flags.minus(g[ecx], g[edx], 4);
            flags.minus(g[ecx], g[eax], 4);
            if (flags.zf || flags.sf != flags.of) g[eax] = g[ecx];
            f.store(0x102bb3, g[ebp] + 6, g[eax], 2);
            g[eax] = f.read(0x102bb7, g[esp] + 24);
            g[ecx] = count(0x102bbb, offsetof(Slots, quantities));
            g[eax] = flags.increment(g[eax], 4, false);
            f.store(0x102bc2, g[esp] + 24, g[eax]);
            g[eax] = signed_word(g[eax]);
            flags.minus(g[eax], g[ecx], 4);
        } while (flags.sf != flags.of);
        g[ebp] = f.read(0x102bcd, g[esp] + 16);
    }

    template<bool Channels>
    void reset_slots() {
        constexpr Word offset = Channels ? offsetof(Slots, channels) : offsetof(Slots, triggers);
        g[eax] = count(Channels ? 0x102bf8 : 0x102bd1, offset);
        g[ecx] = flags.logic(0, 4);
        flags.logic(g[eax], 4);
        if (flags.zf || flags.sf != flags.of) return;
        g[eax] = flags.logic(0, 4);
        do {
            if constexpr (Channels) {
                g[eax] = g[esi] + 0x1a4 + flags.product(g[eax], 52);
                g[ecx] = flags.increment(g[ecx], 4, false);
                f.store(0x102c1b, g[eax], 127, 1);
                f.store(0x102c1e, g[eax] + 48, g[ebx]);
            } else {
                g[eax] *= 3;
                g[ecx] = flags.increment(g[ecx], 4, false);
                f.store(0x102be4, g[esi] + 0x214 + g[eax]*4, g[ebx]);
            }
            g[edx] = count(Channels ? 0x102c21 : 0x102beb, offset);
            g[eax] = signed_word(g[ecx]);
            flags.minus(g[eax], g[edx], 4);
        } while (flags.sf != flags.of);
    }

    Word run() {
        static_assert(Entry == 0x102ad0);
        auto &x = s.xmm;
        f.push(0x102ad0, g[ecx]);
        g[ecx] = f.read(0x102ad1, g[esp] + 8);
        x[0] = _mm_setzero_ps();
        f.push(0x102ad8, g[ebx]);
        f.push(0x102ad9, g[ebp]);
        g[eax] = flags.logic(g[ecx] & 0xffff, 4);
        g[ebp] = g[eax]*3;
        g[eax] = f.read(0x102ae4, 0x4ecbd0);
        g[edx] = f.read(0x102ae9, g[eax] + 68);
        f.push(0x102aec, g[esi]);
        g[ebp] = flags.shift(g[ebp], 2, 4);
        g[esi] = f.read(0x102af0, g[edx] + g[ebp] + 8);
        g[eax] = f.read(0x102af4, g[esi]);
        g[edx] = f.read(0x102af6, 0x4f0414);
        f.push(0x102afc, g[edi]);
        f.push(0x102afd, 1);
        g[eax] = this->tag_offset(g[eax]);
        g[edi] = this->tag(0x102b07, g[edx], g[eax]);
        f.push(0x102b0b, 0);
        g[ebx] = flags.logic(none, 4);
        f.push(0x102b10, g[ecx]);
        f.store(0x102b11, g[esp] + 28, g[ebp]);
        f.store(0x102b15, g[esi] + 0x178, 0);
        f.store(0x102b1f, g[esi] + 0x194, g[ebx]);
        f.store(0x102b25, g[esi] + 0x244, g[ebx]);
        f.write_scalar(0x102b2b, g[esi] + 0x190, x[0]);
        f.write_scalar(0x102b33, g[esi] + 0x18c, x[0]);
        call(0x102b3b, 0x10a980);
        g[eax] = flags.logic(0, 4);
        f.store(0x102b42, g[esi] + 0x194, g[ebx]);
        f.store(0x102b48, g[esi] + 0x177, g[ebx], 1);
        f.store(0x102b4e, g[esi] + 0x24c, g[eax]);
        constexpr Word reset[]{0x173, 0x174, 0x172, 0x171};
        for (Word i = 0; i < 4; ++i) f.store(0x102b54 + 6*i, g[esi] + reset[i], 0, 1);
        quantities();
        reset_slots<false>();
        reset_slots<true>();
        g[ecx] = f.read(0x102c2e, 0x4ecbd0);
        x[0] = _mm_setzero_ps();
        f.store(0x102c37, g[esi] + 0x17e, g[ebx], 2);
        g[edx] = f.read(0x102c3e, g[ecx] + 68);
        g[eax] = f.read(0x102c41, g[edx] + g[ebp] + 8);
        g[edi] = pop(0x102c45);
        f.store(0x102c46, g[eax] + 0x254, g[ebx], 2);
        f.store(0x102c4d, g[eax] + 0x256, g[ebx], 2);
        g[esi] = pop(0x102c54);
        f.store(0x102c55, g[eax] + 0x250, g[ebx]);
        g[ebp] = pop(0x102c5b);
        f.write_scalar(0x102c5c, g[eax] + 0x258, x[0]);
        s.set(eax, 1, 1);
        return leave(0x102c66, 12, ebx, ecx);
    }
};
} // namespace halo2::native_update_common::actions
