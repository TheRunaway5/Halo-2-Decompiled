#pragma once
#include "physics/runtime/native_tu15_update_shape_base.hpp"

namespace halo2::native_update_common::actions {

// Construct the cluster's body from its resolved shape and transform.
// The original allocation class, reference ownership and release order
// are part of the handoff to the body constructor.
template<Word Entry, class State, class Route>
struct AssemblyService : ShapeCalls<Entry, State, Route> {
    using Base = ShapeCalls<Entry, State, Route>;
    using Base::f; using Base::s; using Base::g; using Base::flags; using Base::pop; using Base::leave;
    using Base::x; using Base::load_vector; using Base::store_vector; using Base::call;
    using Base::indirect; using Base::aligned_frame;
    static constexpr Word allocator = 0x48c938, descriptor = 32, shape = 36, center = 0xb0;
    static constexpr Word transform = 44, group = 48;

    void setup() {
        aligned_frame(0x124);
        f.push(0x1df38c, g[ebx]);
        g[ebx] = f.read(0x1df38d, g[ebp] + 32);
        f.push(0x1df390, g[esi]);
        f.push(0x1df391, g[edi]);
        g[edi] = g[eax];
        g[esi] = flags.logic(f.read(0x1df394, g[edi] + 8) & 0xffff, 4);
        g[ecx] = g[esp] + descriptor;
        g[esi] = flags.increment(g[esi], 4, false);
        call(0x1df3a2, 0x31b3e0);
        g[eax] = f.read(0x1df3a7, g[ebp] + transform);
        f.push(0x1df3aa, g[eax]);
        g[ecx] = g[esp] + 20;
        call(0x1df3af, 0x2e4350);
        g[eax] = f.read(0x1df3b4, g[edi] + 8);
        g[edx] = f.read(0x1df3b7, moves::object::globals::object_headers);
        g[eax] = flags.logic(g[eax] & 0xffff, 4);
        g[ecx] = g[eax]*3;
        g[eax] = f.read(0x1df3c5, g[edx] + 68);
        g[ecx] = f.body(0x1df3c8, g[eax], g[ecx]);
        s.set(edx, f.read(0x1df3cc, g[ecx] + 0xc0, 1), 1);
        s.set(edx, flags.right(g[edx] & 255, 5, 1, false), 1);
        if (flags.logic(g[edx] & 1, 1)) f.store(0x1df3da, g[ebp] + 40, 7);
        if (!flags.minus(f.read(0x1df3e1, g[ebp] + group), 10, 4)) g[esi] = 0x802;
        g[ecx] = g[esp] + 16;
        call(0x1df3f0, 0x1e1010);
    }

