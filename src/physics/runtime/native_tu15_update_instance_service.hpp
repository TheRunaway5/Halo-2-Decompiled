#pragma once
#include "physics/runtime/native_tu15_update_shape_base.hpp"

namespace halo2::native_update_common::actions {

// 1DE170. Resolve up to 64 parts. A single part retains its shape and
// inertia. Multiple parts contribute to an aggregate with per-node
// transforms; the original owner controls allocation and references.
template<Word Entry, class State, class Route>
struct InstanceService : ShapeCalls<Entry, State, Route> {
    static_assert(Entry == 0x1de170);
    using Base = ShapeCalls<Entry, State, Route>;
    using Base::f; using Base::s; using Base::g; using Base::flags; using Base::pop; using Base::leave;
    using Base::x; using Base::load_vector; using Base::store_vector; using Base::call;
    using Base::indirect; using Base::aligned_frame; using Base::tag; using Base::tag_offset;

    struct Part {
        std::uint16_t node;
        std::byte reserved[0x16];
        std::uint8_t flags;
        std::byte pad[5];
        std::uint16_t material;
        std::byte payload[24];
        Word shape, mass;
        std::byte center[16], inertia[48], tail[14];
        std::uint8_t options, padding;
    };
    static_assert(sizeof(Part) == 0x90 && offsetof(Part, shape) == 0x38 && offsetof(Part, options) == 0x8e);
    static constexpr Word allocator = 0x48c938, one = 0x46a0d0;
    static constexpr Word types = 0x10, indices = 0x14, count = 0x18;
    static constexpr Word mass = 0x28, center = 0x2c, inertia = 0x30, material = 0x38;
    static constexpr Word collection = 0x160, records = 0x14, marked = 0x20;

    void collect() {
        g[ecx] = g[esp] + 0x260;
        f.push(0x1de195, g[ecx]);
        f.store(0x1de196, g[ebx], 0);
        f.push(0x1de19c, g[esi]);
        f.store(0x1de19d, g[edi], 0, 1);
        f.push(0x1de1a0, g[edx]);
        f.store(0x1de1a1, g[eax], 0, 1);
        call(0x1de1a4, 0x1de810);
        {
            const Fields args(s.memory, g[ebp], 0x28);
            g[eax] = f.field(0x1de1a9, args, 0x24);
            g[ecx] = f.field(0x1de1ac, args, indices);
            g[edx] = f.field(0x1de1af, args, 0x1c);
        }
        f.push(0x1de1b2, g[edi]);
        f.push(0x1de1b3, g[eax]);
        g[eax] = f.read(0x1de1b4, g[ebp] + 32);
        f.push(0x1de1b7, 64);
        f.push(0x1de1b9, g[ebx]);
        f.push(0x1de1ba, g[ecx]);
        g[ecx] = f.read(0x1de1bb, g[ebp] + types);
        f.push(0x1de1be, g[eax]);
        f.push(0x1de1bf, none);
        f.push(0x1de1c1, g[eax]);
        f.push(0x1de1c2, g[edx]);
        g[eax] = g[esp] + 0x284;
        f.push(0x1de1ca, g[eax]);
        f.push(0x1de1cb, g[ecx]);
        g[ecx] = f.read(0x1de1cc, g[ebp] + 8);
        f.push(0x1de1cf, g[esi]);
        call(0x1de1d0, 0x1de8e0);
        g[edi] = f.read(0x1de1d5, g[ebx]);
        flags.logic(g[edi], 4);
    }

    void classify() {
        g[edx] = f.read(0x1de1df, g[ebp] + indices);
        g[eax] = tick::sx8(f.read(0x1de1e2, g[edx], 1));
        g[ecx] = f.read(0x1de1e5, g[ebp] + types);
        s.set(ecx, f.read(0x1de1e8, g[eax] + g[ecx], 1), 1);
        if (flags.minus(g[ecx], 7, 1)) {
            flags.minus(g[ecx], 6, 1);
            f.store(0x1de1f3, g[esp] + 14, 0, 1);
        }
        if (flags.zf) f.store(0x1de1fa, g[esp] + 14, 1, 1);
    }

