#pragma once
#include "physics/runtime/native_tu15_frame_stores.hpp"
#include "physics/runtime/native_tu15_update_service.hpp"

namespace halo2::native_update_common::actions {

template<Word Entry, class State, class Route>
struct ModelService : Service<Entry, State, Route> {
    using Base = Service<Entry, State, Route>;
    using Base::f; using Base::s; using Base::g; using Base::flags;
    using Base::call; using Base::pop; using Base::leave; using Base::tag; using Base::tag_offset;
    decltype((s.xmm)) x = s.xmm;
    struct Vertex {
        float position[3], velocity[3], scale;
        std::int16_t flags, reserved;
    };
    struct Antenna {
        std::uint16_t identifier, reserved;
        std::byte flags[4];
        Word definition, object;
        float origin[3];
        Vertex vertices[21];
    };
    struct Descriptor {
        std::byte header[36];
        float length;
        std::int16_t index;
        std::byte body[74];
        float offset[3];
    };
    static_assert(sizeof(Antenna) == 700 && sizeof(Vertex) == 32 &&
                  offsetof(Descriptor, offset) == 116 && sizeof(Descriptor) == 128);

    Word marker() {
        g[eax] = flags.logic(none, 4);
        if (!flags.minus(g[ecx], none, 4)) return leave(0x170929, 0);
        g[edx] = f.read(0x1708f8, 0x4f0414);
        g[ecx] = tag_offset(g[ecx]);
        g[ecx] = tag(0x170907, g[edx], g[ecx]);
        f.push(0x17090b, g[esi]);
        g[esi] = f.read(0x17090c, g[ecx] + 120);
        g[edx] = flags.logic(0, 4);
        flags.logic(g[esi], 4);
        if (flags.zf || flags.sf != flags.of) return leave(0x170928, 0, esi);
        g[ecx] = f.read(0x170915, g[ecx] + 124);
        while (true) {
            // Bound each borrowed run to one page. Reacquire on the
            // next run even when consecutive pages have the same owner.
            const Word room = 4096 - (g[ecx] & 4095);
            const Word batch = std::min(g[esi] - g[edx], room < 4 ? 1u : (room - 4)/92 + 1);
            const Fields entries(s.memory, g[ecx], 92*(batch - 1) + 4);
            for (Word i = 0; i < batch; ++i) {
                if (!flags.minus(f.field(0x170918, entries, 92*i), g[edi], 4)) {
                    g[eax] = g[edx];
                    return leave(0x170928, 0, esi);
                }
                g[edx] = flags.increment(g[edx], 4, false);
                g[ecx] = flags.plus(g[ecx], 92, 4);
                flags.minus(g[edx], g[esi], 4);
                if (flags.sf == flags.of) return leave(0x170924, 0, esi);
            }
        }
    }
    Word reset_channels() {
        static constexpr native_frame_stores::Field defaults[]{
            {0x1d3364,0,4,none}, {0x1d3366,4,2,none}, {0x1d336a,6,2,none},
            {0x1d336e,8,4,none}, {0x1d3371,16,1,0}};
        g[eax] = flags.plus(g[eax], 96, 4);
        g[edx] = 3;
        g[ecx] = flags.logic(none, 4);
        do {
            g[eax] = flags.minus(g[eax], 32, 4);
            g[edx] = flags.increment(g[edx], 4, true);
            native_frame_stores::publish(f, g[eax], defaults);
        } while (!flags.zf);
        return leave(0x1d3377, 0);
    }