    void describe() {
        g[eax] = f.read(0x1df3f5, g[ebp] + 20);
        x[0] = load_vector(0x1df3f8, g[eax]);
        {
            const Fields args(s.memory, g[ebp] + 8, 48);
            s.set(eax, f.template field<1>(0x1df3fb, args, 44), 1);
            g[ecx] = f.field(0x1df3fe, args, 0);
            s.set(edx, f.template field<1>(0x1df401, args, 32), 1);
        }
        store_vector(0x1df404, g[esp] + center, x[0]);
        x[0] = f.scalar(0x1df40c, g[ebp] + 24);
        f.write_scalar(0x1df411, g[esp] + 0xcc, x[0]);
        x[0] = f.scalar(0x1df41a, g[ebp] + 28);
        f.write_scalar(0x1df41f, g[esp] + 0xd0, x[0]);
        x[0] = load_vector(0x1df428, g[ebx]);
        store_vector(0x1df42b, g[esp] + 0x80, x[0]);
        x[0] = load_vector(0x1df433, g[ebx] + 16);
        store_vector(0x1df437, g[esp] + 0x90, x[0]);
        x[0] = load_vector(0x1df43f, g[ebx] + 32);
        g[ebx] = f.read(0x1df443, g[ebp] + transform);
        store_vector(0x1df446, g[esp] + 0xa0, x[0]);
        x[0] = f.scalar(0x1df44e, g[ebp] + 36);
        f.write_scalar(0x1df453, g[esp] + 0xc0, x[0]);
        x[0] = load_vector(0x1df45c, g[ebx] + 48);
        store_vector(0x1df460, g[esp] + 64, x[0]);
        x[0] = load_vector(0x1df465, g[esp] + 16);
        flags.logic(g[eax], 1);
        f.store(0x1df46c, g[esp] + shape, g[ecx]);
        f.store(0x1df470, g[esp] + 0xd4, g[edx], 1);
        store_vector(0x1df477, g[esp] + 80, x[0]);
        g[eax] = 2;
        if (flags.zf) g[eax] = f.read(0x1df483, g[ebp] + group);
        x[0] = f.scalar(0x1df486, g[ebp] + 56);
        g[esi] = flags.logic(flags.shift(g[esi], 16, 4) | g[eax], 4);
        s.set(eax, f.read(0x1df490, g[ebp] + 16, 1), 1);
        flags.logic(g[eax], 1);
        f.write_scalar(0x1df495, g[esp] + 0xc4, x[0]);
        x[0] = f.scalar(0x1df49e, g[ebp] + 60);
        f.store(0x1df4a3, g[esp] + descriptor, g[esi]);
        f.write_scalar(0x1df4a7, g[esp] + 0xc8, x[0]);
    }
    void unwrap() {
        if (flags.zf) {
            g[eax] = f.read(0x1df4b2, g[ecx]);
            indirect(0x1df4b4, 0x1df4b7, g[eax] + 20);
            flags.minus(g[eax], 19, 4);
            g[ecx] = f.read(0x1df4ba, g[esp] + shape);
            if (flags.zf) {
                f.reached(0);
                g[ecx] = f.read(0x1df4c0, g[ecx] + 12);
                f.store(0x1df4c3, g[esp] + shape, g[ecx]);
            }
        }
        s.set(eax, f.read(0x1df4c7, g[ebp] + 12, 1), 1);
        if (!flags.logic(g[eax], 1)) return;
        g[edx] = f.read(0x1df4d2, g[ecx]);
        indirect(0x1df4d4, 0x1df4d7, g[edx] + 20);
        if (flags.minus(g[eax], 21, 4)) return;
        f.reached(1);
        g[eax] = f.read(0x1df4dc, g[esp] + shape);
        g[ecx] = f.read(0x1df4e0, g[eax] + 12);
        g[esi] = g[eax] + 16;
        f.push(0x1df4e6, g[esi]);
        f.store(0x1df4e7, g[esp] + 40, g[ecx]);
        f.push(0x1df4eb, g[ebx]);
        g[ecx] = g[esp] + 0xf8;
        call(0x1df4f3, 0x2e44d0);
        x[0] = load_vector(0x1df4f8, g[esp] + 0x120);
        g[edx] = g[esp] + 0xf0;
        f.push(0x1df507, g[edx]);
        g[ecx] = g[esp] + 84;
        store_vector(0x1df50c, g[esp] + 68, x[0]);
        call(0x1df511, 0x2e4350);
        g[ecx] = g[esp] + 80;
        call(0x1df51a, 0x1e1010);
        f.store(0x1df51f, g[edi] + 4, flags.logic(f.read(0x1df51f, g[edi] + 4) | 0x40, 4));
        g[edi] = flags.plus(g[edi], 48, 4);
        f.push(0x1df526, g[esi]);
        g[ecx] = g[edi];
        call(0x1df529, 0x2e4470);
        g[eax] = g[esp] + center;
        f.push(0x1df535, g[eax]);
        f.push(0x1df536, g[edi]);
        g[ecx] = g[esp] + 0xe8;
        call(0x1df53e, 0x2e4690);
        x[0] = load_vector(0x1df543, g[esp] + 0xe0);
        store_vector(0x1df54b, g[esp] + center, x[0]);
    }

    Word assemble() {
        setup();
        describe();
        unwrap();
        g[ecx] = f.read(0x1df553, allocator);
        g[edx] = f.read(0x1df559, g[ecx]);
        f.push(0x1df55b, 40);
        f.push(0x1df55d, 160);
        indirect(0x1df562, 0x1df565, g[edx] + 16);
        g[ecx] = g[esp] + descriptor;
        f.push(0x1df569, g[ecx]);
        g[ecx] = g[eax];
        f.store(0x1df56c, g[eax] + 4, 160, 2);
        call(0x1df572, 0x31bc40);
        g[esi] = g[eax];
        g[eax] = f.read(0x1df579, g[esp] + 52);
        flags.logic(g[eax], 4);
        if (!flags.sf) {
            f.reached(2);
            g[ecx] = f.read(0x1df581, allocator);
            g[edx] = f.read(0x1df587, g[ecx]);
            g[eax] = flags.logic(g[eax] & 0x7fffffff, 4);
            f.push(0x1df58e, 18);
            g[eax] = flags.shift(g[eax], 3, 4);
            f.push(0x1df593, g[eax]);
            g[eax] = f.read(0x1df594, g[esp] + 52);
            f.push(0x1df598, g[eax]);
            indirect(0x1df599, 0x1df59c, g[edx] + 20);
        }
        const Fields saved(s.memory, g[esp], 12);
        g[edi] = f.pop(0x1df59c, saved);
        g[eax] = g[esi];
        g[esi] = f.pop(0x1df59f, saved);
        g[ebx] = f.pop(0x1df5a0, saved);
        g[esp] = g[ebp];
        return leave(0x1df5a3, 56, ebp);
    }
    Word material() {
        g[esp] = flags.minus(g[esp], 20, 4);
        g[ecx] = f.read(0x1df643, allocator);
        g[eax] = f.read(0x1df649, g[ecx]);
        f.push(0x1df64b, g[esi]);
        f.push(0x1df64c, 34);
        f.push(0x1df64e, 64);
        indirect(0x1df650, 0x1df653, g[eax] + 16);
        g[ecx] = f.read(0x1df653, g[esp] + 28);
        f.push(0x1df657, fp::u(10.f));
        f.push(0x1df65c, g[ecx]);
        f.push(0x1df65d, g[edi]);
        g[ecx] = g[eax];
        f.store(0x1df660, g[eax] + 4, 64, 2);
        call(0x1df666, 0x2e6030);
        g[ecx] = g[esp] + 4;
        g[esi] = g[eax];
        call(0x1df671, 0x2e60a0);
        x[0] = f.scalar(0x1df676, g[esp] + 32);
        g[edx] = g[esp] + 4;
        f.write_scalar(0x1df680, g[esp] + 16, x[0]);
        x[0] = mul_ss(x[0], f.scalar(0x1df686, 0x46a130));
        f.push(0x1df68e, g[edx]);
        g[ecx] = g[esi];
        f.store(0x1df691, g[esp] + 16, g[edi]);
        f.write_scalar(0x1df695, g[esp] + 24, x[0]);
        call(0x1df69b, 0x2e5d60);
        g[eax] = g[esi];
        g[esi] = pop(0x1df6a2);
        return f.finish(0x1df6a6, 20, 8, Fields(s.memory, g[esp] + 20, 4));
    }