    void single() {
        g[edx] = f.read(0x1de204, g[esi] + 0x48);
        g[ecx] = f.read(0x1de207, g[edx] + 0x3c);
        g[edx] = f.read(0x1de20a, g[ebp] + mass);
        g[eax] = flags.plus(flags.shift(g[eax] * 9, 4, 4), g[ecx], 4);
        g[ecx] = f.read(0x1de215, g[eax] + offsetof(Part, mass));
        f.store(0x1de218, g[edx], g[ecx]);
        x[0] = load_vector(0x1de21a, g[eax] + offsetof(Part, center));
        g[ecx] = f.read(0x1de21e, g[ebp] + center);
        store_vector(0x1de221, g[ecx], x[0]);
        x[0] = load_vector(0x1de224, g[eax] + offsetof(Part, inertia));
        g[ecx] = f.read(0x1de228, g[ebp] + inertia);
        store_vector(0x1de22b, g[ecx], x[0]);
        x[0] = load_vector(0x1de22e, g[eax] + 0x60);
        store_vector(0x1de232, g[ecx] + 16, x[0]);
        x[0] = load_vector(0x1de236, g[eax] + 0x70);
        store_vector(0x1de23a, g[ecx] + 32, x[0]);
        g[edx] = signed_word(f.read(0x1de23e, g[eax] + offsetof(Part, material), 2));
        g[ecx] = f.read(0x1de242, g[ebp] + material);
        f.store(0x1de245, g[ecx], g[edx]);
        g[edx] = flags.logic(0, 4);
        {
            const Fields part(s.memory, g[eax], sizeof(Part));
            s.set(edx, f.template field<1>(0x1de249, part, offsetof(Part, flags)), 1);
            g[edx] = flags.logic(flags.right(g[edx], 2, 4, false) & g[edi], 4);
            g[edi] = f.field(0x1de251, part, offsetof(Part, shape));
        }
        retain(0x1de254, g[edi]);
        flags.logic(f.read(0x1de258, g[eax] + offsetof(Part, options), 1) & 1, 1);
        f.store(0x1de25f, g[esp] + marked, g[edx]);
        if (!flags.zf) {
            g[eax] = f.read(0x1de269, g[ebp] + 0x40);
            f.store(0x1de26c, g[eax], 1, 1);
        }
    }
    void retain(Word pc, Word shape) {
        f.store(pc, shape + 6, flags.increment(f.read(pc, shape + 6, 2), 2, false), 2);
    }

    void root_shape() {
        g[ecx] = f.read(0x1de274, g[esi] + 0x48);
        g[edx] = f.read(0x1de277, g[ecx] + 0x3c);
        g[ecx] = f.read(0x1de27a, moves::animation::globals::tag_instances);
        g[edi] = flags.plus(flags.shift(g[eax]*9, 4, 4), g[edx], 4);
        g[edx] = f.read(0x1de288, g[esi] + 0x44);
        g[eax] = tag_offset(f.read(0x1de28b, g[edx] + 4));
        g[ecx] = tag(0x1de296, g[ecx], g[eax]);
        s.set(eax, f.read(0x1de29a, g[edi], 2), 2);
        flags.minus(g[eax], 0xffff, 2);
        f.store(0x1de2a1, g[esp] + 0x2c, g[ecx]);
        if (!flags.zf) {
            g[eax] = signed_word(g[eax]);
            g[edx] = g[eax]*3;
            g[eax] = f.read(0x1de2ad, g[ecx] + 0x4c);
            g[edx] = flags.shift(g[edx], 5, 4);
            g[ecx] = 40 + g[edx] + g[eax];
            f.store(0x1de2b7, g[esp] + 40, g[ecx]);
        } else {
            g[edx] = f.read(0x1de2bd, 0x474d30);
            f.store(0x1de2c3, g[esp] + 40, g[edx]);
        }
        s.set(eax, f.read(0x1de2c7, g[esp] + 14, 1), 1);
        flags.logic(g[eax], 1);
        g[ecx] = f.read(0x1de2cd, g[edi] + offsetof(Part, shape));
        f.store(0x1de2d0, g[esp] + collection, g[ecx]);
        if (flags.zf) {
            g[eax] = f.read(0x1de2d9, g[ecx]);
            indirect(0x1de2db, 0x1de2de, g[eax] + 20);
            flags.minus(g[eax], 19, 4);
            g[ecx] = f.read(0x1de2e1, g[esp] + collection);
            if (flags.zf) {
                g[ecx] = f.read(0x1de2ea, g[ecx] + 12);
                f.store(0x1de2ed, g[esp] + collection, g[ecx]);
            }
        }
        retain(0x1de2f4, g[ecx]);
        if (flags.logic(f.read(0x1de2f8, g[edi] + offsetof(Part, options), 1) & 1, 1)) {
            g[edx] = f.read(0x1de301, g[ebp] + 0x40);
            f.store(0x1de304, g[edx], 1, 1);
        }
    }

