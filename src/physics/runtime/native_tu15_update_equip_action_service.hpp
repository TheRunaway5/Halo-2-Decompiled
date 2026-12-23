#pragma once
#include "physics/runtime/native_tu15_frame_stores.hpp"
#include "physics/runtime/native_tu15_update_service.hpp"

namespace halo2::native_update_common::actions {

template<Word Entry, class State, class Route>
struct EquipActionService : Service<Entry, State, Route> {
    using Base = Service<Entry, State, Route>;
    using Base::f; using Base::s; using Base::g; using Base::flags; using Base::call;
    using Base::leave; using Base::pop; using Base::tag; using Base::tag_offset; using Base::object_offset;
    static constexpr Word active = 0x212, requested = 0x216, items = 0x218, stamps = 0x228;
    static constexpr Word headers = 0x4ecbd0, pose_duration = 0x3e88b439;
    static Word widen(Word value) { return Word(std::int8_t(value)); }
    bool test(Word value) { return flags.logic(value, 1) != 0; }

    Word put_away() {
        f.object_table(0xeaa60);
        f.push(0xeaa69, g[ebp]);
        g[ebp] = f.read(0xeaa6a, g[esp] + 8);
        g[eax] = flags.logic(g[ebp] & 0xffff, 4);
        g[ecx] = !test(g[ebx]);
        g[eax] *= 3;
        g[eax] = f.body(0xeaa7f, g[edx], g[eax]);
        f.push(0xeaa83, g[esi]);
        g[esi] = flags.logic(none, 4);
        s.set(ecx, widen(f.read(0xeaa87, g[eax] + active + g[ecx], 1)), 2);
        if (flags.minus(g[ecx], none, 2)) {
            g[edx] = signed_word(g[ecx]);
            g[esi] = f.read(0xeaa99, g[eax] + items + 4*g[edx]);
        }
        flags.minus(g[esi], none, 4);
        s.set(eax, 1, 1);
        f.store(0xeaaa5, g[esp] + 12, g[eax], 1);
        if (flags.zf) return leave(0xeab4b, 12, esi, ebp);

        s.set(eax, flags.minus(0, g[ebx] & 255, 1), 1);
        f.push(0xeaab3, g[edi]);
        g[eax] = flags.plus((g[ebx] & 255) ? 0xfafffaec : 0, 0x0d000539, 4);
        g[edi] = g[eax]; g[eax] = g[ebp];
        call(0xeaac4, 0x116720);
        const bool pending = test(g[eax]);
        g[eax] = f.read(0xeaacb, g[esp] + 20);
        if (pending && !test(g[eax])) return leave(0xeaad5, 12, edi, esi, ebp);
        s.set(ecx, f.read(0xeaadb, g[esp] + 24, 1), 1);
        if (test(g[ecx]) && test(g[eax])) return remove_immediately();
        f.push(0xeaae7, g[eax]); f.push(0xeaae8, g[esi]);
        call(0xeaae9, 0x105200);
        bool remove = true;
        if (test(g[eax])) {
            f.push(0xeaaf2, 0); g[eax] = g[ebp];
            call(0xeaaf6, 0xcabc0);
            s.set(eax, f.read(0xeaafb, g[esp] + 24, 1), 1);
            if (!test(g[eax])) {
                g[eax] = flags.plus((g[ebx] & 255) ? none : 0, 19, 4);
                g[ecx] = g[ebp];
                call(0xeab10, 0xf0d50);
            }
            g[ecx] = test(g[ebx]);
            f.push(0xeab1c, 0); f.push(0xeab1e, pose_duration);
            f.push(0xeab23, g[edi]); f.push(0xeab24, g[ebp]);
            g[ecx] = flags.logic((g[ecx] - 1) & 3, 4);
            call(0xeab29, 0x116570);
            if (!test(g[eax])) return remove_immediately();
            s.set(eax, f.read(0xeab32, g[esp] + 20, 1), 1);
            remove = test(g[eax]);
            f.store(0xeab38, g[esp] + 16, g[eax], 1);
        }
        if (remove) {
            f.push(0xeab3e, g[ebp]); s.set(eax, g[ebx], 1);
            call(0xeab41, 0xea9b0);
        }
        s.set(eax, f.read(0xeab46, g[esp] + 16, 1), 1);
        return leave(0xeab4a, 12, edi, esi, ebp);
    }
    Word remove_immediately() {
        f.push(0xeab50, g[ebp]); s.set(eax, g[ebx], 1);
        f.store(0xeab53, g[esp] + 20, 1, 1);
        call(0xeab58, 0xea9b0);
        s.set(eax, f.read(0xeab5d, g[esp] + 16, 1), 1);
        return leave(0xeab61, 12, edi, esi, ebp);
    }

