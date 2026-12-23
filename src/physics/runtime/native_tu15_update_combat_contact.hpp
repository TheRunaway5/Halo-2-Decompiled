#pragma once
#include "physics/runtime/native_tu15_update_shape_base.hpp"

namespace halo2::native_update_common::actions {

template<Word Entry, class State, class Route>
struct CombatContact : ShapeCalls<Entry, State, Route> {
    using Base = ShapeCalls<Entry, State, Route>;
    using Base::f; using Base::s; using Base::g; using Base::flags;
    using Base::call; using Base::pop; using Base::leave;
    using Base::indirect; using Base::aligned_frame; using Base::x; using Base::load_vector; using Base::store_vector;

    static constexpr Word type_slot = 20, pairs_offset = 0x218c;
    static constexpr Word handler = 0x37e898, collector = 0x41ca30;

    // Bind the two current shape types after transforming the input.
    // A call may replace either object, its methods or the pair table.
    Word query() {
        aligned_frame(0x78);
        f.push(0x2f6eb9, g[esi]);
        g[esi] = f.read(0x2f6eba, g[ebp]+8);
        {
            const Fields request(s.memory, g[esi], 12);
            g[eax] = f.field(0x2f6ebd, request, 8);
            x[0] = load_vector(0x2f6ec0, g[eax]);
            g[ecx] = f.field(0x2f6ec3, request, 8);
            f.push(0x2f6ec6, g[edi]);
            g[edi] = f.field(0x2f6ec7, request, 0);
            store_vector(0x2f6ec9, g[esp]+32, x[0]);
            x[0] = load_vector(0x2f6ece, g[eax]+16);
        }
        g[eax] = g[edi]+16;
        g[ecx] = flags.plus(g[ecx], 32, 4);
        f.push(0x2f6ed8, g[eax]);
        f.push(0x2f6ed9, g[ecx]);
        g[ecx] = g[esp]+0x48;
        store_vector(0x2f6ede, g[esp]+0x38, x[0]);
        call(0x2f6ee3, 0x2e44d0);

        f.store(0x2f6ee8, g[esp]+28, g[esi]);
        g[edx] = g[esp]+32;
        f.store(0x2f6ef0, g[esp]+24, g[edx]);
        g[ecx] = f.read(0x2f6ef4, g[edi]+12);
        g[eax] = f.read(0x2f6ef7, g[esi]+4);
        f.store(0x2f6efa, g[esp]+20, g[eax]);
        f.store(0x2f6efe, g[esp]+16, g[ecx]);
        g[edx] = f.read(0x2f6f02, g[ecx]);
        indirect(0x2f6f04, 0x2f6f07, g[edx]+type_slot);
        g[edi] = f.read(0x2f6f07, g[ebp]+12);
        g[ecx] = f.read(0x2f6f0a, g[edi]);
        g[esi] = g[eax];
        g[eax] = f.read(0x2f6f0e, g[ecx]);
        indirect(0x2f6f10, 0x2f6f13, g[eax]+type_slot);
        {
            const Fields args(s.memory, g[ebp]+16, 8);
            g[edx] = f.field(0x2f6f13, args, 4);
            g[esi] = flags.plus(flags.shift(g[esi], 5, 4), g[eax], 4);
            g[eax] = f.field(0x2f6f1b, args, 0);
        }
        g[ecx] = f.read(0x2f6f1e, g[eax]);
        f.push(0x2f6f20, g[edx]);
        f.push(0x2f6f21, g[eax]);
        g[eax] = g[esp]+24;
        f.push(0x2f6f26, g[edi]);
        f.push(0x2f6f27, g[eax]);
        indirect(0x2f6f28, 0x2f6f2f, g[ecx]+pairs_offset+4*g[esi]);
        g[esp] = flags.plus(g[esp], 16, 4);
        g[edi] = pop(0x2f6f32);
        return Base::finish(0x2f6f33, 0);
    }

    // The collector is local to the query. The exception-chain link
    // remains visible until the child returns successfully.
    Word closest() {
        f.push(0x2f7130, none);
        f.push(0x2f7132, handler);
        g[eax] = f.read(0x2f7137, s.fs_base);
        f.push(0x2f713d, g[eax]);
        f.store(0x2f713e, s.fs_base, g[esp]);
        g[esp] = flags.minus(g[esp], 12, 4);
        const Word local = g[esp];
        {
            const Fields args(s.memory, local+28, 16);
            g[eax] = f.field(0x2f7148, args, 12);
            f.store(0x2f714c, local+4, 0x7f7fffffu);
            f.store(0x2f7154, local, collector);
            f.store(0x2f715b, local+8, g[eax]);
            g[edx] = f.field(0x2f715f, args, 8);
            g[eax] = f.field(0x2f7163, args, 0);
            g[ecx] = local;
            f.push(0x2f716a, g[ecx]);
            g[ecx] = f.field(0x2f716b, args, 4);
        }
        f.push(0x2f716f, g[edx]);
        f.push(0x2f7170, g[eax]);
        f.push(0x2f7171, g[ecx]);
        f.store(0x2f7172, local+20, 0);
        call(0x2f717a, 0x2f6eb0);
        g[ecx] = f.read(0x2f717f, g[esp]+28);
        f.store(0x2f7183, s.fs_base, g[ecx]);
        g[esp] = flags.plus(g[esp], 40, 4);
        return leave(0x2f718d, 0);
    }

    Word run() {
        if constexpr (Entry == 0x2f6eb0) return query();
        if constexpr (Entry == 0x2f7130) return closest();
    }
};
} // namespace halo2::native_update_common::actions