    void allocate_parts() {
        g[esi] = f.read(0x1de307, g[ebx]);
        g[ecx] = f.read(0x1de309, allocator);
        g[eax] = f.read(0x1de30f, g[ecx]);
        g[edx] = g[esi] * 9;
        f.push(0x1de314, 18);
        g[edx] = flags.shift(g[edx], 4, 4);
        f.push(0x1de319, g[edx]);
        indirect(0x1de31a, 0x1de31d, g[eax] + 16);
        x[2] = _mm_setzero_ps();
        f.store(0x1de320, g[esp] + records, g[eax]);
        x[1] = f.scalar(0x1de324, one);
        f.store(0x1de32c, g[esp] + 24, g[esi]);
        f.store(0x1de330, g[esp] + 28, g[esi]);
        f.write_scalar(0x1de334, g[esp] + 0xd0, x[2]);
        f.write_scalar(0x1de33d, g[esp] + 0xd4, x[2]);
        g[eax] = flags.plus(g[eax], 0x50, 4);
        x[0] = _mm_setzero_ps();
        for (Word row = 0; row < 4; ++row)
            store_vector(0x1de34c + row*8, g[esp] + 0xe0 + row*16, x[0]);
        store_vector(0x1de36c, g[eax], x[0]);
        store_vector(0x1de36f, g[eax] + 16, x[0]);
        store_vector(0x1de373, g[eax] + 32, x[0]);
        f.write_scalar(0x1de377, g[eax], x[1]);
        f.write_scalar(0x1de37b, g[eax] + 20, x[1]);
        f.write_scalar(0x1de380, g[eax] + 40, x[1]);
        store_vector(0x1de385, g[eax] + 48, x[0]);
    }

    void copy_root() {
        g[eax] = f.read(0x1de389, g[esp] + records);
        f.write_scalar(0x1de38d, g[eax], x[2]);
        g[ecx] = f.read(0x1de391, g[edi] + offsetof(Part, mass));
        g[edx] = f.read(0x1de394, g[esp] + records);
        f.store(0x1de398, g[edx] + 4, g[ecx]);
        x[2] = load_vector(0x1de39b, g[edi] + offsetof(Part, center));
        g[eax] = f.read(0x1de39f, g[esp] + records);
        g[edx] = f.read(0x1de3a3, g[ebp] + material);
        store_vector(0x1de3a6, g[eax] + 16, x[2]);
        g[eax] = f.read(0x1de3aa, g[esp] + records);
        x[2] = load_vector(0x1de3ae, g[edi] + offsetof(Part, inertia));
        g[eax] = flags.plus(g[eax], 32, 4);
        store_vector(0x1de3b5, g[eax], x[2]);
        x[2] = load_vector(0x1de3b8, g[edi] + 0x60);
        store_vector(0x1de3bc, g[eax] + 16, x[2]);
        x[2] = load_vector(0x1de3c0, g[edi] + 0x70);
        store_vector(0x1de3c4, g[eax] + 32, x[2]);
        g[ecx] = signed_word(f.read(0x1de3c8, g[edi] + offsetof(Part, material), 2));
        g[eax] = flags.logic(0, 4);
        f.store(0x1de3ce, g[edx], g[ecx]);
        s.set(eax, f.read(0x1de3d0, g[edi] + offsetof(Part, flags), 1), 1);
        g[edx] = 1;
        store_vector(0x1de3d8, g[esp] + 0x70, x[0]);
        f.store(0x1de3dd, g[esp] + 36, g[edx]);
        g[eax] = flags.logic(flags.right(g[eax], 2, 4, false) & 1, 4);
        f.store(0x1de3e7, g[esp] + marked, g[eax]);
    }

