#pragma once
#include "physics/runtime/native_tu15_frame_search.hpp"
#include "physics/runtime/native_tu15_update_service.hpp"

namespace halo2::native_update_common::actions {
template<Word Entry, class State, class Route>
struct RecordChoices : Service<Entry, State, Route> {
    using Base = Service<Entry, State, Route>;
    using Base::f; using Base::s; using Base::g; using Base::flags;
    using Base::call; using Base::pop; using Base::leave; using Base::tag; using Base::tag_offset;

    // 1E33D0 searches a mode, a class within it and finally its named
    // entry. Each child can return a new table or install an observer.
    void next_record(Word site, Word key, Word stride) {
        const auto table = g[eax] + 4;
        if (!native_frame_search::lookup(f, g, {table, key, stride, site + 12})) {
            f.push(site, stride);
            f.push(site + 2, key);
            g[eax] = flags.plus(g[eax], 4, 4);
            f.push(site + 6, g[eax]);
            call(site + 7, 0x1e5810);
        }
    }

    Word run() {
        static_assert(Entry == 0x1e33d0);
        f.push(0x1e33d0, g[esi]);
        auto initial = g;
        initial[ecx] += 0x34;
        initial[esi] = 0;
        if (!native_frame_search::lookup(f, initial, {initial[ecx], g[eax], 0x14, 0x1e33df})) {
            f.push(0x1e33d1, 0x14);
            f.push(0x1e33d3, g[eax]);
            g[ecx] = flags.plus(g[ecx], 0x34, 4);
            f.push(0x1e33d7, g[ecx]);
            g[esi] = flags.logic(0, 4);
            call(0x1e33da, 0x1e5810);
        }
        if (flags.logic(g[eax], 4)) {
            f.reached(0);
            g[edx] = f.read(0x1e33e3, g[esp] + 8);
            next_record(0x1e33e7, g[edx], 0x14);
            if (flags.logic(g[eax], 4)) {
                f.reached(1);
                g[ecx] = f.read(0x1e33f7, g[esp] + 12);
                next_record(0x1e33fb, g[ecx], 0x34);
                return leave(0x1e3407, 8, esi);
            }
        }
        g[eax] = g[esi];
        return leave(0x1e340d, 8, esi);
    }

    void resolve_graph(bool variant) {
        const Word pc = variant ? 0x1d3572 : 0x1d3555;
        f.push(pc, 0);
        f.push(pc + 2, 0);
        f.push(pc + 4, 0);
        f.push(pc + 6, g[edx]);
        f.push(pc + 7, g[ecx]);
        g[ecx] = f.read(pc + 8, g[ebp] + 0x70);
        f.push(pc + 11, g[ecx]);
        g[edx] = g[esp] + (variant ? 0x30 : 0x2c);
        f.push(pc + 16, g[edx]);
        f.push(pc + 17, g[eax]);
        g[eax] = g[edi];
        call(pc + 20, variant ? 0x1e3f30 : 0x1e3420);
        g[eax] = f.read(pc + 25, g[eax]);
    }

    bool resolve_record(bool alternate) {
        const Word pc = alternate ? 0x1d3596 : 0x1d358f;
        const Word offset = alternate ? 0x44 : 0x3c;
        const Word stride = alternate ? 0x14 : 0x28;
        if (!native_frame_search::lookup(f, g, {g[eax] + offset, g[edi], stride, 0x1d35a2})) {
            f.push(pc, stride);
            g[eax] = flags.plus(g[eax], offset, 4);
            f.push(0x1d359b, g[edi]);
            f.push(0x1d359c, g[eax]);
            call(0x1d359d, 0x1e5810);
        }
        if (!flags.logic(g[eax], 4)) return false;
        g[eax] = f.read(0x1d35a6, g[eax] + 4);
        return true;
    }

    // An unset selection clears the old channel, retaining the child's
    // one-byte status and the original default weight (including its bits).
    void reset() {
        s.xmm[0] = _mm_setzero_ps();
        g[eax] = flags.logic(0, 4);
        f.store(0x1d35fa, g[esi], g[ecx]);
        f.store(0x1d35fc, g[esi] + 4, g[ecx], 2);
        f.store(0x1d3600, g[esi] + 6, g[ecx], 2);
        f.store(0x1d3604, g[esi] + 0x1c, 0);
        const auto weight = f.read(0x1d3609, 0x46a0d0);
        s.xmm[0] = _mm_set_ss(std::bit_cast<float>(weight));
        f.store(0x1d3611, g[esi] + 0x10, 0, 1);
        f.store(0x1d3614, g[esi] + 0x11, 0, 1);
        f.store(0x1d3617, g[esi] + 0x12, 0, 2);
        f.store(0x1d361b, g[esi] + 0x14, 0, 2);
        f.store(0x1d361f, g[esi] + 0x16, 0, 2);
        s.set(eax, f.read(0x1d3623, g[esp] + 0x24, 1), 1);
        f.store(0x1d3627, g[esi] + 0x18, weight);
        f.store(0x1d362c, g[esi] + 8, g[ecx]);
        f.store(0x1d362f, g[esi] + 12, g[ecx], 1);
        f.store(0x1d3632, g[esi] + 13, g[ecx], 1);
        f.store(0x1d3635, g[esi] + 14, g[ecx], 2);
    }

