#pragma once
#include "physics/runtime/native_tu15_update_shape_base.hpp"

namespace halo2::native_update_common::actions {

// TU1.5 bounds, shape construction and retained shape references.
template<Word Entry, class State, class Route>
struct ShapeService : ShapeCalls<Entry, State, Route> {
    using Base = ShapeCalls<Entry, State, Route>;
    using Base::f; using Base::s; using Base::g; using Base::flags; using Base::pop; using Base::leave;
    using Base::call; using Base::indirect; using Base::finish; using Base::aligned_frame;
    using Base::x; using Base::load_vector; using Base::store_vector; using Base::bounds_slot;
    using typename Base::Bounds;

    void merge_bounds() {
        g[ecx] = f.read(0x3061a0, g[edi] + 12);
        g[ecx] = f.read(0x3061a3, g[ecx] + g[ebx]*8);
        g[edx] = f.read(0x3061a6, g[ecx]);
        g[eax] = g[esp] + 16;
        f.push(0x3061ac, g[eax]);
        g[eax] = f.read(0x3061ad, g[ebp] + 12);
        f.push(0x3061b0, g[eax]);
        g[eax] = f.read(0x3061b1, g[ebp] + 8);
        f.push(0x3061b4, g[eax]);
        indirect(0x3061b5, 0x3061b8, g[edx] + bounds_slot);
        x[0] = load_vector(0x3061b8, g[esp] + 16);
        x[1] = load_vector(0x3061bd, g[esi]);
        x[1] = _mm_min_ps(x[1], x[0]);
        x[0] = load_vector(0x3061c3, g[esp] + 32);
        store_vector(0x3061c8, g[esi], x[1]);
        x[1] = load_vector(0x3061cb, g[esi] + offsetof(Bounds, upper));
        x[1] = _mm_max_ps(x[1], x[0]);
        store_vector(0x3061d2, g[esi] + offsetof(Bounds, upper), x[1]);
    }
    Word collection_bounds() {
        aligned_frame(0x24);
        f.push(0x306179, g[ebx]);
        f.push(0x30617a, g[esi]);
        g[esi] = f.read(0x30617b, g[ebp] + 16);
        f.push(0x30617e, g[edi]);
        g[edi] = g[ecx];
        // TU1.5 always asks for the first bounds, even if the count
        // subsequently read from the collection is zero.
        g[eax] = f.read(0x306181, g[edi] + 12);
        g[ecx] = f.read(0x306184, g[eax]);
        g[eax] = f.read(0x306186, g[ebp] + 12);
        g[edx] = f.read(0x306189, g[ecx]);
        f.push(0x30618b, g[esi]);
        f.push(0x30618c, g[eax]);
        g[eax] = f.read(0x30618d, g[ebp] + 8);
        f.push(0x306190, g[eax]);
        indirect(0x306191, 0x306194, g[edx] + bounds_slot);
        g[eax] = f.read(0x306194, g[edi] + 16);
        g[ebx] = 1;
        flags.minus(g[eax], g[ebx], 4);
        if (!flags.zf && flags.sf == flags.of) {
            f.reached(1);
            do {
                merge_bounds();
                g[eax] = f.read(0x3061d6, g[edi] + 16);
                g[ebx] = flags.increment(g[ebx], 4, false);
                flags.minus(g[ebx], g[eax], 4);
            } while (flags.sf != flags.of);
        } else f.reached(0);
        {
            const Fields saved(s.memory, g[esp], 12);
            g[edi] = f.pop(0x3061de, saved);
            g[esi] = f.pop(0x3061df, saved);
            g[ebx] = f.pop(0x3061e0, saved);
        }
        g[esp] = g[ebp];
        return leave(0x3061e3, 12, ebp);
    }

    Word transformed_bounds() {
        aligned_frame(0x4c);
        f.push(0x2e8879, g[esi]);
        g[esi] = g[ecx];
        g[ecx] = f.read(0x2e887c, g[ebp] + 8);
        g[eax] = g[esi] + 16;
        f.push(0x2e8882, g[eax]);
        f.push(0x2e8883, g[ecx]);
        g[ecx] = g[esp] + 24;
        call(0x2e8888, 0x2e44d0);
        g[eax] = f.read(0x2e888d, g[ebp] + 16);
        g[ecx] = f.read(0x2e8890, g[esi] + 12);
        g[edx] = f.read(0x2e8893, g[ecx]);
        f.push(0x2e8895, g[eax]);
        g[eax] = f.read(0x2e8896, g[ebp] + 12);
        f.push(0x2e8899, g[eax]);
        g[eax] = g[esp] + 24;
        f.push(0x2e889e, g[eax]);
        indirect(0x2e889f, 0x2e88a2, g[edx] + bounds_slot);
        return finish(0x2e88a2, 12);
    }