    void choose_node() {
        f.push(0x1ded9c, g[esi]);
        g[esi] = f.read(0x1ded9d, g[ecx] + 112);
        g[esi] = flags.plus(g[esi], 72, 4);
        do {
            g[eax] = f.read(0x1deda3, g[esi] + 4);
            flags.logic(g[eax], 4);
            if (!flags.zf && flags.sf == flags.of) {
                g[eax] = f.read(0x1dedaa, g[esi]);
                g[eax] = tick::sx8(f.read(0x1dedac, g[eax], 1));
                g[edx] = f.read(0x1dedaf, g[edi] + 72);
                g[eax] = flags.shift(g[eax]*9, 4, 4);
                g[eax] = flags.plus(g[eax], f.read(0x1dedb8, g[edx] + 60), 4);
                s.set(edx, f.read(0x1dedbb, g[eax], 2), 2);
                if (!flags.minus(g[edx], none, 2)) {
                    f.reached(0);
                    f.store(0x1dede7, g[ecx] + 24, g[ebx], 1);
                    s.set(eax, f.read(0x1dedea, g[eax], 1), 1);
                    f.store(0x1dedec, g[ecx] + 25, g[eax], 1);
                    break;
                }
                g[edx] = signed_word(g[edx]);
                flags.minus(g[edx], f.read(0x1dedc7, g[esp] + 12), 4);
                if (flags.sf != flags.of) {
                    f.store(0x1dedcd, g[ecx] + 24, g[ebx], 1);
                    g[eax] = signed_word(f.read(0x1dedd0, g[eax], 2));
                    f.store(0x1dedd3, g[esp] + 12, g[eax]);
                    f.store(0x1dedd7, g[ecx] + 25, g[eax], 1);
                }
            }
            g[eax] = f.read(0x1dedda, g[ecx] + 116);
            g[ebx] = flags.increment(g[ebx], 4, false);
            g[esi] = flags.plus(g[esi], 96, 4);
            flags.minus(g[ebx], g[eax], 4);
        } while (flags.sf != flags.of);
        g[esi] = pop(0x1dedef);
    }
    Word attach() {
        f.push(0x1ded80, g[ecx]);
        f.push(0x1ded81, g[ebx]);
        f.push(0x1ded82, g[ebp]);
        g[ebp] = f.read(0x1ded83, g[ecx] + 116);
        g[ebx] = flags.logic(0, 4);
        flags.logic(g[ebp], 4);
        f.store(0x1ded8a, g[ecx] + 24, 0xff, 1);
        f.store(0x1ded8e, g[ecx] + 25, 0xff, 1);
        f.store(0x1ded92, g[esp] + 8, 0x7fffffff);
        if (!flags.zf && flags.sf == flags.of) choose_node();
        flags.minus(g[ebp], 1, 4);
        g[ebp] = pop(0x1dedf3);
        g[ebx] = pop(0x1dedf4);
        const bool single = flags.zf && !flags.minus(f.read(0x1dedf7, g[ecx] + 25, 1), 255, 1);
        f.reached(single ? 1 : 2);
        const Word pc = single ? 0x1dedfd : 0x1dee11;
        g[eax] = f.read(pc, g[ecx] + 4);
        f.push(pc + 3, g[edi]);
        g[eax] = flags.logic(single ? g[eax] | 0x200 : g[eax] & ~0x200u, 4);
        f.push(pc + 9, g[ecx]);
        f.store(pc + 10, g[ecx] + 4, g[eax]);
        call(pc + 13, 0x1dfa80);
        return leave(pc + 18, 0, ecx);
    }
    Word run() {
        if constexpr (Entry == 0x1df380) return assemble();
        else if constexpr (Entry == 0x1df640) return material();
        else { static_assert(Entry == 0x1ded80); return attach(); }
    }
};
} // namespace halo2::native_update_common::actions
