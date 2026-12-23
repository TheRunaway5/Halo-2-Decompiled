#pragma once
#include "physics/runtime/native_tu15_update_shape_base.hpp"

namespace halo2::native_update_common::actions {

template<Word Entry, class State, class Route>
struct EffectBinding : ShapeCalls<Entry, State, Route> {
    using Base = ShapeCalls<Entry, State, Route>;
    using Base::f; using Base::s; using Base::g; using Base::flags;
    using Base::call; using Base::pop; using Base::leave;
    using Base::x; using Base::indirect; using Base::load_vector; using Base::store_vector;

    // Source count is the signed byte count divided by ten. Keep
    // the full product at the intervening save of EBX.
    void region_count() {
        g[ecx] = signed_word(f.read(0xbc85e, g[ebp]+0x118, 2));
        const auto product = std::int64_t(0x66666667)*std::bit_cast<std::int32_t>(g[ecx]);
        g[eax] = Word(product);
        g[edx] = Word(std::uint64_t(product)>>32);
        flags.cf = flags.of = product != std::bit_cast<std::int32_t>(g[eax]);
        f.push(0xbc86c, g[ebx]);
        g[ebx] = signed_word(f.read(0xbc86d, g[ebp]+0x11a, 2));
        f.push(0xbc874, g[esi]);
        g[edx] = flags.right(g[edx], 2, 4, true);
        f.push(0xbc878, g[edi]);
        g[eax] = flags.right(g[edx], 31, 4, false);
        g[eax] = flags.plus(g[eax], g[edx], 4);
        g[edx] = g[eax];
        g[ecx] = flags.right(g[eax], 2, 4, false);
    }
    void transfer(Word pc, Word width) {
        for (; g[ecx]; --g[ecx]) {
            const Word value = f.read(pc, g[esi], width);
            f.store(pc, g[edi], value, width);
            const Word step = (s.other_flags & 1024) ? -width : width;
            g[esi] += step;
            g[edi] += step;
        }
    }

    Word bind() {
        g[esp] = flags.minus(g[esp], 20, 4);
        g[eax] = f.read(0xbc823, g[esp]+24);
        g[ecx] = f.read(0xbc827, 0x4ecbd0);
        g[edx] = f.read(0xbc82d, g[ecx]+0x44);
        g[ecx] = f.read(0xbc830, 0x4f0414);
        g[eax] = this->object_offset(g[eax]);
        f.push(0xbc83e, g[ebp]);
        g[ebp] = f.read(0xbc83f, g[edx]+8+4*g[eax]);
        g[eax] = f.read(0xbc843, g[ebp]);
        g[eax] = this->tag_offset(g[eax]);
        g[eax] = this->tag(0xbc84e, g[ecx], g[eax]);
        g[eax] = f.read(0xbc852, g[eax]+0x38);
        flags.minus(g[eax], none, 4);
        f.store(0xbc858, g[esp]+4, g[eax]);
        if (!flags.zf) {
            region_count();
            g[ebx] = flags.plus(g[ebx], g[ebp], 4);
            g[esi] = g[ebx];
            g[edi] = g[esp]+0x14;
            transfer(0xbc88f, 4);
            g[ecx] = g[edx];
            g[edx] = f.read(0xbc893, g[esp]+0x30);
            g[ecx] = flags.logic(g[ecx]&3, 4);
            g[eax] = g[ebx]+2*g[eax];
            f.push(0xbc89d, g[eax]);
            g[eax] = f.read(0xbc89e, g[esp]+0x30);
            f.push(0xbc8a2, g[ebx]);
            transfer(0xbc8a3, 1);
            g[ecx] = f.read(0xbc8a5, g[esp]+0x3c);
            g[esi] = f.read(0xbc8a9, g[esp]+0x30);
            f.push(0xbc8ad, g[ecx]);
            g[ecx] = Word(std::int32_t(std::int8_t(f.read(0xbc8ae, g[ebp]+0xb1, 1))));
            f.push(0xbc8b5, g[edx]);
            g[edx] = f.read(0xbc8b6, g[esp]+0x20);
            f.push(0xbc8ba, 0);
            f.push(0xbc8bc, none);
            f.push(0xbc8be, g[eax]);
            f.push(0xbc8bf, g[ecx]);
            f.push(0xbc8c0, g[edx]);
            f.push(0xbc8c1, g[esi]);
            call(0xbc8c2, 0x1704c0);
            g[eax] = g[esi];
            call(0xbc8c9, 0x17e060);
            f.push(0xbc8ce, g[esi]);
            g[eax] = g[esp]+24;
            call(0xbc8d3, 0x1ce0e0);
            g[edi] = pop(0xbc8d8);
            g[esi] = pop(0xbc8d9);
            g[ebx] = pop(0xbc8da);
        }
        g[ebp] = pop(0xbc8db);
        return f.finish(0xbc8df, 20, 16, Fields(s.memory, g[esp]+20, 4));
    }

