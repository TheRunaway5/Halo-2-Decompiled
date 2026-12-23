#pragma once
#include "physics/runtime/native_tu15_frame_stores.hpp"
#include "physics/runtime/native_tu15_update_service.hpp"

namespace halo2::native_update_common::actions {

template<Word Entry, class State, class Route>
struct ConstructionService : Service<Entry, State, Route> {
    using Base = Service<Entry, State, Route>;
    using Base::f; using Base::s; using Base::g; using Base::flags; using Base::call;
    using Base::pop; using Base::leave; using Base::tag; using Base::tag_offset;
    using Field = native_frame_stores::Field;
    struct Block { Word count, data; };
    struct Model {
        std::byte header[0x50];
        Block variants;
        std::byte gap[0x20];
        Block markers;
    };
    static_assert(offsetof(Model, markers) == 0x78);
    static constexpr Word model_tag = 0x38;
    static constexpr Word state_offset = 0x342;

    void publish(Word base, std::initializer_list<Field> fields) {
        native_frame_stores::publish(f, base, fields);
    }
    // Publish only consecutive stores. A partial mapping or an active
    // observer must still see the exact original prefix and field widths.
    void defaults() {
        f.store(0xc647c, g[eax] + 0x238, g[ebx]);
        f.store(0xc6482, g[esp] + 20, g[edx]);
        g[edx] = g[eax] + 0x218;
        g[ecx] = g[ebx];
        publish(g[edx], {{0xc648e,0,4,none}, {0xc6490,4,4,none},
                         {0xc6493,8,4,none}, {0xc6496,12,4,none}});
        g[ebp] = flags.logic(0, 4);
        static constexpr Field reset[]{
            {0xc649b,0x214,2,0}, {0xc64a2,0x210,2,0},
            {0xc64a9,0x213,1,none}, {0xc64af,0x212,1,none}, {0xc64b5,0x217,1,none},
            {0xc64bb,0x216,1,none}, {0xc64c1,0x23c,1,none}, {0xc64c7,0x23d,1,none},
            {0xc64cd,0x240,1,none}, {0xc64d3,0x241,1,none},
            {0xc64d9,0x13c,4,none}, {0xc64df,0x140,4,none},
            {0xc64e5,0x12c,4,none}, {0xc64eb,0x130,4,none},
            {0xc64f1,0x1fc,2,none}, {0xc64f8,0x248,4,none}, {0xc64fe,0x24c,4,none},
            {0xc6504,0x2a0,4,none}, {0xc650a,0x2a4,2,none}, {0xc6511,0x2a8,4,none},
            {0xc6517,0x2ac,4,none}, {0xc651d,0x1ec,4,0},
            {0xc6523,0x2c8,2,0}, {0xc652a,0x2ca,2,0}, {0xc6531,0x2cc,4,0},
            {0xc6539,0x2d0,4,none}, {0xc653f,0x2e0,4,none},
            {0xc6545,0x250,4,none}, {0xc654b,0x254,4,none},
            {0xc6551,0x258,1,0}, {0xc6558,0x25a,2,none}, {0xc655f,0x1f4,1,0},
            {0xc6566,0x2d4,4,none}, {0xc656c,0x2ea,2,0}, {0xc6573,0x2ec,4,none},
            {0xc6579,0x1f6,1,none}, {0xc657f,0x1f7,1,none},
            {0xc6585,0x334,4,0}, {0xc658d,0x338,4,0}, {0xc6595,0x1e4,4,0},
            {0xc659d,0x1e8,4,0}, {0xc65a5,0x1c8,4,none}, {0xc65ab,0x1cc,4,none},
            {0xc65b1,0x1d0,4,none}, {0xc65b7,0x1e0,2,0}};
        native_frame_stores::publish(f, g[eax], reset);
        g[edx] = flags.logic(0, 4);
        g[ecx] = g[eax] + 0x2f4;
        do {
            publish(g[ecx] - 4, {{0xc65c6,0,4,none}, {0xc65c9,4,4,0},
                                {0xc65cd,8,4,none}, {0xc65d0,12,4,none}});
            f.store(0xc65d3, g[eax] + 0x330 + g[edx], 0, 1);
            g[edx] = flags.increment(g[edx], 4, false);
            g[ecx] = flags.plus(g[ecx], 16, 4);
            flags.minus(g[edx], 4, 4);
        } while (flags.cf);
    }