    // Check both hands before dereferencing the requested inventory slot.
    bool resolve_item() {
        g[ecx] = flags.logic(0, 4);
        do {
            g[edi] = widen(f.read(0xead10, g[esi] + active + g[ecx], 1));
            if (!flags.minus(g[edi], g[eax], 4)) return false;
            g[ecx] = flags.increment(g[ecx], 4, false);
            flags.minus(g[ecx], 2, 4);
        } while (flags.sf != flags.of);
        g[edi] = f.read(0xead26, g[esi] + items + 4*g[eax]);
        if (!flags.minus(g[edi], none, 4)) return false;
        g[eax] = object_offset(g[edi]);
        g[ecx] = f.body(0xead3c, g[edx], g[eax]);
        g[edx] = f.read(0xead40, g[ecx]);
        g[eax] = f.read(0xead42, 0x4f0414);
        g[edx] = tag_offset(g[edx]);
        g[eax] = tag(0xead50, g[eax], g[edx]);
        g[ecx] = f.read(0xead54, g[eax] + 0x288);
        f.store(0xead5a, g[esp] + 16, g[ecx]);
        g[ecx] = flags.logic(f.read(0xead5e, g[esp] + 24), 4);
        f.store(0xead64, g[esp] + 28, g[eax]);
        if (!flags.zf) f.store(0xead6a, g[esp] + 16, 0x0400054b);
        g[edx] = f.read(0xead72, g[eax] + 0x28c);
        g[eax] = f.read(0xead78, g[esp] + 16);
        g[ecx] = f.read(0xead7c, g[esp] + 48);
        f.push(0xead80, g[edx]); f.push(0xead81, g[eax]); f.push(0xead82, g[ecx]);
        g[eax] = g[ebp];
        call(0xead85, 0x1123b0);
        if (!test(g[eax])) {
            s.set(eax, f.read(0xead8e, g[esp] + 44, 1), 1);
            if (!test(g[eax])) return flags.minus(f.read(0xead96, g[esi] + 0x1fc, 2), none, 2);
        }
        g[edx] = f.read(0xeadb1, g[esp] + 28);
        g[eax] = f.read(0xeadb5, g[edx] + 0x28c);
        f.push(0xeadbb, g[eax]);
        g[eax] = f.read(0xeadbc, g[esp] + 20);
        f.push(0xeadc0, g[ebp]); s.set(ecx, g[ebx], 1);
        call(0xeadc3, 0x112420);
        return true;
    }
    void attach() {
        g[ecx] = f.read(0xeadc8, g[esp] + 20);
        f.push(0xeadcc, g[ecx]); f.push(0xeadcd, g[ebp]);
        call(0xeadce, 0xd2db0);
        {
            const Fields slot(s.memory, g[esp] + 20, 16);
            g[eax] = f.field(0xeadd3, slot, 12);
            g[edx] = f.field(0xeadd7, slot, 0);
        }
        g[ecx] = f.read(0xeaddb, 0x51df54);
        f.store(0xeade1, g[esi] + active + g[edx], g[eax], 1);
        g[edx] = f.read(0xeade8, g[ecx] + 8);
        f.store(0xeadeb, g[esi] + stamps + 4*g[eax], g[edx]);
        g[eax] = f.read(0xeadf2, g[esp] + 36);
        f.push(0xeadf6, g[eax]); g[ecx] = g[ebp];
        call(0xeadf9, 0xf0e00);
        {
            const Fields mode(s.memory, g[esp] + 52, 8);
            g[ecx] = f.field(0xeadfe, mode, 0);
            g[edx] = f.field(0xeae02, mode, 4);
        }
        f.push(0xeae06, g[ecx]); f.push(0xeae07, g[edx]);
        f.store(0xeae08, g[esp] + 52, g[eax], 1);
        call(0xeae0c, 0x105010);
        s.set(eax, f.read(0xeae11, g[esp] + 56, 1), 1);
        if (!test(g[eax])) {
            test(g[ebx]);
            s.set(ecx, f.read(0xeae1b, g[esp] + 44, 1), 1);
            g[eax] = flags.zf ? 21 : 20;
            if (test(g[ecx])) g[eax] = 22;
            g[ecx] = g[ebp];
            call(0xeae36, 0xf0d50);
        }
        f.push(0xeae3b, 0); g[eax] = g[ebp];
        call(0xeae3f, 0xcabc0);
    }

