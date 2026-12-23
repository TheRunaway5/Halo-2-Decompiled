#pragma once
#include "physics/runtime/native_tu15_update_shape_base.hpp"
#include "physics/runtime/native_tu15_frame_stores.hpp"

namespace halo2::native_update_common::actions {

template<Word Entry, class State, class Route>
struct EffectRecords : ShapeCalls<Entry, State, Route> {
    using Base = ShapeCalls<Entry, State, Route>;
    using Base::f; using Base::s; using Base::g; using Base::flags;
    using Base::call; using Base::pop; using Base::leave;
    using Base::x; using Base::indirect;

    using Field = native_frame_stores::Field;
    void write(Word base, std::initializer_list<Field> fields) {
        native_frame_stores::publish(f, base, fields);
    }
    Word parameters() {
        const Word weight = f.read(0x178d80, 0x46a0d0);
        x[0] = _mm_set_ss(fp::f(weight));
        f.push(0x178d88, g[edi]);
        g[eax] = flags.logic(0, 4);
        g[edi] = g[edx];
        for (g[ecx] = 24; g[ecx]; --g[ecx]) {
            f.store(0x178d92, g[edi], g[eax]);
            g[edi] += (s.other_flags & 1024) ? -4u : 4u;
        }
        g[eax] = flags.logic(none, 4);
        g[ecx] = flags.logic(0, 4);
        write(g[edx], {{0x178d99,4,4,none}, {0x178d9c,24,2,none}, {0x178da0,8,4,none},
            {0x178da3,16,4,none}, {0x178da6,12,4,none}, {0x178da9,20,2,none}});
        g[eax] = 0xff808080;
        write(g[edx], {{0x178db2,52,4,0}, {0x178db5,56,4,0}, {0x178db8,64,4,weight},
            {0x178dbd,68,4,weight}, {0x178dc2,60,2,0}, {0x178dc6,48,4,0},
            {0x178dc9,84,4,g[eax]}, {0x178dcc,88,4,g[eax]}, {0x178dcf,92,4,0}});
        return leave(0x178dd2, 0, edi);
    }

    // These adjacent channels have the same defaults but different
    // source write orders. Keep separate groups across the EDX change.
    Word clear_channels() {
        g[ecx] = f.read(0x116920, 0x4ecbd0);
        g[edx] = f.read(0x116926, g[ecx]+0x44);
        x[0] = _mm_setzero_ps();
        const Word weight = f.read(0x11692c, 0x46a0d0);
        x[1] = _mm_set_ss(fp::f(weight));
        g[eax] = flags.logic(g[eax] & 0xffff, 4)*3;
        g[ecx] = f.read(0x11693c, g[edx]+4*g[eax]+8);
        g[eax] = signed_word(f.read(0x116940, g[ecx]+0x33e, 2));
        g[eax] = flags.plus(g[eax], g[ecx], 4);
        g[ecx] = flags.logic(none, 4);
        const Word channels = g[eax]+0x9c;
        write(channels, {{0x11694c,0,4,none}, {0x116952,4,2,none}, {0x116959,6,2,none},
            {0x116960,28,4,0}, {0x116968,24,4,weight}, {0x116970,8,4,none},
            {0x116976,12,1,none}, {0x11697c,13,1,none}, {0x116982,14,2,none}});
        g[edx] = flags.logic(0, 4);
        write(channels, {{0x11698b,16,1,0}, {0x116991,17,1,0}, {0x116997,18,2,0},
            {0x11699e,20,2,0}, {0x1169a5,22,2,0}, {0x1169ac,32,4,none},
            {0x1169b2,36,2,none}, {0x1169b9,38,2,none}, {0x1169c0,60,4,0},
            {0x1169c8,48,1,0}, {0x1169ce,49,1,0}, {0x1169d4,50,2,0},
            {0x1169db,56,4,weight}, {0x1169e3,52,2,0}, {0x1169ea,54,2,0},
            {0x1169f1,40,4,none}, {0x1169f7,44,1,none}, {0x1169fd,45,1,none},
            {0x116a03,46,2,none}});
        return leave(0x116a0a, 0);
    }

    Word find_key() {
        g[ecx] = f.read(0x1706f0, 0x4f0414);
        g[eax] = this->tag_offset(g[eax]);
        f.push(0x1706fe, g[esi]);
        g[esi] = this->tag(0x1706ff, g[ecx], g[eax]);
        g[edx] = f.read(0x170703, g[esi]+0x70);
        g[eax] = flags.logic(none, 4);
        g[ecx] = flags.logic(0, 4);
        flags.logic(g[edx], 4);
        if (!flags.zf && flags.sf == flags.of) {
            g[esi] = f.read(0x17070f, g[esi]+0x74);
            g[esi] = flags.plus(g[esi], 5, 4);
            f.push(0x170715, g[ebx]);
            // A large or wrapped tag block uses ordinary access at
            // each visited row. Missing rows beyond a hit are inert.
            const Word size = g[edx] <= 4096 ? (g[edx]-1)*16+1 : 1;
            const Fields keys(s.memory, g[esi], size);
            do {
                const Word byte = f.template field<1>(0x170716, keys, g[ecx]*16);
                g[ebx] = Word(std::int32_t(std::int8_t(byte)));
                flags.minus(g[ebx], g[edi], 4);
                if (flags.zf) {
                    g[eax] = g[ecx];
                    return leave(0x17072a, 0, ebx, esi);
                }
                g[ecx] = flags.increment(g[ecx], 4, false);
                g[esi] = flags.plus(g[esi], 16, 4);
                flags.minus(g[ecx], g[edx], 4);
            } while (flags.sf != flags.of);
            return leave(0x170725, 0, ebx, esi);
        }
        return leave(0x17072b, 0, esi);
    }