    bool allocate() {
        struct Allocation { Word pc, member, bytes, target; };
        constexpr Allocation parts[]{
            {0xc6602, 0x33c, 0x124, 0xc660f},
            {0xc6618, 0x340, 0x58, 0xc6622},
            {0xc662b, 0x344, 0x44, 0xc6635}};
        for (auto part : parts) {
            f.push(part.pc, g[ebp]);
            f.push(part.pc + 1, part.bytes);
            f.push(part.target - 7, part.member);
            g[eax] = g[edi];
            call(part.target, 0xbe3b0);
            if (!flags.logic(g[eax], 1)) return false;
        }
        return true;
    }

    void initialize_parts() {
        g[eax] = f.read(0xc664e, 0x4ecbd0);
        g[ecx] = f.read(0xc6653, g[eax] + 68);
        g[esi] = f.read(0xc6656, g[ecx] + g[esi] + 8);
        g[eax] = signed_word(f.read(0xc665a, g[esi] + 0x346, 2));
        g[eax] = flags.plus(g[eax], g[esi], 4);
        publish(g[eax], {{0xc6663,16,4,g[ebx]}, {0xc6666,20,2,g[ebx]},
                          {0xc666a,24,4,g[ebx]}, {0xc666d,44,4,g[ebx]}});
        g[edx] = signed_word(f.read(0xc6670, g[esi] + 0x33e, 2));
        f.push(0xc6677, g[edi]);
        f.store(0xc6678, g[edx] + g[esi] + 44, g[ebx]);
        call(0xc667c, 0x111940);
        g[eax] = signed_word(f.read(0xc6681, g[esi] + state_offset, 2));
        g[eax] = flags.plus(g[eax], g[esi], 4);
        publish(g[eax], {{0xc668a,0,4,g[ebx]}, {0xc668c,68,4,g[ebx]}});
        g[eax] = f.read(0xc668f, g[esp] + 24);
        g[ecx] = f.read(0xc6693, g[eax] + 12);
        f.push(0xc6696, g[ecx]);
        g[eax] = g[edi];
        call(0xc6699, 0x1175a0);
    }

    void directions() {
        g[eax] = g[esi] + 0x70;
        constexpr Word offsets[]{0x18c, 0x180, 0x168, 0x15c};
        for (Word i = 0; i < 4; ++i) {
            const Word pc = 0xc66a3 + 24*i;
            g[ecx] = g[eax];
            g[ebp] = f.read(pc, g[ecx]);
            g[edx] = g[esi] + offsets[i];
            f.store(pc + 8, g[edx], g[ebp]);
            {
                const Fields source(s.memory, g[ecx] + 4, 8);
                g[ebp] = f.field(pc + 10, source, 0);
                g[ecx] = f.field(pc + 13, source, 4);
            }
            f.store(pc + 16, g[edx] + 4, g[ebp]);
            if (i == 3) g[ebp] = f.read(0xc66fe, g[esp] + 20);
            f.store(i == 3 ? 0xc6702 : pc + 19, g[edx] + 8, g[ecx]);
        }
        g[ecx] = f.read(0xc6705, g[eax]);
        g[edx] = g[esi] + 0x150;
        f.store(0xc670d, g[edx], g[ecx]);
        {
            const Fields source(s.memory, g[eax] + 4, 8);
            g[ecx] = f.field(0xc670f, source, 0);
            g[eax] = f.field(0xc6712, source, 4);
        }
        f.store(0xc6715, g[edx] + 4, g[ecx]);
        f.store(0xc6718, g[edx] + 8, g[eax]);
        f.store(0xc671b, g[esi] + 0x14c, 0x6000086);
    }

