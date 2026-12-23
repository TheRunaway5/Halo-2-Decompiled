#pragma once
#include "physics/runtime/native_tu15_update_service.hpp"
#include "physics/runtime/native_tu15_frame_root_words.hpp"

namespace halo2::native_update_common::actions {
template<Word Entry, class State, class Route>
struct RadialInputService : Service<Entry, State, Route> {
    using Base = Service<Entry, State, Route>;
    using Base::f; using Base::s; using Base::g; using Base::flags; using Base::call;

    void submit() {
        g[eax] = f.read(0xdc3f5, g[esp] + 260);
        f.push(0xdc3fc, g[eax]);
        g[edx] = g[esp] + 12;
        f.store(0xdc401, g[esp] + 136, 0xffff, 2);
        call(0xdc40b, 0xd8bb0);
        {
            const Fields origin(s.memory, g[esi], 12);
            g[ecx] = f.field(0xdc410, origin, 0);
            g[eax] = f.field(0xdc412, origin, 8);
            g[edx] = f.field(0xdc415, origin, 4);
        }
        s.xmm[0] = f.scalar(0xdc418, 0x46a0d0);
        f.store(0xdc420, g[esp] + 16, g[ecx]);
        s.set(ecx, f.read(0xdc424, g[esp] + 268, 1), 1);
        f.store(0xdc42b, g[esp] + 24, g[eax]);
        f.store(0xdc42f, g[esp] + 140, g[ecx], 1);
        g[eax] = g[esp] + 36;
        g[ecx] = g[edi];
        f.store(0xdc43c, g[esp] + 20, g[edx]);
        f.write_scalar(0xdc440, g[esp] + 92, s.xmm[0]);
        if (!native_frame_root_words::transfer_port(f, 0xdc446u, 0xdc44bu, g[ecx], g[eax]))
            call(0xdc446, 0xbc330);
        // Keep the location lookup's two records live until it returns.
        {
            const Fields location(s.memory, g[esp] + 240, 12);
            g[edx] = f.field(0xdc44b, location, 8);
            g[eax] = f.field(0xdc452, location, 0);
            g[ecx] = f.field(0xdc459, location, 4);
        }
        f.store(0xdc460, g[esp] + 64, g[edx]);
        f.store(0xdc464, g[esp] + 52, g[edx]);
        g[edx] = f.read(0xdc468, g[esp] + 204);
        f.store(0xdc46f, g[esp] + 68, g[edx]);
        f.store(0xdc473, g[esp] + 56, g[eax]);
        f.store(0xdc477, g[esp] + 60, g[ecx]);
        f.store(0xdc47b, g[esp] + 44, g[eax]);
        g[eax] = f.read(0xdc47f, g[esp] + 208);
        f.store(0xdc486, g[esp] + 48, g[ecx]);
        g[ecx] = f.read(0xdc48a, g[esp] + 212);
        f.push(0xdc491, none);
        g[edx] = g[esp] + 12;
        f.push(0xdc497, g[edx]);
        f.store(0xdc498, g[esp] + 80, g[eax]);
        f.store(0xdc49c, g[esp] + 84, g[ecx]);
        f.store(0xdc4a0, g[esp] + 40, g[edi]);
        call(0xdc4a4, 0xd91d0);
    }
    Word request() {
        g[esp] = flags.minus(g[esp], 248, 4);
        f.push(0xdc3c6, g[ebx]); f.push(0xdc3c7, g[ebp]);
        g[ebp] = f.read(0xdc3c8, g[esp] + 264);
        f.push(0xdc3cf, 1); f.push(0xdc3d1, g[ebp]); f.push(0xdc3d2, g[edi]);
        s.set(ecx, flags.logic(0, 1), 1);
        g[ebx] = g[esp] + 156;
        call(0xdc3dc, 0xbad60);
        flags.minus(g[ebp], none, 4);
        g[eax] = signed_word(g[eax]);
        if (flags.zf || !flags.logic(g[ebp], 4) || flags.logic(g[eax], 4)) submit();
        const Fields saved(s.memory, g[esp], 260);
        g[ebp] = f.pop(0xdc4a9, saved); g[ebx] = f.pop(0xdc4aa, saved);
        return f.finish(0xdc4b1, 248, 12, saved);
    }

