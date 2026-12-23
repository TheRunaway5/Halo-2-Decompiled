#pragma once
#include "physics/runtime/native_tu15_update_service.hpp"

namespace halo2::native_update_common::actions {

template<Word Entry, class State, class Route>
struct ActiveQueryService : Service<Entry, State, Route> {
    using Base = Service<Entry, State, Route>;
    using Base::f; using Base::s; using Base::g; using Base::flags; using Base::call;
    using Base::leave; using Base::pop;

    // The TU checks signed animation string IDs. Its different return sites
    // are observable on a stack fault, as are the three destructive tests.
    Word excluded() {
        s.set(ebx, flags.logic(0, 1), 1);
        return 0x1139bf;
    }
    Word compared(Word id, Word pc = 0x1139bf) {
        flags.minus(g[eax], id, 4);
        return pc;
    }
    Word pair(Word base, Word delta, Word pc) {
        g[eax] = flags.minus(g[eax], base, 4);
        if (g[eax]) g[eax] = flags.minus(g[eax], delta, 4);
        return g[eax] ? pc : excluded();
    }
    Word animation_filter() {
        const auto id = static_cast<std::int32_t>(g[eax]);
        if (id <= 0x05000024) {
            if (id <= 0x0400076d)
                return id >= 0x0400076c || id == 0x0400004a ? excluded() : compared(0x0400004a, 0x11377c);
            return id == 0x05000024 || id == 0x0500000a ? excluded() : compared(0x0500000a, 0x11378c);
        }
        if (id <= 0x0600005f) {
            if (id == 0x0600005f || id == 0x050000c3) return excluded();
            if (id <= 0x05000767) return compared(0x05000767);
            return id <= 0x0500076b ? excluded() : compared(0x0500076b, 0x1137b2);
        }
        if (id <= 0x07000543) {
            if (id == 0x07000543 || id == 0x060006ac || id == 0x0600008c) return excluded();
            if (id > 0x060006ac) return pair(0x0700000d, 0x1f, 0x1137fe);
            if (id <= 0x060000cb) return compared(0x060000cb);
            return id <= 0x060000cd ? excluded() : compared(0x060000cd, 0x1137e5);
        }
        if (id <= 0x09000012) {
            if (id >= 0x09000011 || id == 0x0800061e) return excluded();
            if (id < 0x0800061e)
                return id == 0x0700076e || id == 0x080000c4 ? excluded() : compared(0x080000c4, 0x113838);
            return id == 0x0800076f || id == 0x0900000e ? excluded() : compared(0x0900000e, 0x113853);
        }
        if (id <= 0x0a000040) {
            if (id == 0x0a000040 || id == 0x0a000013) return excluded();
            if (id > 0x0a000013) return pair(0x0a00002d, 0x11, 0x1138aa);
            if (id > 0x0a000010) return compared(0x0a000010);
            if (id >= 0x0a00000f) return excluded();
            if (id < 0x0900001f) return compared(0x0900001f);
            return id <= 0x09000020 ? excluded() : compared(0x09000020, 0x113891);
        }
        if (id <= 0x0b00002e)
            return id == 0x0b00002e || id == 0x0a00022d || id == 0x0a0005b9 || id == 0x0a000767
                ? excluded() : compared(0x0a000767, 0x1138fb);
        if (id <= 0x0c000073)
            return id == 0x0c000073 || id == 0x0b00022e || id == 0x0b0005b2
                ? excluded() : compared(0x0b0005b2, 0x113916);
        if (id <= 0x0d00002b) {
            if (id == 0x0d00002b || id == 0x0c0006b3) return excluded();
            if (id < 0x0c0006b3) return pair(0x0c000075, 2, 0x11393c);
            return id == 0x0c0006cd || id == 0x0d000021 ? excluded() : compared(0x0d000021, 0x11394f);
        }
        if (id <= 0x0e000038)
            return id == 0x0e000038 || id == 0x0d00022c || id == 0x0e00002a
                ? excluded() : compared(0x0e00002a, 0x113974);
        if (id <= 0x0e00067d) {
            if (id == 0x0e00067d || id == 0x0e00003b) return excluded();
            if (id <= 0x0e0000c1) return compared(0x0e0000c1);
            return id <= 0x0e0000c3 ? excluded() : compared(0x0e0000c3, 0x11398e);
        }
        if (id <= 0x11000074)
            return id == 0x11000074 || id == 0x0f00003a || id == 0x1000006c
                ? excluded() : compared(0x1000006c, 0x1139aa);
        return id == 0x11000076 || id == 0x140005b3 ? excluded() : compared(0x140005b3);
    }
    Word animation() {
        g[edx] = f.read(0x1136f0, 0x4ecbd0);
        g[edx] = f.read(0x1136f6, g[edx] + 0x44);
        g[eax] = g[ecx];
        f.push(0x1136fb, g[ebx]);
        g[eax] = this->object_offset(g[eax]);
        f.push(0x113704, g[esi]);
        g[esi] = f.body(0x113705, g[edx], g[eax]);
        s.set(ebx, 1, 1);
        call(0x11370b, 0xc9550);
        Word pc;
        if (flags.logic(g[eax], 1)) pc = excluded();
        else {
            g[eax] = signed_word(f.read(0x113718, g[esi] + 0x12a, 2));
            g[eax] = f.read(0x11371f, g[esi] + g[eax] + 124);
            pc = animation_filter();
        }
        g[esi] = pop(pc);
        s.set(eax, g[ebx], 1);
        return leave(pc + 3, 0, ebx);
    }