    void configure() {
        s.set(eax, f.read(0xc6725, g[ebp] + 0x1b4, 2), 2);
        flags.logic(g[eax], 2);
        if (flags.sf == flags.of) {
            flags.minus(g[eax], 2, 2);
            if (flags.sf != flags.of) {
                flags.minus(f.read(0xc6737, g[ebp] + 0x1b6, 2), 0, 2);
                if (flags.sf == flags.of) {
                    s.set(edx, f.read(0xc6741, g[ebp] + 0x1b6, 1), 1);
                    g[ecx] = signed_word(g[eax]);
                    f.store(0xc674a, g[ecx] + g[esi] + 0x23e, g[edx], 1);
                }
            }
        }
        g[eax] = f.read(0xc6751, g[esi] + 4);
        g[ecx] = f.read(0xc6754, 0x4f3218);
        g[eax] = flags.logic(g[eax] | 0x1000, 4);
        f.store(0xc675f, g[esi] + 4, g[eax]);
        g[eax] = f.read(0xc6762, g[esp] + 24);
        s.set(eax, f.read(0xc6766, g[eax] + 100, 2), 2);
        f.store(0xc676a, g[esi] + 0x138, g[eax], 2);
        if (!flags.minus(f.read(0xc6771, g[ecx] + 8), 1, 4) &&
            (!flags.logic(g[eax], 2) || !flags.minus(g[eax], g[ebx], 2))) {
            s.set(edx, f.read(0xc6781, g[ebp] + 0xc0, 2), 2);
            f.store(0xc6788, g[esi] + 0x138, g[edx], 2);
        }
        f.push(0xc678f, 0); f.push(0xc6791, 0);
        f.push(0xc6793, 0x7000001); f.push(0xc6798, 0x7000101);
        f.push(0xc679d, 0x7000101); f.push(0xc67a2, 0x7000001);
        f.push(0xc67a7, g[edi]);
        g[eax] = 2;
        call(0xc67ad, 0x111b10);
    }

    template<bool Second>
    bool scan() {
        constexpr auto table = Second ? edx : ecx;
        constexpr auto count = Second ? edx : edi;
        constexpr Word key = Second ? 0x90001a3 : 0x80001a2;
        constexpr Word pc = Second ? 0xc6820 : 0xc67e0;
        g[eax] = f.read(Second ? 0xc67fa : 0xc67b2, g[ebp] + model_tag);
        flags.minus(g[eax], g[ebx], 4);
        if constexpr (!Second) g[edx] = g[ebx];
        if (flags.zf) return false;
        g[table] = f.read(Second ? 0xc6801 : 0xc67bb, 0x4f0414);
        g[eax] = tag_offset(g[eax]);
        g[eax] = tag(Second ? 0xc680f : 0xc67c9, g[table], g[eax]);
        g[count] = f.read(Second ? 0xc6813 : 0xc67cd, g[eax] + offsetof(Model, markers));
        g[ecx] = flags.logic(0, 4);
        flags.logic(g[count], 4);
        if (flags.zf || flags.sf != flags.of) return false;
        g[eax] = f.read(Second ? 0xc681c : 0xc67d6, g[eax] + offsetof(Model, markers) + 4);
        // Each entry contributes only its leading identifier. Never
        // retain the view across the first result's publication.
        const Word available = std::min(g[count], Word(44));
        const Fields markers(s.memory, g[eax], (available - 1)*92 + 4);
        do {
            const Word id = g[ecx] < available
                ? f.field(pc, markers, g[eax] - markers.base) : f.read(pc, g[eax]);
            if (!flags.minus(id, key, 4)) {
                g[Second ? ebx : edx] = g[ecx];
                return false;
            }
            g[ecx] = flags.increment(g[ecx], 4, false);
            g[eax] = flags.plus(g[eax], 92, 4);
            flags.minus(g[ecx], g[count], 4);
        } while (flags.sf != flags.of);
        return true;
    }