    void vertex_scale() {
        g[eax] = f.read(0x1185a6, g[ebx] + 8);
        if (!flags.minus(g[eax], none, 4)) return;
        g[edx] = f.read(0x1185b2, 0x4f0414);
        g[ecx] = tag_offset(g[eax]);
        g[edx] = tag(0x1185c3, g[edx], g[ecx]);
        s.set(ecx, f.read(0x1185c7, g[ebp] + offsetof(Descriptor, index), 2), 2);
        flags.logic(g[ecx], 2);
        f.store(0x1185ce, g[esp] + 16, g[edx]);
        if (flags.sf != flags.of) return;
        g[ecx] = signed_word(g[ecx]);
        flags.minus(g[ecx], f.read(0x1185d7, g[edx] + 60), 4);
        if (flags.sf == flags.of) return;
        g[ecx] = flags.product(g[ecx], 60);
        g[ecx] = flags.plus(g[ecx], f.read(0x1185df, g[edx] + 64), 4);
        g[edx] = f.read(0x1185e2, g[ecx] + 52);
        if (!flags.logic(g[edx], 4)) return;
        g[ecx] = f.read(0x1185e9, g[ecx] + 56);
        f.store(0x1185ec, g[esp] + 44, g[ecx]);
        s.set(ecx, f.read(0x1185f0, g[ecx], 2), 2);
        call(0x1185f3, 0x13a030);
        if (!flags.logic(g[eax], 4)) return;
        g[ecx] = f.read(0x1185fc, g[esp] + 44);
        x[6] = f.scalar(0x118600, g[ecx] + 12);
        x[6] = _mm_sub_ss(x[6], f.scalar(0x118605, g[ecx] + 8));
        g[eax] = signed_word(f.read(0x11860a, g[eax] + 4, 2));
        g[ecx] = f.read(0x11860e, g[esp] + 16);
        g[edx] = signed_word(f.read(0x118612, g[ecx] + 56, 2));
        x[7] = _mm_cvtsi32_ss(x[7], std::bit_cast<std::int32_t>(g[eax]));
        x[6] = mul_ss(x[6], x[7]);
        x[7] = _mm_cvtsi32_ss(x[7], std::bit_cast<std::int32_t>(g[edx]));
        x[7] = mul_ss(x[7], x[4]);
        x[6] = _mm_sub_ss(x[6], x[7]);
        x[7] = f.scalar(0x11862a, g[ebp] + offsetof(Descriptor, length));
        x[6] = _mm_sub_ss(x[6], x[5]);
        x[7] = _mm_div_ss(x[7], x[6]);
        f.write_scalar(0x118637, g[edi] + offsetof(Vertex, scale), x[7]);
    }

