#pragma once
#include "physics/runtime/native_tu15_update_shape_base.hpp"

namespace halo2::native_update_common::actions {

// TU1.5 body setup. Each body record contains a four-byte inline array,
// grown by the original allocator when the supplied key is longer.
template<Word Entry, class State, class Route>
struct BodyService : ShapeCalls<Entry, State, Route> {
    using Base = ShapeCalls<Entry, State, Route>;
    using Base::f; using Base::s; using Base::g; using Base::flags; using Base::pop; using Base::leave;
    using Base::call; using Base::indirect; using Base::finish; using Base::aligned_frame;
    using Base::x; using Base::load_vector; using Base::store_vector; using Base::object_offset;
    struct Array { Word data, count, capacity; };
    struct Body {
        std::byte transform[0x40];
        Word source;
        std::uint8_t valid, flags, padding[2];
        Array key;
        std::byte local[4], padding_end[8];
    };
    static_assert(sizeof(Body) == 0x60 && offsetof(Body, key) == 0x48 && offsetof(Body, local) == 0x54);

    void initialize_basis() {
        g[ecx] = g[eax];
        f.push(0x1e09b5, g[esi]);
        g[esi] = f.read(0x1e09b6, g[ecx]);
        g[edx] = g[edi] + 12;
        f.store(0x1e09bb, g[edx], g[esi]);
        g[esi] = f.read(0x1e09bd, g[ecx] + 4);
        f.store(0x1e09c0, g[edx] + 4, g[esi]);
        g[ecx] = f.read(0x1e09c3, g[ecx] + 8);
        g[esi] = f.read(0x1e09c6, g[ebp] + 8);
        f.store(0x1e09c9, g[edx] + 8, g[ecx]);
        g[ecx] = f.read(0x1e09cc, g[eax]);
        g[edx] = g[edi] + 24;
        f.store(0x1e09d1, g[edx], g[ecx]);
        g[ecx] = f.read(0x1e09d3, g[eax] + 4);
        f.store(0x1e09d6, g[edx] + 4, g[ecx]);
        g[eax] = f.read(0x1e09d9, g[eax] + 8);
        g[ecx] = f.read(0x1e09dc, 0x474ce8);
        f.store(0x1e09e2, g[edx] + 8, g[eax]);
        g[eax] = f.read(0x1e09e5, g[ecx]);
        g[edx] = g[edi];
        f.store(0x1e09e9, g[edx], g[eax]);
        g[eax] = f.read(0x1e09eb, g[ecx] + 4);
        f.store(0x1e09ee, g[edx] + 4, g[eax]);
        g[ecx] = f.read(0x1e09f1, g[ecx] + 8);
        x[0] = _mm_setzero_ps();
        f.push(0x1e09f7, 0);
        f.store(0x1e09f9, g[edx] + 8, g[ecx]);
        store_vector(0x1e09fc, g[edi] + 48, x[0]);
        call(0x1e0a00, 0x1d7660);
    }

    void assign_key() {
        g[eax] = f.read(0x1e0a05, g[ebx] + offsetof(Array, capacity));
        g[esi] = f.read(0x1e0a08, g[ebp] + 16);
        g[eax] = flags.logic(g[eax] & 0x7fffffff, 4);
        flags.minus(g[eax], g[esi], 4);
        if (flags.sf != flags.of) {
            f.reached(1);
            g[eax] = flags.plus(g[eax], g[eax], 4);
            flags.minus(g[esi], g[eax], 4);
            f.push(0x1e0a18, 1);
            if (flags.sf == flags.of) g[eax] = g[esi];
            f.push(0x1e0a1d, g[eax]);
            f.push(0x1e0a1e, g[ebx]);
            call(0x1e0a1f, 0x2e31e0);
            g[esp] = flags.plus(g[esp], 12, 4);
        } else f.reached(0);
        s.set(eax, f.read(0x1e0a27, g[ebp] + 20, 1), 1);
        f.store(0x1e0a2a, g[ebx] + offsetof(Array, count), g[esi]);
        flags.logic(g[eax], 1);
        s.set(eax, f.read(0x1e0a2f, g[edi] + offsetof(Body, flags), 1), 1);
        s.set(eax, flags.logic(flags.zf ? g[eax] & 0xfe : g[eax] | 1, 1), 1);
        f.store(0x1e0a3a, g[edi] + offsetof(Body, flags), g[eax], 1);
        g[eax] = flags.logic(0, 4);
        if (!flags.logic(g[esi], 4) || flags.sf != flags.of) return;
        do {
            // Either end may overlap the key metadata.
            g[ecx] = f.read(0x1e0a43, g[ebp] + 12);
            s.set(ecx, f.read(0x1e0a46, g[eax] + g[ecx], 1), 1);
            g[edx] = f.read(0x1e0a49, g[ebx]);
            f.store(0x1e0a4b, g[eax] + g[edx], g[ecx], 1);
            g[eax] = flags.increment(g[eax], 4, false);
            flags.minus(g[eax], g[esi], 4);
        } while (flags.sf != flags.of);
    }