    void start_pose(bool overheated) {
        const Word pc = overheated ? 0xeaea2 : 0xeaed1;
        g[ecx] = test(g[ebx]);
        if (overheated) s.set(eax, g[ebx], 1);
        f.push(pc, 0); f.push(pc + 2, pose_duration);
        g[ecx] = flags.logic((g[ecx] - 1) & 3, 4);
        const Word alternate = overheated ? 0xfafffb36 : 0xfafffaed;
        const Word standard = overheated ? 0x15000538 : 0x0a000537;
        const unsigned key = overheated ? eax : ebx;
        g[key] = flags.plus((g[ebx] & 255) ? alternate : 0, standard, 4);
        const Word args = overheated ? 0xeaebb : 0xeaeec;
        f.push(args, g[key]); f.push(args + 1, g[ebp]);
        call(args + 2, 0x116570);
    }
    bool ready() {
        s.xmm[0] = _mm_setzero_ps();
        g[eax] = flags.logic(none, 4);
        using Field = native_frame_stores::Field;
        static constexpr Field clear[]{{0xeae4a,0,4,none}, {0xeae50,4,4,none}, {0xeae56,8,4,none}};
        native_frame_stores::publish(f, g[esi] + 0x1c8, clear);
        s.set(eax, f.read(0xeae5c, g[esp] + 52, 1), 1);
        test(g[eax]);
        static constexpr Field reset[]{{0xeae62,4,4,0}, {0xeae6a,8,4,0}, {0xeae72,0,2,0}};
        native_frame_stores::publish(f, g[esi] + 0x1e0, reset);
        if (!flags.zf) return false;
        g[eax] = flags.logic(f.read(0xeae81, g[esp] + 24), 4);
        if (!flags.zf && test(g[ebx])) return false;
        s.set(eax, f.read(0xeae91, g[esp] + 44, 1), 1);
        if (test(g[eax])) {
            start_pose(true);
            if (test(g[eax])) return false;
        }
        start_pose(false);
        return true;
    }
    Word equip() {
        g[esp] = flags.minus(g[esp], 24, 4);
        f.push(0xeac73, g[ebx]); g[ebx] = g[eax];
        f.push(0xeac76, g[ebp]);
        g[ebp] = f.read(0xeac77, g[esp] + 36);
        g[eax] = flags.shift(object_offset(g[ebp]), 2, 4);
        g[ecx] = !test(g[ebx]);
        f.push(0xeac8f, g[esi]); f.push(0xeac90, g[edi]);
        g[edi] = f.read(0xeac91, headers);
        g[edx] = f.read(0xeac97, g[edi] + 0x44);
        g[esi] = f.read(0xeac9a, g[edx] + g[eax] + 8);
        f.store(0xeac9e, g[esp] + 20, g[ecx]);
        g[ecx] = g[edx];
        g[eax] = f.read(0xeaca4, g[ecx] + g[eax] + 8);
        g[ecx] = test(g[ebx]);
        g[edi] = flags.logic(none, 4);
        f.store(0xeacb2, g[esp] + 36, g[ecx]);
        s.set(ecx, widen(f.read(0xeacb6, g[eax] + requested + g[ecx], 1)), 2);
        if (flags.minus(g[ecx], none, 2)) {
            g[ecx] = signed_word(g[ecx]);
            g[edi] = f.read(0xeacc8, g[eax] + items + 4*g[ecx]);
        }
        s.set(ecx, f.read(0xeaccf, g[esi] + 0xaa, 1), 1);
        g[eax] = flags.minus(g[edi], none, 4) != 0;
        f.store(0xeacdd, g[esp] + 24, g[eax]);
        g[eax] = flags.shift(1, g[ecx] & 255, 4);
        g[ecx] = f.read(0xeace8, g[esp] + 20);
        g[eax] = flags.right(g[eax], 1, 4, false);
        s.set(eax, flags.logic(g[eax] & 1, 1), 1);
        f.store(0xeacf0, g[esp] + 44, g[eax], 1);
        g[eax] = widen(f.read(0xeacf4, g[esi] + requested + g[ecx], 1));
        flags.minus(g[eax], none, 4);
        f.store(0xeacff, g[esp] + 32, g[eax]);
        Word pc = 0xeada7;
        if (flags.zf || !resolve_item()) {
            f.push(0xeada0, g[ebx]); f.push(0xeada1, g[ebp]);
            call(0xeada2, 0xeab70);
        } else {
            attach();
            if (ready()) pc = 0xeaef3;
        }
        g[edi] = pop(pc); g[esi] = pop(pc + 1);
        g[ebp] = pop(pc + 2); g[ebx] = pop(pc + 3);
        g[esp] = flags.plus(g[esp], 24, 4);
        return leave(pc + 7, 16);
    }