    Word game_state() {
        g[ecx] = f.read(0x164ab0, 0x4f63b8);
        g[edx] = f.read(0x164ab6, g[ecx] + 0xc14);
        f.push(0x164abc, g[esi]);
        g[esi] = f.read(0x164abd, 0x56dfa0 + g[edx]*4);
        g[eax] = 0;
        flags.logic(g[esi], 4);
        g[esi] = pop(0x164ac8);
        if (!flags.zf) g[eax] = g[ecx] + 0x304;
        return leave(0x164ad1, 0);
    }

    static constexpr Word cluster_size = 0xb0, active = 0x4d1ee0;
    void portal() {
        g[eax] = f.read(0x3f5a0, g[esi] + 0x90);
        g[eax] = signed_word(f.read(0x3f5a6, g[eax] + g[ebp]*2, 2));
        g[ecx] = g[eax]*9;
        g[eax] = f.read(0x3f5ad, g[ebx] + 0x60) + g[ecx]*4;
        {
            const Fields ends(s.memory, g[eax], 4);
            s.set(ecx, f.template field<2>(0x3f5b3, ends, 0), 2);
            g[edi] = signed_word(g[ecx]);
            if (!flags.minus(g[edi], g[edx], 4))
                s.set(eax, f.template field<2>(0x3f5bd, ends, 2), 2);
            else g[eax] = g[ecx];
        }
        g[edi] = f.read(0x3f5c5, g[esp] + 24);
        g[eax] = signed_word(g[eax]);
        g[ecx] = flags.logic(g[eax] & 31, 4);
        g[edx] = flags.shift(1, g[ecx], 4);
        g[ecx] = flags.shift(flags.right(g[eax], 5, 4, true), 2, 4);
        if (!flags.logic(f.read(0x3f5e0, g[edi] + g[ecx]) & g[edx], 4)) return;
        if (flags.logic(f.read(0x3f5e5, active + g[ecx]) & g[edx], 4)) return;
        g[ecx] = f.read(0x3f5ed, g[ebx] + 0xa0);
        g[eax] = flags.plus(flags.product(g[eax], cluster_size), g[ecx], 4);
        // The original loop continues from the neighbouring cluster here.
        g[esi] = g[eax]; g[ecx] = g[esi] + 0x84;
        f.push(0x3f603, g[ecx]);
        g[edi] = 1;
        call(0x3f609, 0x171440);
    }
    void active_cluster() {
        g[esi] = f.read(0x3f57e, g[ebx] + 0xa0);
        g[ecx] = f.read(0x3f584, g[esp] + 20);
        g[eax] = f.read(0x3f588, g[esi] + g[ecx] + 0x8c);
        g[esi] = flags.plus(g[esi], g[ecx], 4);
        g[ebp] = flags.logic(0, 4);
        flags.logic(g[eax], 4);
        if (flags.zf || flags.sf) return;
        do {
            portal();
            g[eax] = f.read(0x3f60e, g[esi] + 0x8c);
            g[edx] = f.read(0x3f614, g[esp] + 16);
            g[ebp] = flags.increment(g[ebp], 4, false);
            flags.minus(g[ebp], g[eax], 4);
        } while (flags.sf != flags.of);
    }
    void predict() {
        f.push(0x3f4fc, g[ebx]);
        g[ebx] = f.read(0x3f4fd, 0x4ecc18);
        g[ecx] = f.read(0x3f503, g[ebx] + 0x9c);
        g[edx] = signed_word(g[eax]);
        g[eax] = flags.product(g[eax], cluster_size);
        g[ecx] = flags.right(flags.plus(g[ecx], 31, 4), 5, 4, true);
        g[ecx] = flags.product(g[ecx], g[edx]);
        g[edx] = f.read(0x3f51b, g[ebx] + 0x58);
        g[ecx] = g[edx] + g[ecx]*4;
        g[edx] = f.read(0x3f521, g[ebx] + 0xa0);
        f.push(0x3f527, g[edi]);
        g[eax] += 0x84 + g[edx];
        f.push(0x3f52f, g[eax]);
        g[edi] = 1;
        f.store(0x3f535, g[esp] + 20, g[ecx]);
        call(0x3f539, 0x171440);
        g[eax] = f.read(0x3f53e, g[ebx] + 0x9c);
        g[edx] = flags.logic(0, 4);
        flags.minus(g[eax], g[edx], 4);
        f.store(0x3f548, g[esp] + 8, g[edx]);
        if (!flags.zf && flags.sf == flags.of) {
            f.push(0x3f552, g[ebp]); f.push(0x3f553, g[esi]);
            f.store(0x3f554, g[esp] + 20, g[edx]);
            do {
                g[ecx] = flags.logic(g[edx] & 31, 4);
                g[eax] = flags.shift(1, g[ecx], 4);
                g[ecx] = flags.right(g[edx], 5, 4, true);
                if (flags.logic(f.read(0x3f571, active + g[ecx]*4) & g[eax], 4)) active_cluster();
                g[ecx] = f.read(0x3f61d, g[esp] + 20);
                g[eax] = f.read(0x3f621, g[ebx] + 0x9c);
                g[edx] = flags.increment(g[edx], 4, false);
                g[ecx] = flags.plus(g[ecx], cluster_size, 4);
                flags.minus(g[edx], g[eax], 4);
                f.store(0x3f630, g[esp] + 16, g[edx]);
                f.store(0x3f634, g[esp] + 20, g[ecx]);
            } while (flags.sf != flags.of);
            g[esi] = pop(0x3f63e); g[ebp] = pop(0x3f63f);
        }
        g[edi] = pop(0x3f640); g[ebx] = pop(0x3f641);
    }
    Word run() {
        if constexpr (Entry == 0x1136f0) return animation();
        else if constexpr (Entry == 0x164ab0) return game_state();
        else if constexpr (Entry == 0xae690) { g[eax] = 21; return leave(0xae695, 0); }
        else {
            static_assert(Entry == 0x3f4f0);
            g[esp] = flags.minus(g[esp], 12, 4);
            if (flags.minus(g[eax], none, 4)) predict();
            g[esp] = flags.plus(g[esp], 12, 4);
            return leave(0x3f645, 0);
        }
    }
};

} // namespace halo2::native_update_common::actions