    void relative_transform() {
        g[edx] = f.read(0x1de437, g[esp] + 44);
        g[eax] = signed_word(g[eax]);
        g[ecx] = g[eax] * 3;
        g[eax] = f.read(0x1de441, g[edx] + 0x4c);
        g[ecx] = flags.shift(g[ecx], 5, 4);
        g[ecx] += g[eax] + 40;
        g[eax] = g[esp] + 0x12c;
        call(0x1de452, 0x144090);
        g[ecx] = g[esp] + 0x9c;
        f.push(0x1de45e, g[ecx]);
        g[ecx] = f.read(0x1de45f, g[esp] + 44);
        g[edx] = g[esp] + 0x130;
        call(0x1de46a, 0x145560);
        // Expand the 3-word rows into 16-byte vectors. Do not overwrite
        // the next unread source row if the matrix aliases frame storage.
        {
            const Fields matrix(s.memory, g[esp] + 0xa0, 16);
            x[1] = _mm_set_ss(fp::f(f.field(0x1de46f, matrix, 12)));
            x[0] = _mm_set_ss(fp::f(f.field(0x1de478, matrix, 0)));
        }
        f.write_scalar(0x1de481, g[esp] + 0x40, x[1]);
        for (Word lane = 0; lane < 4; ++lane) {
            x[1] = f.scalar(0x1de487 + lane*15, g[esp] + 0xb0 + lane*4);
            f.write_scalar(0x1de490 + lane*15, g[esp] + (lane < 2 ? 0x44 : 0x48) + lane*4, x[1]);
        }
        x[1] = f.scalar(0x1de4c3, g[esp] + 0xc0);
        f.write_scalar(0x1de4cc, g[esp] + 0x30, x[0]);
        x[0] = f.scalar(0x1de4d2, g[esp] + 0xa4);
        f.write_scalar(0x1de4db, g[esp] + 0x58, x[1]);
        x[1] = f.scalar(0x1de4e1, g[esp] + 0xc4);
        f.write_scalar(0x1de4ea, g[esp] + 0x34, x[0]);
        x[0] = f.scalar(0x1de4f0, g[esp] + 0xa8);
        f.write_scalar(0x1de4f9, g[esp] + 0x80, x[1]);
        x[1] = f.scalar(0x1de502, g[esp] + 0xc8);
        f.write_scalar(0x1de50b, g[esp] + 0x38, x[0]);
        x[0] = _mm_setzero_ps();
        f.write_scalar(0x1de514, g[esp] + 0x84, x[1]);
        x[1] = f.scalar(0x1de51d, g[esp] + 0xcc);
        f.write_scalar(0x1de526, g[esp] + 0x3c, x[0]);
        f.write_scalar(0x1de52c, g[esp] + 0x4c, x[0]);
        f.write_scalar(0x1de532, g[esp] + 0x5c, x[0]);
        f.write_scalar(0x1de538, g[esp] + 0x88, x[1]);
        f.write_scalar(0x1de541, g[esp] + 0x8c, x[0]);
        x[0] = load_vector(0x1de54a, g[esp] + 0x80);
        store_vector(0x1de552, g[esp] + 0x60, x[0]);
        g[edx] = f.read(0x1de557, g[ebx]);
        g[ecx] = g[ebx];
        indirect(0x1de55b, 0x1de55e, g[edx] + 20);
        if (!flags.minus(g[eax], 21, 4)) {
            g[eax] = g[ebx] + 16;
            f.push(0x1de566, g[eax]);
            g[ecx] = g[esp] + 0x34;
            call(0x1de56b, 0x2e4650);
            g[ebx] = f.read(0x1de570, g[ebx] + 12);
        }
        x[0] = load_vector(0x1de573, g[esp] + 0x70);
    }
    void identity() {
        for (Word row = 0; row < 3; ++row)
            store_vector(0x1de5b9 + row*5, g[esp] + 0x30 + row*16, x[0]);
        f.write_scalar(0x1de5c8, g[esp] + 0x30, x[1]);
        f.write_scalar(0x1de5ce, g[esp] + 0x44, x[1]);
        f.write_scalar(0x1de5d4, g[esp] + 0x58, x[1]);
        store_vector(0x1de5da, g[esp] + 0x60, x[0]);
    }

