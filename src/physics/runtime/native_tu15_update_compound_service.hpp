#pragma once
#include "physics/runtime/native_tu15_update_shape_base.hpp"

namespace halo2::native_update_common::actions {

// Convert a shape to a compound, preserving nested transforms. A temporary
// shape stays owned until the aggregate accepts its full child list.
template<Word Entry, class State, class Route>
struct CompoundService : ShapeCalls<Entry, State, Route> {
    static_assert(Entry == 0x1df6b0);
    using Base = ShapeCalls<Entry, State, Route>;
    using Base::f; using Base::s; using Base::g; using Base::flags; using Base::leave;
    using Base::x; using Base::load_vector; using Base::store_vector; using Base::call;
    using Base::indirect; using Base::aligned_frame;
    static constexpr Word allocator = 0x48c938, count = 20, context = 24;
    static constexpr Word wrapper = 28, scale = 32, key = 36, children = 48;
    static constexpr Word unchanged = 17, transformed = 21;

    bool begin() {
        aligned_frame(0x1a4);
        f.push(0x1df6bc, g[ebx]);
        g[ebx] = f.read(0x1df6bd, g[ebp] + 8);
        f.push(0x1df6c0, g[esi]);
        f.push(0x1df6c1, g[edi]);
        f.store(0x1df6c2, g[esp] + context, g[ecx]);
        f.push(0x1df6c6, g[ebx]);
        g[ecx] = g[esp] + 44;
        g[edx] = g[esp] + 48;
        call(0x1df6cf, 0x185910);
        g[eax] = f.read(0x1df6d4, 0x51df54);
        g[ecx] = signed_word(f.read(0x1df6d9, g[eax] + 2, 2));
        x[0] = f.scalar(0x1df6dd, g[esp] + 40);
        x[0] = mul_ss(x[0], f.scalar(0x1df6e3, g[ebp] + 16));
        x[0] = mul_ss(x[0], f.scalar(0x1df6e8, 0x46a0cc));
        x[0] = add_ss(x[0], f.scalar(0x1df6f0, 0x48b874));
        g[edx] = f.read(0x1df6f8, g[ebx]);
        x[1] = _mm_cvtsi32_ss(x[1], std::bit_cast<std::int32_t>(g[ecx]));
        x[0] = mul_ss(x[0], x[1]);
        g[ecx] = g[ebx];
        f.write_scalar(0x1df704, g[esp] + scale, x[0]);
        indirect(0x1df70a, 0x1df70d, g[edx] + 20);
        if (!flags.minus(g[eax], 2, 4)) return true;
        flags.minus(g[eax], 9, 4);
        if (flags.zf || flags.sf != flags.of) return false;
        flags.minus(g[eax], 11, 4);
        return flags.zf || flags.sf != flags.of;
    }
    Word finish(Word pc) {
        const Fields saved(s.memory, g[esp], 12);
        g[edi] = f.pop(pc, saved);
        g[esi] = f.pop(pc + 1, saved);
        g[ebx] = f.pop(pc + 2, saved);
        g[esp] = g[ebp];
        return leave(pc + 5, 12, ebp);
    }
    void transform(Word pc, Word from, Word to) {
        for (Word row = 0; row < 4; ++row) {
            x[0] = load_vector(pc + row*8, from + 16 + 16*row);
            store_vector(pc + row*8 + 4, to + 16 + 16*row, x[0]);
        }
    }
    bool unreferenced(Word pc, Word object) {
        const Word refs = flags.increment(f.read(pc, object + 6, 2), 2, true);
        f.store(pc, object + 6, refs, 2);
        return !flags.minus(f.read(pc + 4, object + 6, 2), 0, 2);
    }
    bool retained(Word pc, Word object) {
        f.push(pc, object);
        call(pc + 1, 0x283450);
        g[esp] = flags.plus(g[esp], 4, 4);
        return flags.logic(g[eax], 1) != 0;
    }
    void destroy(Word pc, Word object, unsigned reg) {
        g[reg] = f.read(pc, object);
        f.push(pc + 2, 1);
        g[ecx] = object;
        indirect(pc + 6, pc + 8, g[reg]);
    }
    void wrap_material() {
        f.reached(0);
        g[ecx] = f.read(0x1df78b, g[esp] + scale);
        g[edx] = f.read(0x1df78f, g[ebp] + 12);
        g[edi] = f.read(0x1df792, g[esi] + 12);
        f.push(0x1df795, g[ecx]);
        f.push(0x1df796, g[edx]);
        call(0x1df797, 0x1df640);
        g[ecx] = f.read(0x1df79c, allocator);
        f.push(0x1df7a2, 34);
        g[edi] = g[eax];
        g[eax] = f.read(0x1df7a6, g[ecx]);
        f.push(0x1df7a8, 80);
        indirect(0x1df7aa, 0x1df7ad, g[eax] + 16);
        if (flags.logic(g[eax], 4)) {
            f.push(0x1df7b1, g[edi]);
            g[ecx] = g[eax];
            call(0x1df7b4, 0x2e88b0);
            f.store(0x1df7b9, g[esp] + wrapper, g[eax]);
        } else {
            f.store(0x1df7bf, g[esp] + wrapper, 0);
            g[eax] = f.read(0x1df7c7, g[esp] + wrapper);
        }
        transform(0x1df7cb, g[esi], g[eax]);
        if (unreferenced(0x1df7eb, g[edi])) {
            if (retained(0x1df7f6, g[edi])) {
                g[ecx] = f.read(0x1df803, g[esp] + count);
                g[eax] = f.read(0x1df807, g[esp] + wrapper);
                f.store(0x1df80b, g[edi] + 6, 1, 2);
                f.store(0x1df811, g[esp] + children + g[ecx]*4, g[eax]);
                g[edi] = g[ecx];
                return;
            }
            destroy(0x1df81c, g[edi], edx);
            g[eax] = f.read(0x1df824, g[esp] + wrapper);
        }
        g[ecx] = f.read(0x1df828, g[esp] + count);
        f.store(0x1df82c, g[esp] + children + g[ecx]*4, g[eax]);
        g[edi] = g[ecx];
    }