    Word squared_radius() {
        aligned_frame(0x2c);
        f.push(0x31e769, g[esi]);
        g[esi] = g[ecx];
        g[ecx] = f.read(0x31e76c, g[ebp] + 8);
        if (!flags.logic(g[ecx], 4)) {
            f.reached(0);
            f.store(0x31e7de, g[esi] + 8, 0xbf800000);
            s.fp.push(fp::ext(fp::f(f.read(0x31e7e5, g[esi] + 8))));
            return finish(0x31e7e8, 4);
        }
        f.reached(1);
        g[eax] = f.read(0x31e773, g[ecx]);
        g[edx] = g[esp] + 16;
        f.push(0x31e779, g[edx]);
        f.push(0x31e77a, 0);
        f.push(0x31e77c, 0x46e400);
        indirect(0x31e781, 0x31e784, g[eax] + bounds_slot);
        x[1] = load_vector(0x31e784, g[esp] + 16);
        x[2] = load_vector(0x31e789, g[esp] + 32);
        x[2] = native_packed_sse::subtract(x[2], x[1]);
        f.store(0x31e791, g[esp] + 12, 0x3f000000);
        x[0] = f.scalar(0x31e799, g[esp] + 12);
        x[1] = native_packed_sse::broadcast<0>(x[0]);
        x[0] = native_packed_sse::multiply(x[1], x[2]);
        x[0] = native_packed_sse::multiply(x[0], x[0]);
        x[1] = native_packed_sse::broadcast<1>(x[0]);
        x[2] = x[0];
        x[1] = add_ss(x[1], x[0]);
        x[2] = native_packed_sse::broadcast<2>(x[0]);
        g[eax] = g[esp] + 12;
        x[2] = add_ss(x[2], x[1]);
        f.write_scalar(0x31e7c9, g[eax], x[2]);
        g[ecx] = f.read(0x31e7cd, g[esp] + 12);
        f.store(0x31e7d1, g[esi] + 8, g[ecx]);
        s.fp.push(fp::ext(fp::f(f.read(0x31e7d4, g[esi] + 8))));
        return finish(0x31e7d7, 4);
    }

    Word construct() {
        aligned_frame(0);
        f.push(0x31e826, none);
        f.push(0x31e828, 0x37fc08);
        g[eax] = f.read(0x31e82d, s.fs_base);
        f.push(0x31e833, g[eax]);
        f.store(0x31e834, s.fs_base, g[esp]);
        g[esp] = flags.minus(g[esp], 16, 4);
        f.push(0x31e83e, g[esi]);
        g[esi] = g[ecx];
        f.store(0x31e841, g[esp] + 12, g[esi]);
        f.store(0x31e845, g[esi] + 6, 1, 2);
        f.store(0x31e84b, g[esi], 0x41eb6c);
        f.store(0x31e851, g[esi] + 0x50, 0x3c23d70a);
        f.store(0x31e858, g[esi] + 0x54, 0x3ba3d70a);
        f.store(0x31e85f, g[esi] + 0x58, 0x3dcccccd);
        f.store(0x31e866, g[esi] + 0x5c, 0x3e4ccccd);
        f.store(0x31e86d, g[esp] + 8, 0x7f7fffff);
        x[0] = native_packed_sse::broadcast<0>(f.scalar(0x31e875, g[esp] + 8));
        store_vector(0x31e87f, g[esi] + 16, x[0]);
        store_vector(0x31e883, g[esi] + 48, x[0]);
        x[0] = _mm_setzero_ps();
        store_vector(0x31e88a, g[esi] + 32, x[0]);
        g[eax] = 0x3f800000;
        f.store(0x31e893, g[esi] + 44, g[eax]);
        store_vector(0x31e896, g[esi] + 64, x[0]);
        f.store(0x31e89a, g[esi] + 76, g[eax]);
        g[eax] = f.read(0x31e89d, g[ebp] + 8);
        g[ecx] = f.read(0x31e8a0, g[eax] + 12);
        f.push(0x31e8a3, g[ecx]);
        g[ecx] = g[esi];
        f.store(0x31e8a6, g[esp] + 32, 0);
        call(0x31e8ae, 0x31e760);
        f.position(0x31e8b3);
        s.fp.pop();
        g[ecx] = f.read(0x31e8b5, g[esp] + 20);
        g[eax] = g[esi];
        f.store(0x31e8bb, s.fs_base, g[ecx]);
        return finish(0x31e8c2, 4);
    }