    Word copy_channel() {
        struct Transfer { Word load, store, offset, width; };
        static constexpr Transfer transfers[] = {
            {0x1ce670,0x1ce672,0,4}, {0x1ce674,0x1ce677,4,4}, {0x1ce67a,0x1ce67d,8,4},
            {0x1ce680,0x1ce683,12,1}, {0x1ce686,0x1ce689,13,1}, {0x1ce68c,0x1ce690,14,2},
            {0x1ce694,0x1ce697,16,1}, {0x1ce69a,0x1ce69d,17,1}, {0x1ce6a0,0x1ce6a4,18,2},
            {0x1ce6a8,0x1ce6ac,20,2}, {0x1ce6b0,0x1ce6b4,22,2}, {0x1ce6b8,0x1ce6bb,24,4}
        };
        // The two channels may partially overlap, including inside
        // a key pair. Each store is visible to the next load.
        for (auto t : transfers) {
            s.set(edx, f.read(t.load, g[ecx]+t.offset, t.width), t.width, 0);
            f.store(t.store, g[eax]+t.offset, g[edx], t.width);
        }
        g[ecx] = f.read(0x1ce6be, g[ecx]+28);
        f.store(0x1ce6c1, g[eax]+28, g[ecx]);
        return leave(0x1ce6c4, 0);
    }

    Word append_pair() {
        g[esp] = flags.minus(g[esp], 12, 4);
        {
            const Fields args(s.memory, g[esp]+20, 6);
            s.set(eax, f.template field<2>(0x1d8403, args, 0), 2, 0);
            s.set(ecx, f.template field<2>(0x1d8408, args, 4), 2, 0);
        }
        f.push(0x1d840d, g[esi]);
        g[esi] = g[edx];
        g[edx] = f.read(0x1d8410, g[esi]+0x84);
        g[esi] = flags.plus(g[esi], 0x7c, 4);
        f.store(0x1d8419, g[esp]+4, g[eax], 2);
        g[eax] = f.read(0x1d841e, g[esi]+4);
        f.push(0x1d8421, g[edi]);
        g[edx] = flags.logic(g[edx] & 0x7fffffff, 4);
        g[edi] = flags.logic(none, 4);
        flags.minus(g[eax], g[edx], 4);
        f.store(0x1d842d, g[esp]+10, g[ecx], 2);
        if (flags.zf) {
            f.push(0x1d8434, 12);
            f.push(0x1d8436, g[esi]);
            call(0x1d8437, 0x2e3250);
            g[esp] = flags.plus(g[esp], 8, 4);
        }
        const Fields header(s.memory, g[esi], 8);
        g[eax] = f.field(0x1d843f, header, 4);
        g[edx] = f.field(0x1d8442, header, 0);
        g[ecx] = g[eax]*3;
        g[eax] = flags.increment(g[eax], 4, false);
        f.store(0x1d8448, g[esi]+4, g[eax]);
        g[eax] = f.read(0x1d844b, g[esp]+8);
        g[ecx] = g[edx]+g[ecx]*4;
        g[edx] = f.read(0x1d8452, g[esp]+24);
        f.store(0x1d8456, g[ecx], g[eax]);
        f.store(0x1d8458, g[ecx]+4, g[edi]);
        g[edi] = pop(0x1d845b);
        f.store(0x1d845c, g[ecx]+8, g[edx]);
        g[esi] = pop(0x1d845f);
        return f.finish(0x1d8463, 12, 12, Fields(s.memory, g[esp]+12, 4));
    }

    Word release() {
        f.push(0x2f6c80, g[esi]);
        g[esi] = g[ecx];
        g[ecx] = f.read(0x2f6c83, g[esi]+12);
        g[eax] = f.read(0x2f6c86, g[ecx]);
        indirect(0x2f6c88, 0x2f6c8b, g[eax]+20);
        g[edx] = f.read(0x2f6c8b, g[esi]);
        f.push(0x2f6c8d, 1);
        g[ecx] = g[esi];
        indirect(0x2f6c91, 0x2f6c93, g[edx]);
        return leave(0x2f6c93, 0, esi);
    }

    Word run() {
        if constexpr (Entry == 0x178d80) return parameters();
        else if constexpr (Entry == 0x116920) return clear_channels();
        else if constexpr (Entry == 0x1706f0) return find_key();
        else if constexpr (Entry == 0x1ce670) return copy_channel();
        else if constexpr (Entry == 0x1d8400) return append_pair();
        else { static_assert(Entry == 0x2f6c80); return release(); }
    }
};
} // namespace halo2::native_update_common::actions