    void mark(Word pc, Word at, Word clear, Word set) {
        const Word byte = f.read(pc, at, 1);
        f.store(pc, at, flags.logic((byte & ~clear) | set, 1), 1);
    }
    Word release() {
        flags.minus(g[edi], none, 4);
        if (flags.zf) return leave(0x17a192, 4);
        g[ecx] = f.read(0x17a0f9, 0x4f720c);
        g[edx] = f.read(0x17a0ff, g[ecx]+0x38);
        g[eax] = flags.logic(g[edi]&0xffff, 4);
        flags.minus(g[eax], g[edx], 4);
        if (flags.sf == flags.of) return leave(0x17a192, 4);
        g[edx] = f.read(0x17a111, g[ecx]+0x44);
        f.push(0x17a114, g[esi]);
        g[esi] = f.read(0x17a115, g[ecx]+0x24);
        g[esi] = flags.product(g[esi], g[eax]);
        s.set(eax, f.read(0x17a11b, g[esi]+g[edx], 2), 2, 0);
        g[esi] = flags.plus(g[esi], g[edx], 4);
        if (!flags.logic(g[eax]&0xffff, 2)) return leave(0x17a191, 4, esi);
        g[ecx] = g[edi];
        g[edx] = signed_word(g[eax]);
        g[ecx] = flags.right(g[ecx], 16, 4, true);
        flags.minus(g[edx], g[ecx], 4);
        if (!flags.zf) return leave(0x17a191, 4, esi);
        g[eax] = f.read(0x17a132, g[esi]+8);
        flags.minus(g[eax], none, 4);
        if (!flags.zf) {
            g[ecx] = f.read(0x17a13a, 0x4f9b5c);
            g[edx] = f.read(0x17a140, g[ecx]+0x44);
            g[eax] = this->object_offset(g[eax]);
            const Word at = g[edx]+g[eax]*8+4;
            mark(0x17a14b, at, 0, 2);
            g[eax] = at;
            f.store(0x17a154, g[esi]+8, none);
        }
        f.push(0x17a15b, g[esi]);
        call(0x17a15c, 0x17a030);
        s.set(eax, f.read(0x17a161, g[esi]+2, 1), 1, 0);
        s.set(eax, flags.right(g[eax]&0xff, 1, 1, false), 1, 0);
        if (flags.logic(g[eax]&1, 1)) {
            s.set(eax, f.read(0x17a16a, g[esp]+8, 1), 1, 0);
            const bool keep = flags.logic(g[eax]&0xff, 1) != 0;
            const Word first = keep ? 0x17a172 : 0x17a17e;
            mark(first, g[esi]+2, keep ? 0 : 16, keep ? 16 : 0);
            mark(first+4, g[esi]+2, 0, 4);
            return leave(first+8, 4, esi);
        }
        g[eax] = g[edi];
        call(0x17a18c, 0x17a4a0);
        return leave(0x17a191, 4, esi);
    }