    void append_vertex() {
        g[edx] = f.read(0x118560, g[ebx] + 156);
        g[ecx] = g[eax];
        g[eax] = flags.plus(flags.shift(g[eax], 7, 4), g[edx], 4);
        g[ecx] = flags.shift(g[ecx], 5, 4);
        g[edi] = g[ecx] + g[esi] + offsetof(Antenna, vertices);
        g[ecx] = f.read(0x118574, g[esp] + 28);
        g[ebp] = g[eax];
        g[eax] = f.read(0x11857a, g[esp] + 24);
        g[edx] = g[edi];
        f.store(0x118580, g[edx], g[eax]);
        g[eax] = f.read(0x118582, g[esp] + 32);
        f.store(0x118586, g[edx] + 4, g[ecx]);
        f.store(0x118589, g[edx] + 8, g[eax]);
        for (Word i = 0; i < 3; ++i) f.write_scalar(0x11858c + 5*i, g[edi] + 20 - 4*i, x[3]);
        f.store(0x11859b, g[edi] + offsetof(Vertex, flags), 0, 2);
        f.write_scalar(0x1185a1, g[edi] + offsetof(Vertex, scale), x[3]);
        vertex_scale();
        g[ecx] = f.read(0x11863c, g[esp] + 40);
        x[6] = f.scalar(0x118640, g[ebp] + 116);
        g[edx] = f.read(0x118645, g[ebx] + 152);
        x[0] = x[6] = moves::add_ss(x[6], x[0]);
        {
            const Fields pair(s.memory, g[ebp] + 120, 8);
            x[6] = _mm_set_ss(fp::f(f.field(0x118652, pair, 0)));
            g[ecx] = flags.increment(g[ecx], 4, false);
            x[1] = x[6] = moves::add_ss(x[6], x[1]);
            x[6] = _mm_set_ss(fp::f(f.field(0x11865f, pair, 4)));
        }
        g[eax] = signed_word(g[ecx]);
        flags.minus(g[eax], g[edx], 4);
        x[2] = x[6] = moves::add_ss(x[6], x[2]);
        for (Word i = 0; i < 3; ++i) f.write_scalar(0x118670 + 6*i, g[esp] + 24 + 4*i, x[i]);
        f.store(0x118682, g[esp] + 40, g[ecx]);
    }
    void initialize() {
        g[ecx] = f.read(0x1184cf, g[edx] + 68);
        x[3] = _mm_setzero_ps();
        f.push(0x1184d5, g[esi]);
        g[esi] = flags.product(flags.logic(g[eax] & 0xffff, 4), sizeof(Antenna));
        g[esi] = flags.plus(g[esi], g[ecx], 4);
        f.store(0x1184e6, g[esi] + 4, 0, 1);
        flags.minus(f.read(0x1184ea, g[ebx] + 152), 2, 4);
        s.set(edx, flags.sf != flags.of, 1);
        f.store(0x1184f4, g[esi] + 5, g[edx], 1);
        for (Word i = 0; i < 3; ++i) f.write_scalar(0x1184f7 + 5*i, g[esi] + 24 - 4*i, x[3]);
        g[edx] = f.read(0x118506, g[esi] + 16);
        f.store(0x118509, g[esp] + 24, g[edx]);
        g[edx] = f.read(0x11850d, g[esi] + 20);
        g[ecx] = flags.logic(0, 4);
        f.store(0x118512, g[esp] + 28, g[edx]);
        g[edx] = f.read(0x118516, g[esi] + 24);
        f.store(0x118519, g[esi] + 8, g[edi]);
        f.store(0x11851c, g[esi] + 12, g[ebp]);
        f.store(0x11851f, g[esi] + 6, g[ecx], 2);
        f.store(0x118523, g[esp] + 32, g[edx]);
        flags.minus(f.read(0x118527, g[ebx] + 152), g[ecx], 4);
        f.store(0x11852d, g[esp] + 40, g[ecx]);
        if (!flags.zf && flags.sf == flags.of) {
            x[4] = f.scalar(0x118537, 0x46a11c);
            x[5] = f.scalar(0x11853f, 0x46a0d0);
            for (int i = 2; i >= 0; --i) x[i] = f.scalar(0x118553 - 6*i, g[esp] + 24 + 4*i);
            g[eax] = flags.logic(0, 4);
            do { append_vertex(); } while (flags.sf != flags.of);
            g[eax] = f.read(0x11868c, g[esp] + 20);
        }
        g[ecx] = flags.shift(signed_word(g[ecx]), 5, 4);
        g[esi] = g[ecx] + g[esi] + offsetof(Antenna, vertices);
        g[ecx] = f.read(0x11869a, g[esp] + 24);
        g[edx] = g[esi];
        f.store(0x1186a0, g[edx], g[ecx]);
        g[ecx] = f.read(0x1186a2, g[esp] + 28);
        f.store(0x1186a6, g[edx] + 4, g[ecx]);
        g[ecx] = f.read(0x1186a9, g[esp] + 32);
        for (Word i = 0; i < 3; ++i) f.write_scalar(0x1186ad + 5*i, g[esi] + 20 - 4*i, x[3]);
        f.store(0x1186bc, g[edx] + 8, g[ecx]);
        g[esi] = pop(0x1186bf);
    }
    Word antenna() {
        g[esp] = flags.minus(g[esp], 20, 4);
        f.push(0x118483, g[edi]);
        g[edi] = f.read(0x118484, g[esp] + 28);
        g[eax] = flags.logic(none, 4);
        if (flags.minus(g[edi], none, 4)) {
            f.push(0x118494, g[ebp]);
            g[ebp] = f.read(0x118495, g[esp] + 36);
            if (flags.minus(g[ebp], none, 4)) {
                g[ecx] = f.read(0x1184a2, 0x4f0414);
                g[edx] = f.read(0x1184a8, 0x4ecc04);
                g[eax] = tag_offset(g[edi]);
                f.push(0x1184b8, g[ebx]);
                g[ebx] = tag(0x1184b9, g[ecx], g[eax]);
                call(0x1184bd, 0x16e6a0);
                flags.minus(g[eax], none, 4);
                f.store(0x1184c5, g[esp] + 16, g[eax]);
                if (!flags.zf) initialize();
                g[ebx] = pop(0x1186c0);
            }
            g[ebp] = pop(0x1186c1);
        }
        g[edi] = pop(0x1186c2);
        return f.finish(0x1186c6, 20, 8, Fields(s.memory, g[esp] + 20, 4));
    }
    Word run() {
        if constexpr (Entry == 0x118480) return antenna();
        else if constexpr (Entry == 0x1708f0) return marker();
        else { static_assert(Entry == 0x1d3350); return reset_channels(); }
    }
};
} // namespace halo2::native_update_common::actions