    void transform_shape() {
        g[ecx] = f.read(0x1de59c, allocator);
        g[eax] = f.read(0x1de5a2, g[ecx]);
        f.push(0x1de5a4, 34);
        f.push(0x1de5a6, 0x50);
        indirect(0x1de5a8, 0x1de5ab, g[eax] + 16);
        if (flags.logic(g[eax], 4)) {
            f.push(0x1de5af, g[ebx]);
            g[ecx] = g[eax];
            call(0x1de5b2, 0x2e88b0);
        } else g[eax] = flags.logic(0, 4);
        // Stores are still attempted after a null allocator result.
        for (Word row = 0; row < 4; ++row) {
            x[0] = load_vector(0x1de5e3 + row*9, g[esp] + 0x30 + row*16);
            store_vector(0x1de5e8 + row*9, g[eax] + 16 + row*16, x[0]);
        }
        x[0] = load_vector(0x1de607, g[esp] + 0x70);
        g[ebx] = g[eax];
    }

    void child_shape() {
        g[ecx] = f.read(0x1de405, g[ebp] + indices);
        g[esi] = tick::sx8(f.read(0x1de408, g[edx] + g[ecx], 1));
        g[edx] = f.read(0x1de40c, g[ebp] + 12);
        g[eax] = f.read(0x1de40f, g[edx] + 0x48);
        g[edx] = f.read(0x1de412, g[eax] + 0x3c);
        g[esi] = flags.shift(g[esi]*9, 4, 4);
        {
            const Fields part(s.memory, g[esi] + g[edx], sizeof(Part));
            s.set(eax, f.template field<2>(0x1de41b, part, offsetof(Part, node)), 2);
            g[ebx] = f.field(0x1de41f, part, offsetof(Part, shape));
        }
        g[esi] = flags.plus(g[esi], g[edx], 4);
        flags.minus(f.read(0x1de425, g[edi], 2), g[eax], 2);
        s.set(ecx, !flags.zf, 1);
        flags.logic(g[ecx], 1);
        f.store(0x1de42d, g[esp] + 15, g[ecx], 1);
        if (flags.zf) { f.reached(3); identity(); }
        else { f.reached(4); relative_transform(); }
        s.set(eax, f.read(0x1de578, g[esp] + 14, 1), 1);
        if (!flags.logic(g[eax], 1)) {
            g[edx] = f.read(0x1de580, g[ebx]);
            g[ecx] = g[ebx];
            indirect(0x1de584, 0x1de587, g[edx] + 20);
            flags.minus(g[eax], 19, 4);
            x[0] = load_vector(0x1de58a, g[esp] + 0x70);
            if (flags.zf) g[ebx] = f.read(0x1de591, g[ebx] + 12);
        }
        s.set(eax, f.read(0x1de594, g[esp] + 15, 1), 1);
        if (flags.logic(g[eax], 1)) transform_shape();
        else retain(0x1de610, g[ebx]);
        if (flags.logic(f.read(0x1de614, g[esi] + offsetof(Part, options), 1) & 1, 1)) {
            g[ecx] = f.read(0x1de61d, g[ebp] + 0x40);
            f.store(0x1de620, g[ecx], 1, 1);
        }
    }