    Word construct() {
        f.push(0xc6440, g[ebx]);
        g[ebx] = flags.logic(none, 4);
        f.push(0xc6444, g[ebp]);
        s.xmm[0] = _mm_setzero_ps();
        f.push(0xc6448, g[esi]); f.push(0xc6449, g[edi]);
        g[edi] = f.read(0xc644a, g[esp] + 20);
        g[eax] = flags.logic(g[edi] & 0xffff, 4);
        g[esi] = 3*g[eax];
        g[eax] = f.read(0xc6458, 0x4ecbd0);
        g[ecx] = f.read(0xc645d, g[eax] + 68);
        g[esi] = flags.shift(g[esi], 2, 4);
        g[eax] = f.read(0xc6463, g[ecx] + g[esi] + 8);
        g[edx] = f.read(0xc6467, g[eax]);
        g[ecx] = f.read(0xc6469, 0x4f0414);
        g[edx] = tag_offset(g[edx]);
        g[edx] = tag(0xc6478, g[ecx], g[edx]);
        defaults();
        g[eax] = f.read(0xc65e4, 0x4ecbd0);
        g[ecx] = f.read(0xc65e9, g[eax] + 68);
        g[edx] = f.read(0xc65ec, g[ecx] + g[esi] + 8);
        if (!flags.minus(f.read(0xc65f0, g[edx] + 0x12a, 2), g[ebx], 2)) {
            g[edi] = pop(0xc65f9); g[esi] = pop(0xc65fa); g[ebp] = pop(0xc65fb);
            s.set(eax, flags.logic(0, 1), 1);
            return leave(0xc65fe, 12, ebx);
        }
        if (!allocate()) {
            g[ecx] = f.read(0xc663e, g[esp] + 28);
            g[edi] = pop(0xc6642); g[esi] = pop(0xc6643); g[ebp] = pop(0xc6644);
            s.set(eax, flags.logic(0, 1), 1);
            f.store(0xc6647, g[ecx], 1, 1);
            return leave(0xc664a, 12, ebx);
        }
        initialize_parts();
        directions();
        configure();
        scan<false>();
        f.store(0xc67f4, g[esi] + 0x1f6, g[edx], 1);
        const Word pc = scan<true>() ? 0xc6830 : 0xc6841;
        g[edi] = pop(pc);
        f.store(pc + 1, g[esi] + 0x1f7, g[ebx], 1);
        g[esi] = pop(pc + 7); g[ebp] = pop(pc + 8);
        s.set(eax, 1, 1);
        return leave(pc + 11, 12, ebx);
    }

    template<bool Exact>
    void install_variant() {
        constexpr auto selected = Exact ? esi : edx;
        constexpr auto offset = Exact ? ebx : esi;
        constexpr auto unit = Exact ? edi : esi;
        constexpr Word site = Exact ? 0x1176a9 : 0x117644;
        g[selected] = f.read(site, g[ecx] + 52);
        g[offset] = tag_offset(g[selected]);
        g[eax] = tag(site + 14, g[eax], g[offset]);
        g[ebx] = f.read(site + 18, g[eax] + 20);
        g[eax] = f.read(site + 21, 0x4ecbd0);
        g[eax] = f.read(site + 26, g[eax] + 68);
        g[unit] = f.read(site + 29, g[eax] + g[edi] + 8);
        g[eax] = signed_word(f.read(site + 33, g[unit] + state_offset, 2));
        g[eax] = flags.plus(g[eax], g[unit], 4);
        publish(g[eax], {{site + 42,0,4,g[selected]}, {site + 44,4,4,g[ebx]}});
        g[ecx] = f.read(site + 47, g[ecx] + 44);
        if (flags.logic(g[ecx], 4) && flags.minus(g[ecx], none, 4)) {
            if constexpr (!Exact) g[edx] = f.read(0x11767f, g[esp] + 16);
            f.store(Exact ? 0x1176e4 : 0x117683, g[edx] + 8, g[ecx]);
        }
        if constexpr (!Exact) g[edx] = f.read(0x117686, g[esp] + 16);
    }

