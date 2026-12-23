#pragma once
#include "physics/runtime/native_tu15_update_service.hpp"
#include "physics/runtime/native_tu15_node_rebuild_transfer.hpp"

namespace halo2::native_update_common::actions {

template<Word Entry, class State, class Route>
struct ScaleService : Service<Entry, State, Route> {
    using Base = Service<Entry, State, Route>;
    using Base::f; using Base::s; using Base::g; using Base::flags;
    using Base::call; using Base::pop; using Base::leave;

    // The item's initial pose is published before the scale callback. In
    // particular the three source components can alias the destination.
    Word initialize() {
        auto &x = s.xmm;
        g[eax] = f.read(0xfa820, g[esp] + 4);
        x[0] = _mm_setzero_ps();
        f.push(0xfa827, g[ebx]);
        g[ecx] = g[eax] & 0xffff;
        g[edx] = this->object_offset(g[eax]);
        f.push(0xfa833, g[esi]);
        g[esi] = f.read(0xfa834, 0x4ecbd0);
        g[ecx] = f.read(0xfa83a, g[esi] + 68);
        f.push(0xfa83d, g[edi]);
        g[edx] = flags.shift(g[edx], 2, 4);
        g[ecx] = f.read(0xfa841, g[ecx] + g[edx] + 8);
        const Word item = g[ecx];
        f.store(0xfa845, item + 4, flags.logic(f.read(0xfa845, item + 4) | 0x1000, 4));
        f.write_scalar(0xfa84c, item + 0x164, x[0]);
        x[0] = f.scalar(0xfa854, 0x46a0d0);
        f.write_scalar(0xfa85c, item + 0x168, x[0]);
        g[edi] = flags.logic(none, 4);
        f.store(0xfa867, item + 0x14c, g[edi]);
        f.store(0xfa86d, item + 0x154, g[edi]);
        g[edi] = f.read(0xfa873, 0x474d10);
        g[ebx] = f.read(0xfa879, g[edi]);
        g[ecx] = flags.plus(item, 0x158, 4);
        f.store(0xfa881, g[ecx], g[ebx]);
        g[ebx] = f.read(0xfa883, g[edi] + 4);
        f.store(0xfa886, g[ecx] + 4, g[ebx]);
        g[edi] = f.read(0xfa889, g[edi] + 8);
        f.store(0xfa88c, g[ecx] + 8, g[edi]);
        g[ecx] = f.read(0xfa88f, g[esi] + 68);
        g[edx] = f.read(0xfa892, g[ecx] + g[edx] + 8);
        g[ecx] = f.read(0xfa896, 0x51df54);
        g[ecx] = f.read(0xfa89c, g[ecx] + 8);
        f.store(0xfa89f, g[edx] + 0x150, g[ecx]);
        call(0xfa8a5, 0xfd100);
        const Fields stack(s.memory, g[esp], 16);
        g[edi] = f.pop(0xfa8aa, stack);
        g[esi] = f.pop(0xfa8ab, stack);
        s.set(eax, 1, 1);
        g[ebx] = f.pop(0xfa8ae, stack);
        f.pop(0xfa8af, stack);
        g[esp] += 12;
        return 0;
    }