    void wrap_nested() {
        f.reached(1);
        {
            const Fields args(s.memory, g[ebp] + 12, 8);
            g[edx] = f.field(0x1df837, args, 4);
            g[ecx] = f.field(0x1df83a, args, 0);
        }
        g[eax] = f.read(0x1df83d, g[esi] + 12);
        f.push(0x1df840, g[edx]);
        f.push(0x1df841, g[ecx]);
        g[ecx] = f.read(0x1df842, g[esp] + 32);
        f.push(0x1df846, g[eax]);
        call(0x1df847, 0x1df6b0);
        g[ecx] = f.read(0x1df84c, allocator);
        g[edx] = f.read(0x1df852, g[ecx]);
        f.push(0x1df854, 34);
        f.push(0x1df856, 80);
        g[edi] = g[eax];
        indirect(0x1df85a, 0x1df85d, g[edx] + 16);
        if (flags.logic(g[eax], 4)) {
            f.push(0x1df861, g[edi]);
            g[ecx] = g[eax];
            call(0x1df864, 0x2e88b0);
            g[ebx] = g[eax];
        } else g[ebx] = flags.logic(0, 4);
        transform(0x1df86f, g[esi], g[ebx]);
        if (unreferenced(0x1df88f, g[edi])) {
            if (retained(0x1df89a, g[edi])) {
                g[ecx] = f.read(0x1df8a7, g[esp] + count);
                f.store(0x1df8ab, g[edi] + 6, 1, 2);
                f.store(0x1df8b1, g[esp] + children + g[ecx]*4, g[ebx]);
                g[ebx] = f.read(0x1df8b5, g[ebp] + 8);
                g[edi] = g[ecx];
                return;
            }
            destroy(0x1df8bc, g[edi], eax);
        }
        g[ecx] = f.read(0x1df8c4, g[esp] + count);
        f.store(0x1df8c8, g[esp] + children + g[ecx]*4, g[ebx]);
        g[ebx] = f.read(0x1df8cc, g[ebp] + 8);
        g[edi] = g[ecx];
    }