    Word finish_variant(Word pc) {
        const Fields stack(s.memory, g[esp], 24);
        g[edi] = f.pop(pc, stack); g[esi] = f.pop(pc + 1, stack); g[ebp] = f.pop(pc + 2, stack);
        return f.finish(pc + 6, 8, 4, stack);
    }

    Word select_variant() {
        g[esp] = flags.minus(g[esp], 8, 4);
        f.push(0x1175a3, g[ebp]);
        g[eax] = flags.logic(g[eax] & 0xffff, 4);
        f.push(0x1175a9, g[esi]); f.push(0x1175aa, g[edi]);
        g[edi] = g[eax]*3;
        g[eax] = f.read(0x1175ae, 0x4ecbd0);
        g[ecx] = f.read(0x1175b3, g[eax] + 68);
        g[edi] = flags.shift(g[edi], 2, 4);
        g[eax] = f.read(0x1175b9, g[ecx] + g[edi] + 8);
        g[edx] = signed_word(f.read(0x1175bd, g[eax] + state_offset, 2));
        g[ecx] = tag_offset(f.read(0x1175c4, g[eax]));
        g[edx] = flags.plus(g[edx], g[eax], 4);
        g[eax] = f.read(0x1175d1, 0x4f0414);
        g[ecx] = tag(0x1175d6, g[eax], g[ecx]);
        g[ecx] = tag_offset(f.read(0x1175da, g[ecx] + model_tag));
        g[ebp] = tag(0x1175e6, g[eax], g[ecx]);
        g[ecx] = f.read(0x1175ea, g[ebp] + 0x90);
        f.store(0x1175f0, g[edx], g[ecx]);
        g[ecx] = f.read(0x1175f2, g[ebp] + 0xa0);
        f.store(0x1175f8, g[edx] + 8, g[ecx]);
        g[esi] = f.read(0x1175fb, g[ebp] + offsetof(Model, variants));
        g[ecx] = flags.logic(0, 4);
        flags.minus(g[esi], 0, 4);
        f.store(0x117602, g[esp] + 12, g[edx]);
        f.store(0x117606, g[esp] + 16, 0);
        if (flags.zf || flags.sf != flags.of) return finish_variant(0x1176e8);
        f.push(0x117610, g[ebx]);
        for (;;) {
            g[esi] = f.read(0x117620, g[ebp] + offsetof(Model, variants) + 4);
            g[ecx] = flags.product(g[ecx], 56);
            g[ebx] = f.read(0x117626, g[ecx] + g[esi]);
            g[ecx] = flags.plus(g[ecx], g[esi], 4);
            g[esi] = f.read(0x11762b, g[esp] + 28);
            if (!flags.minus(g[ebx], g[esi], 4) && flags.minus(f.read(0x117633, g[ecx] + 52), none, 4)) {
                install_variant<true>();
                g[ebx] = pop(0x1176e7);
                return finish_variant(0x1176e8);
            }
            if (flags.minus(f.read(0x117639, g[ecx] + 52), none, 4) &&
                !flags.minus(f.read(0x11763f, g[edx]), none, 4)) install_variant<false>();
            g[eax] = f.read(0x11768a, g[esp] + 20);
            g[eax] = flags.increment(g[eax], 4, false);
            g[ecx] = signed_word(g[eax]);
            f.store(0x117692, g[esp] + 20, g[eax]);
            flags.minus(g[ecx], f.read(0x117696, g[ebp] + offsetof(Model, variants)), 4);
            if (flags.sf == flags.of) break;
            g[eax] = f.read(0x117613, 0x4f0414);
        }
        g[ebx] = pop(0x11769f);
        return finish_variant(0x1176a0);
    }

    Word run() {
        if constexpr (Entry == 0xc6440) return construct();
        else { static_assert(Entry == 0x1175a0); return select_variant(); }
    }
};
} // namespace halo2::native_update_common::actions