    Word initialize() {
        aligned_frame(8);
        g[eax] = f.read(0x1e0989, g[ebp] + 8);
        f.store(0x1e098c, g[edi] + offsetof(Body, source), g[eax]);
        g[eax] = f.read(0x1e098f, 0x474d04);
        f.store(0x1e0994, g[edi] + offsetof(Body, valid), 0, 1);
        f.store(0x1e0998, g[edi] + offsetof(Body, flags), 0, 1);
        f.store(0x1e099c, g[edi] + 0x4c, 0);
        f.store(0x1e09a3, g[edi] + 0x50, 0x80000004);
        f.push(0x1e09aa, g[ebx]);
        g[ebx] = g[edi] + offsetof(Body, key);
        g[ecx] = g[ebx] + sizeof(Array);
        f.store(0x1e09b1, g[ebx], g[ecx]);
        initialize_basis();
        assign_key();
        g[esi] = pop(0x1e0a53);
        g[eax] = g[edi];
        g[ebx] = pop(0x1e0a56);
        g[esp] = g[ebp];
        return leave(0x1e0a59, 16, ebp);
    }

    void append_record() {
        {
            const Fields array(s.memory, g[ebx], 8);
            g[eax] = f.field(0x1d837c, array, 4);
            g[ecx] = f.field(0x1d837f, array, 0);
        }
        g[edi] = flags.plus(flags.shift(g[eax]*3, 5, 4), g[ecx], 4);
        ++g[eax];
        f.store(0x1d838c, g[ebx] + 4, g[eax]);
        if (flags.zf) return;
        {
            const Fields args(s.memory, g[esp] + 28, 12);
            g[eax] = f.field(0x1d8391, args, 8);
            g[ecx] = f.field(0x1d8395, args, 4);
            g[edx] = f.field(0x1d8399, args, 0);
        }
        f.push(0x1d839d, g[eax]);
        f.push(0x1d839e, g[ecx]);
        f.push(0x1d839f, g[edx]);
        f.push(0x1d83a0, g[esi]);
        call(0x1d83a1, 0x1e0980);
    }

    Word append() {
        f.push(0x1d8330, g[ecx]);
        f.object_table(0x1d8331);
        f.push(0x1d833a, g[ebx]);
        f.push(0x1d833b, g[ebp]);
        g[ebp] = f.read(0x1d833c, g[esp] + 16);
        g[ecx] = f.read(0x1d8340, g[ebp] + 0x74);
        f.push(0x1d8343, g[esi]);
        g[esi] = g[eax];
        g[eax] = object_offset(f.read(0x1d8346, g[ebp] + 8));
        g[eax] = f.body(0x1d8351, g[edx], g[eax]);
        g[edx] = f.read(0x1d8355, g[ebp] + 0x78);
        g[ebx] = g[ebp] + 0x70;
        f.store(0x1d835b, g[esp] + 12, g[eax]);
        g[eax] = f.read(0x1d835f, g[ebx] + 4);
        g[edx] = flags.logic(g[edx] & 0x7fffffff, 4);
        flags.minus(g[eax], g[edx], 4);
        f.push(0x1d836a, g[edi]);
        f.store(0x1d836b, g[esp] + 24, g[ecx]);
        if (flags.zf) {
            f.reached(1);
            f.push(0x1d8371, sizeof(Body));
            f.push(0x1d8373, g[ebx]);
            call(0x1d8374, 0x2e3250);
            g[esp] = flags.plus(g[esp], 8, 4);
        } else f.reached(0);
        append_record();
        g[eax] = f.read(0x1d83a6, g[esp] + 24);
        f.push(0x1d83aa, g[ebp]);
        call(0x1d83ab, 0x1d7260);
        g[eax] = f.read(0x1d83b0, g[esp] + 16);
        g[ecx] = f.read(0x1d83b4, g[eax] + 0xb4);
        f.push(0x1d83ba, g[ecx]);
        call(0x1d83bb, 0x1d7560);
        g[edx] = f.read(0x1d83c0, g[esp] + 24);
        f.push(0x1d83c4, g[edx]);
        call(0x1d83c5, 0x1d75e0);
        g[ecx] = f.read(0x1d83ca, g[esi] + 0x3c);
        g[eax] = f.read(0x1d83cd, g[ecx]);
        indirect(0x1d83cf, 0x1d83d2, g[eax] + 24);
        if (flags.minus(g[eax], 7, 4)) {
            g[ecx] = f.read(0x1d83d7, g[esi] + 0x3c);
            g[edx] = f.read(0x1d83da, g[ecx]);
            indirect(0x1d83dc, 0x1d83df, g[edx] + 24);
            if (flags.minus(g[eax], 6, 4))
                f.store(0x1d83e4, g[ebp] + 4, flags.logic(f.read(0x1d83e4, g[ebp] + 4) | 0x8000, 4));
        }
        return leave(0x1d83eb, 16, edi, esi, ebp, ebx, ecx);
    }