    void copy_child() {
        g[eax] = f.read(0x1de623, g[esp] + records);
        x[1] = load_vector(0x1de627, g[esp] + 48);
        g[edx] = f.read(0x1de62c, g[esp] + 36);
        f.store(0x1de630, g[esp] + collection + g[edx]*4, g[ebx]);
        g[ebx] = f.read(0x1de637, g[esp] + 16);
        store_vector(0x1de63b, g[ebx] + g[eax] + 0x50, x[1]);
        for (Word row = 0; row < 3; ++row) {
            x[1] = load_vector(0x1de640 + row*10, g[esp] + 64 + row*16);
            store_vector(0x1de645 + row*10, g[ebx] + g[eax] + 0x60 + row*16, x[1]);
        }
        g[ecx] = f.read(0x1de661, g[esp] + records);
        x[1] = _mm_setzero_ps();
        g[eax] += 0x50 + g[ebx];
        f.write_scalar(0x1de66c, g[ebx] + g[ecx], x[1]);
        g[eax] = f.read(0x1de671, g[esi] + offsetof(Part, mass));
        g[ecx] = f.read(0x1de674, g[esp] + records);
        f.store(0x1de678, g[ebx] + g[ecx] + 4, g[eax]);
        x[1] = load_vector(0x1de67c, g[esi] + offsetof(Part, center));
        g[eax] = f.read(0x1de680, g[esp] + records);
        store_vector(0x1de684, g[ebx] + g[eax] + 16, x[1]);
        g[ecx] = f.read(0x1de689, g[esp] + records);
        x[1] = load_vector(0x1de68d, g[esi] + offsetof(Part, inertia));
        g[eax] = g[ebx] + g[ecx] + 32;
        g[ecx] = f.read(0x1de695, g[ebp] + material);
        store_vector(0x1de698, g[eax], x[1]);
        x[1] = load_vector(0x1de69b, g[esi] + 0x60);
        store_vector(0x1de69f, g[eax] + 16, x[1]);
        x[1] = load_vector(0x1de6a3, g[esi] + 0x70);
        store_vector(0x1de6a7, g[eax] + 32, x[1]);
        g[ecx] = f.read(0x1de6ab, g[ecx]);
        g[eax] = signed_word(f.read(0x1de6ad, g[esi] + offsetof(Part, material), 2));
        flags.minus(g[ecx], g[eax], 4);
        if (!flags.zf && flags.sf == flags.of) g[eax] = g[ecx];
        g[ecx] = f.read(0x1de6b6, g[ebp] + material);
        f.store(0x1de6b9, g[ecx], g[eax]);
        g[ecx] = f.read(0x1de6bb, g[esp] + marked);
        g[eax] = flags.logic(0, 4);
        s.set(eax, f.read(0x1de6c1, g[esi] + offsetof(Part, flags), 1), 1);
        g[ebx] = flags.plus(g[ebx], sizeof(Part), 4);
        f.store(0x1de6ca, g[esp] + 16, g[ebx]);
        g[eax] = flags.logic(flags.right(g[eax], 2, 4, false) & 1, 4);
        g[ecx] = flags.plus(g[ecx], g[eax], 4);
        f.store(0x1de6d6, g[esp] + marked, g[ecx]);
    }

    void append_children() {
        flags.minus(f.read(0x1de3eb, g[ebx]), g[edx], 4);
        if (flags.zf || flags.sf != flags.of) return;
        f.store(0x1de3f3, g[esp] + 16, sizeof(Part));
        for (;;) {
            child_shape();
            copy_child();
            g[ecx] = f.read(0x1de6da, g[ebp] + count);
            g[eax] = f.read(0x1de6dd, g[ecx]);
            g[edx] = flags.increment(g[edx], 4, false);
            flags.minus(g[edx], g[eax], 4);
            f.store(0x1de6e2, g[esp] + 36, g[edx]);
            if (flags.sf == flags.of) break;
            x[1] = f.scalar(0x1de3fd, one);
        }
        g[ebx] = g[ecx];
    }

    void combine() {
        g[edx] = g[esp] + 0xd0;
        f.push(0x1de6f5, g[edx]);
        g[eax] = g[esp] + 24;
        f.push(0x1de6fa, g[eax]);
        call(0x1de6fb, 0x2e5af0);
        x[0] = f.scalar(0x1de700, g[esp] + 0xdc);
        {
            const Fields out(s.memory, g[ebp] + mass, 12);
            g[ecx] = f.field(0x1de709, out, 0);
            g[edx] = f.field(0x1de70c, out, 4);
            g[eax] = f.field(0x1de70f, out, 8);
        }
        f.write_scalar(0x1de712, g[ecx], x[0]);
        x[0] = load_vector(0x1de716, g[esp] + 0xe8);
        g[ecx] = f.read(0x1de71e, allocator);
        store_vector(0x1de724, g[edx], x[0]);
        x[0] = load_vector(0x1de727, g[esp] + 0xf8);
        store_vector(0x1de72f, g[eax], x[0]);
        x[0] = load_vector(0x1de732, g[esp] + 0x108);
        g[esp] = flags.plus(g[esp], 8, 4);
        store_vector(0x1de73d, g[eax] + 16, x[0]);
        x[0] = load_vector(0x1de741, g[esp] + 0x110);
        f.push(0x1de749, 34);
        store_vector(0x1de74b, g[eax] + 32, x[0]);
        g[eax] = f.read(0x1de74f, g[ecx]);
        f.push(0x1de751, 56);
        indirect(0x1de753, 0x1de756, g[eax] + 16);
        f.store(0x1de756, g[eax] + 4, 56, 2);
        g[ecx] = f.read(0x1de75c, g[ebx]);
        f.push(0x1de75e, g[ecx]);
        g[edx] = g[esp] + 0x164;
        f.push(0x1de766, g[edx]);
        g[ecx] = g[eax];
        call(0x1de769, 0x306370);
    }