    void locate() {
        if (!flags.zf && flags.sf == flags.of) {
            g[edx] = f.read(0x315115, g[esi] + 0x80);
            const Word count = g[ecx] <= 1024 ? g[ecx] : 1;
            const Fields pointers(s.memory, g[edx], 4 * count);
            do {
                if (!flags.minus(f.field(0x315120, pointers, g[edx] - pointers.base), g[ebx], 4)) {
                    g[edi] = g[eax];
                    return;
                }
                g[eax] = flags.increment(g[eax], 4, false);
                g[edx] = flags.plus(g[edx], 4, 4);
                flags.minus(g[eax], g[ecx], 4);
            } while (flags.sf != flags.of);
        }
        g[edi] = flags.logic(none, 4);
    }

    Word remove_shape() {
        f.push(0x315100, g[ebx]);
        g[ebx] = f.read(0x315101, g[esp] + 8);
        f.push(0x315105, g[esi]);
        g[esi] = g[ecx];
        g[ecx] = f.read(0x315108, g[esi] + 0x84);
        g[eax] = flags.logic(0, 4);
        flags.logic(g[ecx], 4);
        f.push(0x315112, g[edi]);
        locate();
        f.push(0x31512f, g[ecx]);
        g[eax] = g[esp];
        flags.logic(g[edi], 4);
        s.set(ecx, flags.sf == flags.of, 1);
        f.store(0x315137, g[eax], g[ecx], 1);
        f.push(0x315139, g[ebx]);
        g[ecx] = g[esi];
        call(0x31513c, 0x314fe0);
        flags.logic(g[edi], 4);
        f.reached(flags.sf);
        if (flags.sf == flags.of) {
            g[eax] = flags.increment(f.read(0x315145, g[esi] + 0x84), 4, true);
            f.store(0x31514c, g[esi] + 0x84, g[eax]);
            g[esi] = f.read(0x315152, g[esi] + 0x80);
            g[edx] = f.read(0x315158, g[esi] + g[eax]*4);
            f.store(0x31515b, g[esi] + g[edi]*4, g[edx]);
        }
        return leave(0x31515e, 4, edi, esi, ebx);
    }

    Word replace() {
        f.push(0x1e10a0, g[ebx]);
        g[ebx] = f.read(0x1e10a1, g[esp] + 8);
        flags.logic(g[ebx], 4);
        f.push(0x1e10a7, g[esi]);
        f.push(0x1e10a8, g[edi]);
        g[edi] = g[ecx];
        if (!flags.zf)
            f.store(0x1e10ad, g[ebx] + 6, flags.increment(f.read(0x1e10ad, g[ebx] + 6, 2), 2, false), 2);
        g[esi] = f.read(0x1e10b1, g[edi] + 0x54);
        if (flags.logic(g[esi], 4)) {
            f.store(0x1e10b8, g[esi] + 6, flags.increment(f.read(0x1e10b8, g[esi] + 6, 2), 2, true), 2);
            if (!flags.minus(f.read(0x1e10bc, g[esi] + 6, 2), 0, 2)) {
                f.push(0x1e10c3, g[esi]);
                call(0x1e10c4, 0x283450);
                g[esp] = flags.plus(g[esp], 4, 4);
                if (flags.logic(g[eax], 1)) {
                    f.reached(1);
                    f.store(0x1e10d0, g[esi] + 6, 1, 2);
                    f.store(0x1e10d6, g[edi] + 0x54, g[ebx]);
                    return leave(0x1e10d9, 4, edi, esi, ebx);
                }
                f.reached(2);
                g[eax] = f.read(0x1e10df, g[esi]);
                f.push(0x1e10e1, 1);
                g[ecx] = g[esi];
                indirect(0x1e10e5, 0x1e10e7, g[eax]);
            }
        }
        f.store(0x1e10e7, g[edi] + 0x54, g[ebx]);
        return leave(0x1e10ea, 4, edi, esi, ebx);
    }

    Word run() {
        if constexpr (Entry == 0x306170) return collection_bounds();
        if constexpr (Entry == 0x31e820) return construct();
        if constexpr (Entry == 0x31e760) return squared_radius();
        if constexpr (Entry == 0x315100) return remove_shape();
        if constexpr (Entry == 0x1e10a0) return replace();
        if constexpr (Entry == 0x2e8870) return transformed_bounds();
    }
};
} // namespace halo2::native_update_common::actions