    void clear(Word site, Word mode) {
        g[edi] = mode ? mode : flags.logic(0, 4);
        g[ecx] = g[ebp];
        call(site, 0xe8f10);
    }
    bool available() {
        f.push(0xeaf61, g[ebp]); call(0xeaf62, 0x113190);
        if (test(g[eax])) return false;
        g[eax] = f.read(0xeaf6f, headers);
        g[ecx] = f.read(0xeaf74, g[eax] + 0x44);
        g[edx] = f.read(0xeaf77, g[ecx] + g[esi] + 8);
        g[eax] = flags.right(f.read(0xeaf7b, g[edx] + 0x134), 25, 4, false);
        if (test(g[eax] & 1)) return false;
        g[ecx] = 22; g[eax] = g[ebp];
        call(0xeaf93, 0xe9530);
        if (test(g[eax])) return false;
        g[ecx] = f.read(0xeafa0, g[esp] + 24);
        return true;
    }
    bool can_select() {
        // Reload the header array after checking availability. A callback can
        // replace the current object while leaving the original one readable.
        g[edx] = f.read(0xeafa4, headers);
        g[eax] = f.read(0xeafaa, g[edx] + 0x44);
        g[esi] = f.read(0xeafad, g[eax] + g[esi] + 8);
        s.set(eax, widen(f.read(0xeafb1, g[esi] + requested + g[ecx], 1)), 2);
        g[edx] = flags.logic(none, 4);
        if (flags.minus(g[eax], 0xffff, 2)) {
            g[edx] = signed_word(g[eax]);
            g[edx] = f.read(0xeafc6, g[esi] + items + 4*g[edx]);
        }
        if (!flags.minus(f.read(0xeafcd, g[edi] + requested + g[ecx], 1), 255, 1)) return true;
        if (!flags.minus(g[edx], none, 4)) return false;
        f.push(0xeafe0, none); f.push(0xeafe2, g[ebp]);
        call(0xeafe3, 0xcfb80);
        return test(g[eax]);
    }
    Word defer_selection() {
        g[eax] = f.read(0xeb055, g[esp] + 16);
        s.set(ebx, flags.minus(0, g[ebx] & 255, 1), 1);
        g[edi] = pop(0xeb05b); g[esi] = pop(0xeb05c); g[ebp] = pop(0xeb05d);
        g[ebx] = flags.plus((g[ebx] & 255) ? 0xfffffff6 : 0, 18, 4);
        g[ecx] = g[ebx];
        g[edx] = flags.right(g[ecx], 5, 4, true);
        g[eax] += 4 + 4*g[edx];
        g[ecx] = flags.logic(g[ecx] & 31, 4);
        g[edx] = flags.shift(1, g[ecx], 4);
        g[ecx] = f.read(0xeb07b, g[eax]);
        g[ebx] = pop(0xeb07d);
        g[ecx] = flags.logic(g[ecx] | g[edx], 4);
        f.store(0xeb080, g[eax], g[ecx]);
        s.set(eax, 1, 1);
        return leave(0xeb084, 8, ecx);
    }
    Word reject() {
        s.set(eax, flags.logic(0, 1), 1);
        return leave(0xeb08a, 8, edi, esi, ebp, ebx, ecx);
    }
    Word select() {
        f.push(0xeaf00, g[ecx]);
        g[edx] = f.read(0xeaf01, g[esp] + 12);
        f.push(0xeaf05, g[ebx]); f.push(0xeaf06, g[ebp]);
        g[ebp] = f.read(0xeaf07, g[esp] + 16);
        g[eax] = flags.logic(g[ebp] & 0xffff, 4);
        f.push(0xeaf12, g[esi]);
        g[esi] = g[eax]*3;
        g[eax] = f.read(0xeaf16, headers);
        g[ecx] = f.read(0xeaf1b, g[eax] + 0x44);
        g[esi] = flags.shift(g[esi], 2, 4);
        f.push(0xeaf21, g[edi]);
        g[edi] = f.read(0xeaf22, g[ecx] + g[esi] + 8);
        g[eax] = signed_word(f.read(0xeaf26, g[edi] + 0x346, 2));
        g[ecx] = f.read(0xeaf2d, g[edx]);
        g[eax] = flags.plus(g[eax], g[edi], 4);
        s.set(ebx, g[ecx] == 8, 1);
        g[ecx] = !test(g[ebx]);
        f.store(0xeaf3e, g[esp] + 16, g[eax]);
        s.set(eax, flags.logic(0, 1), 1);
        flags.minus(f.read(0xeaf44, g[edx] + 4, 1), 0, 1);
        f.store(0xeaf47, g[esp] + 24, g[ecx]);
        if (flags.zf) {
            s.set(edx, f.read(0xeaf4d, g[edi] + requested + g[ecx], 1), 1);
            if (!flags.minus(g[edx] & 255, f.read(0xeaf54, g[edi] + active + g[ecx], 1), 1))
                return leave(0xeb08a, 8, edi, esi, ebp, ebx, ecx);
            if (!available()) return reject();
        }
        if (!can_select()) return reject();
        clear(0xeaff4, 0); clear(0xeb000, 10); clear(0xeb00c, 27); clear(0xeb018, 22);
        g[esi] = f.read(0xeb01d, g[esp] + 28);
        {
            const Fields input(s.memory, g[esi] + 4, 2);
            g[eax] = flags.logic(0, 4);
            s.set(eax, f.template field<1>(0xeb023, input, 1), 1);
            g[ecx] = flags.logic(0, 4);
            s.set(ecx, f.template field<1>(0xeb028, input, 0), 1);
        }
        f.push(0xeb02b, g[eax]); f.push(0xeb02c, g[ecx]); f.push(0xeb02d, g[ebp]);
        call(0xeb02e, 0xeaa60);
        if (!test(g[eax])) return defer_selection();
        g[eax] = flags.logic(0, 4);
        s.set(eax, f.read(0xeb039, g[esi] + 5, 1), 1);
        f.push(0xeb03c, g[eax]); f.push(0xeb03d, g[eax]);
        f.push(0xeb03e, 0x07000101); f.push(0xeb043, g[ebp]);
        s.set(eax, g[ebx], 1);
        call(0xeb046, 0xeac70);
        g[edi] = pop(0xeb04b); g[esi] = pop(0xeb04c); g[ebp] = pop(0xeb04d);
        s.set(eax, 1, 1);
        return leave(0xeb050, 8, ebx, ecx);
    }
    Word run() {
        if constexpr (Entry == 0xeaa60) return put_away();
        else if constexpr (Entry == 0xeac70) return equip();
        else { static_assert(Entry == 0xeaf00); return select(); }
    }
};

} // namespace halo2::native_update_common::actions