    // Capture the selected shape transform with independent loads and
    // stores. The virtual method tables can change at each child return.
    Word pair() {
        f.push(0x2f7190, g[ebp]);
        g[ebp] = g[esp];
        g[esp] = flags.logic(g[esp]&~15u, 4);
        f.push(0x2f7196, none);
        f.push(0x2f7198, 0x37e8c9);
        g[eax] = f.read(0x2f719d, s.fs_base);
        f.push(0x2f71a3, g[eax]);
        f.store(0x2f71a4, s.fs_base, g[esp]);
        g[esp] = flags.minus(g[esp], 0x88, 4);
        g[ecx] = f.read(0x2f71b1, 0x48c938);
        g[eax] = f.read(0x2f71b7, g[ecx]);
        f.push(0x2f71b9, g[ebx]);
        f.push(0x2f71ba, g[esi]);
        f.push(0x2f71bb, g[edi]);
        f.push(0x2f71bc, 0x1a);
        f.push(0x2f71be, 0x10);
        indirect(0x2f71c0, 0x2f71c3, g[eax]+16);
        g[esi] = g[eax];
        f.store(0x2f71c5, g[esi]+4, 16, 2);
        f.store(0x2f71cb, g[esp]+28, g[esi]);
        g[ecx] = f.read(0x2f71cf, g[ebp]+20);
        f.store(0x2f71d2, g[esp]+0x9c, 0);
        f.store(0x2f71dd, g[esi]+8, g[ecx]);
        g[edi] = f.read(0x2f71e0, g[ebp]+8);
        f.store(0x2f71e3, g[esi], 0x41cc64);
        g[eax] = f.read(0x2f71e9, g[edi]+8);
        x[0] = load_vector(0x2f71ec, g[eax]);
        g[ecx] = f.read(0x2f71ef, g[edi]);
        g[ebx] = f.read(0x2f71f1, g[ecx]+12);
        store_vector(0x2f71f4, g[esp]+0x30, x[0]);
        for (Word i = 0; i != 3; ++i) {
            x[0] = load_vector(0x2f71f9+9*i, g[eax]+0x10+16*i);
            store_vector(0x2f71fd+9*i, g[esp]+0x40+16*i, x[0]);
        }
        x[0] = load_vector(0x2f7214, g[eax]+0x40);
        g[ecx] = flags.plus(g[ecx], 16, 4);
        store_vector(0x2f721b, g[esp]+0x70, x[0]);
        x[0] = load_vector(0x2f7220, g[eax]+0x50);
        f.push(0x2f7224, g[ecx]);
        g[eax] = flags.plus(g[eax], 32, 4);
        f.push(0x2f7228, g[eax]);
        g[ecx] = g[esp]+0x58;
        f.store(0x2f722d, g[esp]+0xa4, 1, 1);
        store_vector(0x2f7235, g[esp]+0x88, x[0]);
        call(0x2f723d, 0x2e44d0);
        g[ecx] = f.read(0x2f7242, g[ebp]+16);
        g[edx] = g[esp]+0x30;
        f.store(0x2f7249, g[esp]+0x28, g[edx]);
        g[edx] = f.read(0x2f724d, g[ecx]);
        f.store(0x2f724f, g[esp]+0x2c, g[edi]);
        g[eax] = f.read(0x2f7253, g[edi]+4);
        f.store(0x2f7256, g[esp]+0x24, g[eax]);
        f.store(0x2f725a, g[esp]+0x20, g[ebx]);
        g[eax] = f.read(0x2f725e, g[ebx]);
        g[ecx] = g[ebx];
        f.store(0x2f7262, g[esp]+0x18, g[edx]);
        indirect(0x2f7266, 0x2f7269, g[eax]+20);
        g[ebx] = f.read(0x2f7269, g[ebp]+12);
        g[ecx] = f.read(0x2f726c, g[ebx]);
        g[edx] = f.read(0x2f726e, g[ecx]);
        g[edi] = g[eax];
        indirect(0x2f7272, 0x2f7275, g[edx]+20);
        const Fields args(s.memory, g[ebp]+16, 8);
        g[ecx] = f.field(0x2f7275, args, 4);
        g[edx] = f.field(0x2f7278, args, 0);
        g[edi] = flags.shift(g[edi], 5, 4);
        g[edi] = flags.plus(g[edi], g[eax], 4);
        g[eax] = f.read(0x2f7280, g[esp]+0x18);
        g[edi] = f.read(0x2f7284, g[eax]+0x18c+4*g[edi]);
        f.push(0x2f728b, g[ecx]);
        f.push(0x2f728c, g[edx]);
        g[eax] = g[esp]+0x28;
        f.push(0x2f7291, g[ebx]);
        f.push(0x2f7292, g[eax]);
        f.push(0x2f7293, 0x2f7295);
        f.enter(g[edi], [&](State &v) { this->route(v, g[edi], 0x2f7293); });
        if (!admitted<Entry>(s, f.cursor)) throw moves::Resume{0x2f7295};
        g[ecx] = f.read(0x2f7295, g[esp]+0xa4);
        g[esp] = flags.plus(g[esp], 16, 4);
        f.store(0x2f729f, g[esi]+12, g[eax]);
        g[edi] = pop(0x2f72a2);
        g[eax] = g[esi];
        g[esi] = pop(0x2f72a5);
        f.store(0x2f72a6, s.fs_base, g[ecx]);
        g[ebx] = pop(0x2f72ad);
        g[esp] = g[ebp];
        return leave(0x2f72b0, 0, ebp);
    }

    Word run() {
        if constexpr (Entry == 0xbc820) return bind();
        else if constexpr (Entry == 0x17a0f0) return release();
        else { static_assert(Entry == 0x2f7190); return pair(); }
    }
};
} // namespace halo2::native_update_common::actions