    template<class Branch>
    bool resolve(Branch branch) {
        f.push(0x1d353a, g[ebx]);
        s.set(ebx, f.read(0x1d353b, g[esi] + 14, 1), 1);
        f.store(0x1d353e, g[esp] + 16, g[ebx], 1);
        g[ebx] = Word(std::int32_t(std::bit_cast<std::int8_t>(std::uint8_t(g[ebx]))));
        flags.minus(g[ebx], 5, 4);
        if (!flags.cf && !flags.zf) return false;
        switch (branch(f.read(0x1d354e, 0x1d3644 + g[ebx] * 4), s.image)) {
        case 0x1d3555: f.reached(0); resolve_graph(false); return true;
        case 0x1d3572: f.reached(1); resolve_graph(true); return true;
        case 0x1d358f: f.reached(2); return resolve_record(false);
        case 0x1d3596: f.reached(3); return resolve_record(true);
        case 0x1d35f2: return false;
        default: throw std::runtime_error("Required original solver dispatch target unavailable");
        }
    }

    bool unchanged() {
        const Fields old(s.memory, g[esp] + 12, 4);
        if (flags.minus(g[eax], f.template field<2>(0x1d35ba, old, 0), 2)) return false;
        return !flags.minus(g[edx], f.template field<2>(0x1d35c1, old, 2), 2);
    }

    bool install() {
        g[ecx] = f.read(0x1d35d3, g[esp] + 16);
        g[ebx] = f.read(0x1d35d7, g[esi] + 0x12, 2);
        f.push(0x1d35db, g[ecx]);
        f.push(0x1d35dc, none);
        f.push(0x1d35de, none);
        f.push(0x1d35e0, g[edi]);
        f.push(0x1d35e1, g[eax]);
        f.push(0x1d35e2, g[esi]);
        g[eax] = g[ebp];
        call(0x1d35e5, 0x1d36c0);
        flags.logic(g[eax], 1);
        f.store(0x1d35ec, g[esp] + 0x24, g[eax], 1);
        return !flags.zf;
    }

    Word finish() {
        g[edi] = pop(0x1d363a);
        g[ebp] = pop(0x1d363b);
        g[esp] = flags.plus(g[esp], 0x14, 4);
        return leave(0x1d363f, 4);
    }

    template<class Branch>
    Word refresh(Branch branch) {
        g[esp] = flags.minus(g[esp], 0x14, 4);
        f.push(0x1d34e3, g[ebp]);
        g[ebp] = f.read(0x1d34e4, g[esp] + 0x1c);
        f.push(0x1d34e8, g[edi]);
        g[edi] = f.read(0x1d34e9, g[esi]);
        s.set(eax, flags.logic(0, 1), 1);
        flags.minus(g[edi], none, 4);
        f.store(0x1d34f0, g[esp] + 0x20, g[eax], 1);
        if (flags.zf || !flags.minus(f.read(0x1d34fa, g[esi] + 6, 2), none, 2)) return finish();
        g[eax] = f.read(0x1d3505, g[ebp] + 0x68);
        g[edi] = f.read(0x1d3508, moves::animation::globals::tag_instances);
        g[eax] = tag_offset(g[eax]);
        constexpr Word use_default = 0x07000101;
        flags.minus(g[ecx], use_default, 4);
        g[eax] = tag(0x1d351c, g[edi], g[eax]);
        g[edi] = f.read(0x1d3520, g[esi] + 4);
        f.store(0x1d3523, g[esp] + 8, g[edi]);
        g[edi] = f.read(0x1d3527, g[esi] + 8);
        if (flags.zf) g[ecx] = f.read(0x1d352c, g[ebp] + 0x74);
        if (!flags.minus(g[edx], use_default, 4)) g[edx] = f.read(0x1d3537, g[ebp] + 0x78);

        bool clear = true;
        if (resolve(branch)) {
            g[edx] = flags.right(g[eax], 16, 4, false);
            g[ecx] = flags.logic(none, 4);
            flags.minus(g[edx], g[ecx], 2);
            f.store(0x1d35b4, g[esp] + 0x18, g[eax]);
            if (!flags.zf) {
                if (unchanged()) {
                    f.reached(4);
                    g[ebx] = pop(0x1d35c8);
                    g[edi] = pop(0x1d35c9);
                    s.set(eax, 1, 1);
                    g[ebp] = pop(0x1d35cc);
                    g[esp] = flags.plus(g[esp], 0x14, 4);
                    return leave(0x1d35d0, 4);
                }
                f.reached(5);
                clear = !install();
            }
        }
        if (clear) {
            g[ecx] = flags.logic(none, 4);
            reset();
        }
        g[ebx] = pop(0x1d3639);
        return finish();
    }
};

template<class State, class Reference, class Route, class Branch>
Word refresh_record(State &s, Reference reference, Route route, Branch branch) {
    return execute<0x1d34e0>(s, reference, [&](moves::Frame<State> &frame) {
        return RecordChoices<0x1d34e0, State, Route>{{{frame, route}}}.refresh(branch);
    });
}
} // namespace halo2::native_update_common::actions