    Word construct() {
        aligned_frame(0);
        f.push(0x31c8b6, none);
        f.push(0x31c8b8, 0x37fa68);
        g[eax] = f.read(0x31c8bd, s.fs_base);
        f.push(0x31c8c3, g[eax]);
        f.store(0x31c8c4, s.fs_base, g[esp]);
        g[esp] = flags.minus(g[esp], 12, 4);
        f.push(0x31c8ce, g[esi]);
        f.push(0x31c8cf, g[edi]);
        g[edi] = f.read(0x31c8d0, g[ebp] + 8);
        g[eax] = f.read(0x31c8d3, g[edi] + 4);
        f.push(0x31c8d6, 2);
        g[esi] = g[ecx];
        f.push(0x31c8da, g[eax]);
        f.store(0x31c8db, g[esp] + 20, g[esi]);
        call(0x31c8df, 0x3153a0);
        g[eax] = flags.logic(0, 4);
        f.store(0x31c8e6, g[esi] + 0x3c, g[eax]);
        f.store(0x31c8e9, g[esi] + 0x40, g[eax]);
        g[ecx] = 0x80000000;
        f.store(0x31c8f1, g[esi] + 0x44, g[ecx]);
        f.store(0x31c8f4, g[esi] + 0x48, g[eax]);
        f.store(0x31c8f7, g[esi] + 0x4c, g[eax]);
        f.store(0x31c8fa, g[esi] + 0x50, g[ecx]);
        f.store(0x31c8fd, g[esi] + 0x2c, g[esi]);
        f.store(0x31c900, g[esi], 0x41e5ac);
        f.store(0x31c906, g[esp] + 28, g[eax]);
        g[eax] = g[esi] + 0x60;
        x[0] = _mm_setzero_ps();
        store_vector(0x31c910, g[eax], x[0]);
        store_vector(0x31c913, g[eax] + 16, x[0]);
        g[ecx] = 0x7149f2ca;
        f.store(0x31c91c, g[eax] + 12, g[ecx]);
        f.store(0x31c91f, g[eax] + 28, g[ecx]);
        g[ecx] = f.read(0x31c922, g[edi]);
        f.store(0x31c924, g[esi] + 0x28, g[ecx]);
        f.store(0x31c927, g[esi] + 0x14, g[eax]);
        g[ecx] = f.read(0x31c92a, g[esi] + 12);
        g[edx] = f.read(0x31c92d, g[ecx]);
        indirect(0x31c92f, 0x31c932, g[edx] + 20);
        g[ecx] = f.read(0x31c932, g[esp] + 20);
        f.store(0x31c936, g[esi] + 0x54, g[eax]);
        for (Word i = 0; i < 4; ++i) {
            const Word pc = 0x31c939 + 11*i;
            x[0] = load_vector(pc, g[edi] + 0x20 + 16*i);
            store_vector(pc + 4, g[esi] + 0x80 + 16*i, x[0]);
        }
        g[edi] = pop(0x31c965);
        g[eax] = g[esi];
        f.store(0x31c968, s.fs_base, g[ecx]);
        return finish(0x31c96f, 4);
    }

    Word run() {
        if constexpr (Entry == 0x1e0980) return initialize();
        if constexpr (Entry == 0x1d8330) return append();
        if constexpr (Entry == 0x31c8b0) return construct();
    }
};
} // namespace halo2::native_update_common::actions