    Word choose() {
        auto &x = s.xmm;
        g[edx] = f.read(0xfd100, 0x4ecbd0);
        g[edx] = f.read(0xfd106, g[edx] + 68);
        x[3] = f.scalar(0xfd109, 0x46a0d0);
        g[ecx] = this->object_offset(g[eax]);
        g[ecx] = f.body(0xfd11c, g[edx], g[ecx]);
        if (!flags.logic(f.read(0xfd120, g[ecx] + 0x12c, 1) & 1, 1)) {
            g[ecx] = f.read(0xfd129, g[ecx]);
            g[edx] = f.read(0xfd12b, 0x4f0414);
            g[ecx] = this->tag_offset(g[ecx]);
            g[ecx] = this->tag(0xfd13a, g[edx], g[ecx]);
            g[edx] = f.read(0xfd13e, 0x4f3218);
            const bool alternate = flags.minus(f.read(0xfd144, g[edx] + 8), 2, 4);
            x[0] = alternate ? f.scalar(0xfd154, g[ecx] + 0xc8) : f.scalar(0xfd14a, g[ecx] + 0xc4);
            flags.scalar_compare(x[0], f.scalar(0xfd15c, 0x46a0e8), false);
            if (!flags.cf && !flags.zf) {
                x[3] = f.scalar(0xfd165, 0x46a0cc);
                flags.scalar_compare(x[3], x[0], false);
                if (flags.cf || flags.zf) {
                    x[3] = f.scalar(0xfd172, 0x46a0e4);
                    flags.scalar_compare(x[0], x[3], false);
                    if (flags.cf || flags.zf) x[3] = x[0];
                }
            }
        }
        f.push(0xfd182, 0);
        call(0xfd184, 0xb96b0);
        return leave(0xfd189, 0);
    }

    void rescale_motion() {
        auto &x = s.xmm;
        g[eax] = f.read(0xb9703, g[esp] + 12);
        f.push(0xb9707, g[eax]);
        call(0xb9708, 0xbc380);
        g[eax] = signed_word(f.read(0xb970d, g[edi] + 0x10e, 2));
        x[1] = f.scalar(0xb9714, g[eax] + g[edi] + 28);
        g[eax] = flags.plus(g[eax], g[edi], 4);
        x[2] = _mm_div_ss(x[2], x[3]);
        x[0] = x[2];
        x[1] = mul_ss(x[1], x[0]);
        f.write_scalar(0xb9727, g[eax] + 28, x[1]);
        for (Word i = 0; i < 3; ++i) {
            const Word address = g[eax] + 16 + 4*i;
            x[1] = f.scalar(0xb972c + 14*i, address);
            x[1] = mul_ss(x[1], x[0]);
            f.write_scalar(0xb9735 + 14*i, address, x[1]);
        }
    }
    void rebuild_nodes() {
        if (native_node_rebuild_transfer::submit(f, native_node_rebuild_transfer::Caller::scale, g[esi])) {
            if (!admitted<0xb96b0>(s, f.cursor)) throw moves::Resume{0xb975c};
            return;
        }
        f.push(0xb9756, g[esi]);
        call(0xb9757, 0xbf050);
    }
    Word assign() {
        auto &x = s.xmm;
        f.push(0xb96b0, g[esi]);
        g[esi] = g[eax];
        if (!flags.minus(g[esi], none, 4)) return leave(0xb975d, 4, esi);
        flags.scalar_compare(x[3], f.scalar(0xb96bc, 0x46a0e8), false);
        if (flags.cf || flags.zf) return leave(0xb975d, 4, esi);
        f.object_table(0xb96c9);
        g[eax] = flags.shift(this->object_offset(g[eax]), 2, 4);
        f.push(0xb96dd, g[edi]);
        g[edi] = f.read(0xb96de, g[eax] + g[edx] + 8);
        x[2] = f.scalar(0xb96e2, g[edi] + 0xa0);
        f.write_scalar(0xb96ea, g[edi] + 0xa0, x[3]);
        g[ecx] = f.read(0xb96f2, g[ecx] + 68);
        g[edx] = f.read(0xb96f5, g[eax] + g[ecx] + 8);
        if (flags.minus(f.read(0xb96f9, g[edx] + 0x112, 2), none, 2)) rescale_motion();
        rebuild_nodes();
        return leave(0xb975c, 4, edi, esi);
    }

    Word run() {
        if constexpr (Entry == 0xfa820) return initialize();
        else if constexpr (Entry == 0xfd100) return choose();
        else { static_assert(Entry == 0xb96b0); return assign(); }
    }
};
} // namespace halo2::native_update_common::actions