    void release() {
        g[esi] = f.read(0x1de780, g[esp] + collection + g[eax]*4);
        f.store(0x1de787, g[esi] + 6, flags.increment(f.read(0x1de787, g[esi] + 6, 2), 2, true), 2);
        if (flags.minus(f.read(0x1de78b, g[esi] + 6, 2), 0, 2)) return;
        f.push(0x1de792, g[esi]);
        call(0x1de793, 0x283450);
        g[esp] = flags.plus(g[esp], 4, 4);
        if (flags.logic(g[eax], 1)) {
            f.store(0x1de79f, g[esi] + 6, 1, 2);
        } else {
            g[eax] = f.read(0x1de7a7, g[esi]);
            f.push(0x1de7a9, 1);
            g[ecx] = g[esi];
            indirect(0x1de7ad, 0x1de7af, g[eax]);
        }
    }

    void release_parts() {
        g[ecx] = f.read(0x1de76e, g[ebx]);
        g[edi] = g[eax];
        g[eax] = flags.logic(0, 4);
        flags.logic(g[ecx], 4);
        f.store(0x1de776, g[esp] + 16, g[eax]);
        if (!flags.zf && flags.sf == flags.of) {
            do {
                release();
                g[eax] = f.read(0x1de7af, g[esp] + 16);
                g[ecx] = f.read(0x1de7b3, g[ebx]);
                g[eax] = flags.increment(g[eax], 4, false);
                flags.minus(g[eax], g[ecx], 4);
                f.store(0x1de7b8, g[esp] + 16, g[eax]);
            } while (flags.sf != flags.of);
        }
        g[eax] = f.read(0x1de7be, g[esp] + 28);
        flags.logic(g[eax], 4);
        if (flags.sf) return;
        g[ecx] = f.read(0x1de7c6, allocator);
        g[edx] = f.read(0x1de7cc, g[ecx]);
        g[eax] = flags.logic(g[eax] & 0x7fffffff, 4) * 9;
        f.push(0x1de7d6, 18);
        g[eax] = flags.shift(g[eax], 4, 4);
        f.push(0x1de7db, g[eax]);
        g[eax] = f.read(0x1de7dc, g[esp] + 28);
        f.push(0x1de7e0, g[eax]);
        indirect(0x1de7e1, 0x1de7e4, g[edx] + 20);
    }

    Word run() {
        aligned_frame(0x454);
        {
            const Fields args(s.memory, g[ebp], 64);
            g[edx] = f.field(0x1de17c, args, 8);
            g[eax] = f.field(0x1de17f, args, 60);
        }
        f.push(0x1de182, g[ebx]);
        g[ebx] = f.read(0x1de183, g[ebp] + count);
        f.push(0x1de186, g[esi]);
        g[esi] = f.read(0x1de187, g[ebp] + 12);
        f.push(0x1de18a, g[edi]);
        g[edi] = f.read(0x1de18b, g[ebp] + 52);
        collect();
        if (flags.zf || flags.sf != flags.of) {
            f.reached(0);
            g[edi] = pop(0x1de7ff);
            g[esi] = pop(0x1de800);
            g[eax] = flags.logic(0, 4);
            g[ebx] = pop(0x1de803);
            g[esp] = g[ebp];
            return leave(0x1de806, 60, ebp);
        }
        classify();
        if (!flags.minus(g[edi], 1, 4)) {
            f.reached(1);
            single();
        } else {
            f.reached(2);
            root_shape();
            allocate_parts();
            copy_root();
            append_children();
            combine();
            release_parts();
        }
        g[eax] = f.read(0x1de7e4, g[ebx]);
        g[ecx] = f.read(0x1de7e6, g[esp] + marked);
        flags.minus(g[ecx], g[eax], 4);
        g[eax] = f.read(0x1de7ec, g[ebp] + 60);
        s.set(edx, !flags.zf, 1);
        f.store(0x1de7f2, g[eax], g[edx], 1);
        g[eax] = g[edi];
        g[edi] = pop(0x1de7f6);
        g[esi] = pop(0x1de7f7);
        g[ebx] = pop(0x1de7f8);
        g[esp] = g[ebp];
        return leave(0x1de7fb, 60, ebp);
    }
};
} // namespace halo2::native_update_common::actions