    // Signed indices select 144-byte records. The callback is consulted
    // once per strictly better priority in the order the records occur.
    void records() {
        g[ecx] = f.read(0xde143, g[edi] + 4);
        g[esi] = flags.logic(0, 4);
        flags.logic(g[ecx], 4);
        f.store(0xde14a, g[esp] + 40, g[ecx]);
        if (flags.zf || flags.sf != flags.of) return;
        g[ecx] = f.read(0xde150, g[esp] + 28);
        g[edx] = f.read(0xde154, g[edi]);
        g[ebp] = f.read(0xde156, g[ecx] + 60);
        f.store(0xde159, g[esp] + 32, g[edx]);
        do {
            g[ecx] = f.read(0xde160, g[esp] + 32);
            g[ecx] = Word(std::int8_t(f.read(0xde164, g[ecx] + g[esi], 1)));
            g[ecx] = flags.shift(g[ecx]*9, 4, 4);
            {
                const Fields record(s.memory, g[ecx] + g[ebp], 4);
                g[edx] = signed_word(f.template field<2>(0xde16e, record, 0));
                g[ecx] = flags.plus(g[ecx], g[ebp], 4);
                flags.minus(g[edx], g[ebx], 4);
                if (flags.sf != flags.of) g[edi] = signed_word(f.template field<2>(0xde178, record, 2));
            }
            if (flags.sf != flags.of) {
                g[ebx] = g[edx];
                call(0xde17e, 0x1706f0);
                g[edi] = f.read(0xde183, g[esp] + 20);
                f.store(0xde187, g[esp] + 16, g[eax]);
                g[eax] = f.read(0xde18b, g[esp] + 36);
            }
            g[ecx] = f.read(0xde18f, g[esp] + 40);
            g[esi] = flags.increment(g[esi], 4, false);
            flags.minus(g[esi], g[ecx], 4);
        } while (flags.sf != flags.of);
        g[ebp] = f.read(0xde198, g[esp] + 16);
    }
    void groups() {
        g[ecx] = g[edx]*5;
        g[edx] = f.read(0xde11e, 0x52be5c);
        f.push(0xde124, g[edi]);
        g[edi] = f.read(0xde125, g[edx] + 68);
        g[ecx] = flags.shift(g[ecx], 5, 4);
        g[edx] = f.read(0xde12b, g[ecx] + g[edi] + 116);
        g[ecx] = flags.plus(g[ecx], g[edi], 4);
        flags.logic(g[edx], 4);
        if (!flags.zf && flags.sf == flags.of) {
            g[edi] = f.read(0xde135, g[ecx] + 112);
            g[edi] = flags.plus(g[edi], 72, 4);
            f.store(0xde13b, g[esp] + 20, g[edi]);
            f.store(0xde13f, g[esp] + 24, g[edx]);
            do {
                records();
                g[ecx] = f.read(0xde19c, g[esp] + 24);
                g[edi] = flags.plus(g[edi], 96, 4);
                g[ecx] = flags.increment(g[ecx], 4, true);
                f.store(0xde1a4, g[esp] + 20, g[edi]);
                f.store(0xde1a8, g[esp] + 24, g[ecx]);
            } while (!flags.zf);
        }
        g[edi] = this->pop(0xde1ae);
    }
    bool model() {
        if (flags.zf) return false;
        g[edx] = f.read(0xde0da, g[ecx] + 180);
        if (!flags.minus(g[edx], none, 4)) return false;
        g[ecx] = this->tag_offset(g[eax]);
        g[ecx] = this->tag(0xde0f4, g[esi], g[ecx]);
        g[ecx] = f.read(0xde0f8, g[ecx] + 36);
        if (!flags.minus(g[ecx], none, 4)) return false;
        g[ecx] = this->tag_offset(g[ecx]);
        g[ecx] = this->tag(0xde10d, g[esi], g[ecx]);
        g[edx] = flags.logic(g[edx] & 0xffff, 4);
        f.store(0xde117, g[esp] + 24, g[ecx]);
        return true;
    }
    Word priority() {
        g[esp] = flags.minus(g[esp], 28, 4);
        f.object_table(0xde093);
        g[eax] = this->object_offset(g[eax]);
        g[ecx] = f.body(0xde0a4, g[edx], g[eax]);
        g[eax] = f.read(0xde0a8, g[ecx]);
        f.push(0xde0aa, g[ebx]);
        g[eax] = flags.logic(g[eax] & 0xffff, 4);
        f.push(0xde0b0, g[ebp]);
        g[eax] = flags.shift(g[eax], 4, 4);
        f.push(0xde0b4, g[esi]);
        g[esi] = f.read(0xde0b5, 0x4f0414);
        g[eax] = this->tag(0xde0bb, g[esi], g[eax]);
        g[eax] = f.read(0xde0bf, g[eax] + 56);
        flags.minus(g[eax], none, 4);
        g[ebp] = 0x7fffffff;
        f.store(0xde0ca, g[esp] + 12, g[ebp]);
        g[ebx] = g[ebp];
        f.store(0xde0d0, g[esp] + 32, g[eax]);
        const bool bound = model();
        if (bound) groups();
        const Word pc = bound ? 0xde1af : 0xde1b8;
        const Fields saved(s.memory, g[esp], 44);
        g[esi] = f.pop(pc, saved);
        g[eax] = g[ebp];
        g[ebp] = f.pop(pc + 3, saved); g[ebx] = f.pop(pc + 4, saved);
        return f.finish(pc + 8, 28, 0, saved);
    }
    Word run() {
        if constexpr (Entry == 0xdc3c0) return request();
        else { static_assert(Entry == 0xde090); return priority(); }
    }
};
} // namespace halo2::native_update_common::actions