    void add_child() {
        g[edx] = f.read(0x1df744, g[ebx]);
        g[ecx] = g[esp] + 0xb0;
        f.push(0x1df74d, g[ecx]);
        f.push(0x1df74e, g[eax]);
        g[ecx] = g[ebx];
        indirect(0x1df751, 0x1df754, g[edx] + 52);
        g[esi] = g[eax];
        g[edx] = f.read(0x1df756, g[esi]);
        g[ecx] = g[esi];
        indirect(0x1df75a, 0x1df75d, g[edx] + 20);
        if (!flags.minus(g[eax], unchanged, 4)) {
            f.store(0x1df762, g[esp] + children + g[edi]*4, g[esi]);
            return;
        }
        g[eax] = f.read(0x1df76b, g[esi]);
        g[ecx] = g[esi];
        indirect(0x1df76f, 0x1df772, g[eax] + 20);
        if (!flags.minus(g[eax], transformed, 4)) {
            g[ecx] = f.read(0x1df77b, g[esi] + 12);
            call(0x1df77e, 0x185020);
            if (flags.logic(g[eax], 1)) wrap_material();
            else wrap_nested();
            return;
        }
        g[ecx] = g[esi];
        call(0x1df8d5, 0x185020);
        flags.logic(g[eax], 1);
        g[eax] = f.read(0x1df8dc, g[ebp] + 12);
        if (!flags.zf) {
            f.reached(2);
            g[edx] = f.read(0x1df8e1, g[esp] + scale);
            f.push(0x1df8e5, g[edx]);
            f.push(0x1df8e6, g[eax]);
            g[edi] = g[esi];
            call(0x1df8e9, 0x1df640);
            g[ecx] = f.read(0x1df8ee, g[esp] + count);
            f.store(0x1df8f2, g[esp] + children + g[ecx]*4, g[eax]);
            g[edi] = g[ecx];
        } else {
            f.reached(3);
            g[edx] = f.read(0x1df8fa, g[ebp] + 16);
            g[ecx] = f.read(0x1df8fd, g[esp] + context);
            f.push(0x1df901, g[edx]);
            f.push(0x1df902, g[eax]);
            f.push(0x1df903, g[esi]);
            call(0x1df904, 0x1df6b0);
            f.store(0x1df909, g[esp] + children + g[edi]*4, g[eax]);
        }
    }
    void enumerate() {
        g[eax] = f.read(0x1df724, g[ebx]);
        g[edi] = flags.logic(0, 4);
        g[ecx] = g[ebx];
        f.store(0x1df72a, g[esp] + count, g[edi]);
        indirect(0x1df72e, 0x1df731, g[eax] + 44);
        flags.minus(g[eax], none, 4);
        f.store(0x1df734, g[esp] + key, g[eax]);
        while (!flags.zf) {
            add_child();
            g[eax] = f.read(0x1df90d, g[esp] + key);
            g[edx] = f.read(0x1df911, g[ebx]);
            g[edi] = flags.increment(g[edi], 4, false);
            f.push(0x1df914, g[eax]);
            g[ecx] = g[ebx];
            f.store(0x1df917, g[esp] + 24, g[edi]);
            indirect(0x1df91b, 0x1df91e, g[edx] + 48);
            flags.minus(g[eax], none, 4);
            f.store(0x1df921, g[esp] + key, g[eax]);
            if (!flags.zf) g[eax] = f.read(0x1df740, g[esp] + key);
        }
    }
    void release() {
        g[ecx] = f.read(0x1df960, g[esp] + children + g[ebx]*4);
        g[edx] = f.read(0x1df964, g[ecx]);
        indirect(0x1df966, 0x1df969, g[edx] + 20);
        if (!flags.minus(g[eax], unchanged, 4)) return;
        g[esi] = f.read(0x1df96e, g[esp] + children + g[ebx]*4);
        if (!unreferenced(0x1df972, g[esi])) return;
        if (retained(0x1df97d, g[esi])) f.store(0x1df98a, g[esi] + 6, 1, 2);
        else destroy(0x1df992, g[esi], eax);
    }
    Word combine() {
        g[ecx] = f.read(0x1df92b, allocator);
        g[edx] = f.read(0x1df931, g[ecx]);
        f.push(0x1df933, 34);
        f.push(0x1df935, 56);
        indirect(0x1df937, 0x1df93a, g[edx] + 16);
        f.push(0x1df93a, g[edi]);
        g[ecx] = g[esp] + 52;
        f.push(0x1df93f, g[ecx]);
        g[ecx] = g[eax];
        f.store(0x1df942, g[eax] + 4, 56, 2);
        call(0x1df948, 0x306370);
        g[ebx] = flags.logic(0, 4);
        flags.logic(g[edi], 4);
        f.store(0x1df951, g[esp] + context, g[eax]);
        if (flags.zf || flags.sf != flags.of) return finish(0x1dfa73);
        do {
            release();
            g[ebx] = flags.increment(g[ebx], 4, false);
            flags.minus(g[ebx], g[edi], 4);
        } while (flags.sf != flags.of);
        g[eax] = f.read(0x1df99f, g[esp] + context);
        return finish(0x1df9a3);
    }
    Word single() {
        g[edx] = f.read(0x1df9ac, g[ebx]);
        g[ecx] = g[ebx];
        indirect(0x1df9b0, 0x1df9b3, g[edx] + 20);
        if (!flags.minus(g[eax], unchanged, 4)) {
            f.reached(4);
            g[eax] = g[ebx];
            return finish(0x1df9ba);
        }
        g[eax] = f.read(0x1df9c3, g[ebx]);
        g[ecx] = g[ebx];
        indirect(0x1df9c7, 0x1df9ca, g[eax] + 20);
        if (flags.minus(g[eax], transformed, 4)) {
            f.reached(5);
            g[eax] = f.read(0x1dfa63, g[esp] + scale);
            g[ecx] = f.read(0x1dfa67, g[ebp] + 12);
            f.push(0x1dfa6a, g[eax]);
            f.push(0x1dfa6b, g[ecx]);
            g[edi] = g[ebx];
            call(0x1dfa6e, 0x1df640);
            return finish(0x1dfa73);
        }
        f.reached(6);
        g[ecx] = f.read(0x1df9d3, g[esp] + scale);
        g[edx] = f.read(0x1df9d7, g[ebp] + 12);
        g[edi] = f.read(0x1df9da, g[ebx] + 12);
        f.push(0x1df9dd, g[ecx]);
        f.push(0x1df9de, g[edx]);
        call(0x1df9df, 0x1df640);
        g[ecx] = f.read(0x1df9e4, allocator);
        f.push(0x1df9ea, 34);
        g[esi] = g[eax];
        g[eax] = f.read(0x1df9ee, g[ecx]);
        f.push(0x1df9f0, 80);
        indirect(0x1df9f2, 0x1df9f5, g[eax] + 16);
        if (flags.logic(g[eax], 4)) {
            f.push(0x1df9f9, g[esi]);
            g[ecx] = g[eax];
            call(0x1df9fc, 0x2e88b0);
            g[edi] = g[eax];
        } else g[edi] = flags.logic(0, 4);
        transform(0x1dfa07, g[ebx], g[edi]);
        if (unreferenced(0x1dfa27, g[esi])) {
            if (retained(0x1dfa32, g[esi])) {
                f.store(0x1dfa3f, g[esi] + 6, 1, 2);
                g[eax] = g[edi];
                return finish(0x1dfa47);
            }
            destroy(0x1dfa50, g[esi], edx);
        }
        g[eax] = g[edi];
        return finish(0x1dfa5a);
    }
    Word run() {
        if (!begin()) return single();
        enumerate();
        return combine();
    }
};
} // namespace halo2::native_update_common::actions
