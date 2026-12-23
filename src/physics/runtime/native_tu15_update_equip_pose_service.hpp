#pragma once
#include "halo2/source_weapon_animation_query_symbols_tu15.hpp"
#include "physics/runtime/native_tu15_update_service.hpp"

namespace halo2::native_update_common::actions {

template<Word Entry, class State, class Route>
struct EquipPoseService : Service<Entry, State, Route> {
    using Base = Service<Entry, State, Route>;
    using Base::f; using Base::s; using Base::g; using Base::flags; using Base::call;
    using Base::leave; using Base::pop; using Base::tag; using Base::tag_offset; using Base::object_offset;
    static constexpr Word default_class = 0x07000001, dual = 0x0400054b, retained = 0x07000101;

    // A mounted unit can inherit the parent's active item class. TU1.5
    // retains the authored selector and only qualifies the copied lookup.
    void mounted_item() {
        g[ecx] = object_offset(g[esi]);
        g[edx] = g[ebx];
        g[esi] = f.body(0xeabc0, g[edx], g[ecx]);
        g[ecx] = tag_offset(f.read(0xeabc4, g[esi]));
        f.push(0xeabcf, g[ebp]);
        g[ebp] = f.read(0xeabd0, 0x4f0414);
        g[edx] = tag(0xeabd6, g[ebp], g[ecx]);
        g[ecx] = signed_word(g[edi]);
        g[edi] = f.read(0xeabdd, g[edx] + 0x1cc);
        g[ecx] = flags.plus(flags.product(g[ecx], 0xb0), g[edi], 4);
        s.set(edi, Word(std::int8_t(f.read(0xeabeb, g[esi] + 0x212, 1))), 2);
        g[edx] = flags.logic(none, 4);
        if (flags.minus(g[edi], none, 2)) {
            g[edx] = signed_word(g[edi]);
            g[edx] = f.read(0xeabff, g[esi] + 0x218 + g[edx]*4);
        }
        g[esi] = f.read(0xeac06, g[ecx]);
        g[ecx] = flags.right(g[esi], 3, 4, false);
        if (flags.logic(g[ecx] & 1, 1)) {
            g[ecx] = flags.right(g[esi], 2, 4, false);
            if (!flags.logic(g[ecx] & 1, 1) && flags.minus(g[edx], none, 4)) {
                g[edx] = object_offset(g[edx]);
                g[eax] = f.body(0xeac2a, g[ebx], g[edx]);
                g[ecx] = tag_offset(f.read(0xeac2e, g[eax]));
                g[ecx] = tag(0xeac39, g[ebp], g[ecx]);
                {
                    const Fields selectors(s.memory, g[ecx] + 0x288, 8);
                    g[edx] = f.field(0xeac3d, selectors, 4);
                    g[eax] = f.field(0xeac43, selectors, 0);
                }
                f.store(0xeac49, g[esp] + 16, g[edx]);
            }
        }
        g[ebp] = pop(0xeac4d);
    }
    Word mounted() {
        f.push(0xeab70, g[ecx]);
        g[eax] = f.read(0xeab71, g[esp] + 8);
        g[edx] = f.read(0xeab75, 0x4ecbd0);
        g[eax] = flags.logic(g[eax] & 0xffff, 4);
        f.push(0xeab80, g[ebx]);
        g[ebx] = f.read(0xeab81, g[edx] + 0x44);
        g[eax] *= 3;
        g[ecx] = f.body(0xeab87, g[ebx], g[eax]);
        f.push(0xeab8b, g[esi]);
        g[esi] = f.read(0xeab8c, g[ecx] + 0x14);
        flags.minus(g[esi], none, 4);
        g[eax] = default_class;
        f.store(0xeab97, g[esp] + 8, g[eax]);
        if (!flags.zf) {
            f.push(0xeaba1, g[edi]);
            s.set(edi, f.read(0xeaba2, g[ecx] + 0x1fc, 2), 2);
            if (flags.minus(g[edi], none, 2)) mounted_item();
            g[edi] = pop(0xeac4e);
        }
        {
            const Fields request(s.memory, g[esp] + 8, 12);
            g[ecx] = f.field(0xeac4f, request, 0);
            g[edx] = f.field(0xeac53, request, 8);
        }
        f.push(0xeac57, g[ecx]);
        s.set(ecx, f.read(0xeac58, g[esp] + 24, 1), 1);
        f.push(0xeac5c, g[edx]);
        call(0xeac5d, 0x112420);
        return leave(0xeac62, 8, esi, ebx, ecx);
    }

    Word attach() {
        g[esp] = flags.minus(g[esp], 120, 4);
        g[eax] = f.read(0xd2db3, 0x4ecbd0);
        g[ecx] = f.read(0xd2db8, g[eax] + 0x44);
        f.push(0xd2dbb, g[ebp]);
        g[ebp] = f.read(0xd2dbc, g[esp] + 128);
        g[eax] = flags.logic(g[ebp] & 0xffff, 4);
        g[edx] = g[eax]*3;
        g[eax] = f.body(0xd2dcd, g[ecx], g[edx]);
        g[eax] = f.read(0xd2dd1, g[eax]);
        g[edx] = f.read(0xd2dd3, 0x4f0414);
        g[eax] = tag_offset(g[eax]);
        f.push(0xd2de1, g[esi]);
        g[esi] = tag(0xd2de2, g[edx], g[eax]);
        g[eax] = object_offset(g[edi]);
        g[ecx] = f.body(0xd2df0, g[ecx], g[eax]);
        g[eax] = tag_offset(f.read(0xd2df4, g[ecx]));
        g[ecx] = tag(0xd2dfe, g[edx], g[eax]);
        g[eax] = flags.logic(f.read(0xd2e02, g[esp] + 136), 4);
        f.store(0xd2e0b, g[esp] + 12, g[ecx]);
        if (flags.zf) {
            g[edx] = f.read(0xd2e11, g[esi] + 0x158);
            f.store(0xd2e17, g[esp] + 8, g[edx]);
        } else {
            g[eax] = f.read(0xd2e1d, g[esi] + 0x15c);
            f.store(0xd2e23, g[esp] + 8, g[eax]);
        }
        g[esi] = f.read(0xd2e27, g[esi] + 0x160);
        if (flags.minus(g[esi], none, 4) && flags.logic(g[esi], 4)) {
            f.push(0xd2e36, g[ebx]); f.push(0xd2e37, 1);
            f.push(0xd2e39, g[esi]); f.push(0xd2e3a, g[edi]);
            s.set(ecx, 1, 1);
            g[ebx] = g[esp] + 32;
            call(0xd2e41, 0xbad60);
            flags.logic(g[eax], 2);
            g[ebx] = pop(0xd2e49);
        }
        if (flags.zf) {
            g[ecx] = f.read(0xd2e4c, g[esp] + 12);
            g[esi] = f.read(0xd2e50, g[ecx] + 0x284);
        }
        g[edx] = f.read(0xd2e56, g[esp] + 8);
        f.push(0xd2e5a, g[esi]); f.push(0xd2e5b, g[edx]);
        g[eax] = g[ebp]; g[ecx] = g[edi];
        call(0xd2e60, 0xfc480);
        g[esi] = pop(0xd2e65); g[ebp] = pop(0xd2e66);
        g[esp] = flags.plus(g[esp], 120, 4);
        return leave(0xd2e6a, 8);
    }

    // Keep the transition duration in the original stack slot across
    // callbacks. The second search must see any graph changes from the first.
    void refresh(Word pc, Word offset) {
        g[edx] = retained; g[esi] = g[ebp] + offset;
        f.push(pc - 3, g[edi]); g[ecx] = retained;
        call(pc, 0x1d34e0);
    }
    void transition() {
        g[eax] = f.read(0x112528, g[edi] + 124);
        f.push(0x11252b, 0); f.push(0x11252d, 1);
        g[ecx] = g[eax]; s.set(edx, flags.logic(0, 1), 1);
        call(0x112533, 0x115e90);
        g[eax] = f.read(0x112538, g[edi] + 104);
        g[ebx] = flags.logic(none, 4);
        flags.minus(g[eax], g[ebx], 4);
        f.write_scalar(0x112540, g[esp] + 20, s.xmm[0]);
        if (!flags.zf) {
            refresh(0x112556, 156);
            if (flags.minus(f.read(0x11255b, g[edi] + 104), g[ebx], 4)) refresh(0x11256e, 220);
        }
        s.xmm[0] = f.scalar(0x112573, g[esp] + 20);
        flags.scalar_compare(s.xmm[0], f.scalar(0x112579, 0x46a0e8), false);
        if (flags.cf || flags.zf) return;
        g[ecx] = flags.logic(0, 4);
        s.set(ecx, f.read(0x112584, g[edi] + 108, 1), 1);
        g[ecx] = flags.right(g[ecx], 4, 4, false);
        if (flags.logic(g[ecx] & 1, 1)) return;
        g[edx] = f.read(0x11258f, g[esp] + 20);
        g[esi] = f.read(0x112593, g[esp] + 32);
        f.push(0x112597, g[edx]);
        call(0x112598, 0xbc380);
    }
    void dual_class() {
        s.set(eax, f.read(0x11259d, g[esp] + 17, 1), 1);
        if (flags.logic(g[eax], 1)) {
            g[eax] = f.read(0x1125a5, g[esp] + 24);
            g[ecx] = f.read(0x1125a9, g[esp] + 36);
            f.store(0x1125ad, g[ebp] + 148, g[eax]);
            g[esi] = g[ebp] + 188;
            g[eax] = g[esi];
            f.store(0x1125bb, g[ebp] + 152, g[ecx]);
            call(0x1125c1, 0x1ce6d0);
            g[ecx] = f.read(0x1125c6, g[edi] + 104);
            g[edx] = f.read(0x1125c9, g[ebp] + 152);
            s.set(eax, flags.logic(0, 1), 1);
            if (flags.minus(g[ecx], g[ebx], 4)) {
                f.push(0x1125d5, g[edi]); g[ecx] = dual;
                const SourceWeaponAnimationQueryScopeTu15 lookup(s.memory, 0x1125e0, g[ecx]);
                call(0x1125db, 0x1d34e0);
            }
            f.store(0x1125e0, g[esp] + 19, g[eax], 1);
        } else {
            s.set(eax, f.read(0x1125e6, g[esp] + 18, 1), 1);
            if (flags.logic(g[eax], 1)) {
                g[eax] = g[ebp] + 188;
                call(0x1125f4, 0x1ce6d0);
                f.store(0x1125f9, g[ebp] + 152, g[ebx]);
                f.store(0x1125ff, g[ebp] + 148, g[ebx]);
            }
        }
        g[edx] = f.read(0x112605, g[esp] + 32);
        f.push(0x112609, g[edx]);
        call(0x11260a, 0x115af0);
        s.set(eax, f.read(0x11260f, g[esp] + 19, 1), 1);
    }
    void changed(Word pc, Word address, Word selector, unsigned out) {
        if (flags.minus(f.read(pc, address), selector, 4) && flags.minus(selector, retained, 4)) {
            s.set(out, 1, 1);
            return;
        }
        s.set(out, flags.logic(0, 1), 1);
    }
    void request() {
        s.set(eax, f.read(0x1124ab, g[esp] + 17, 1), 1);
        flags.logic(g[eax], 1);
        g[esi] = f.read(0x1124b1, g[esp] + 36);
        if (!flags.zf) {
            g[ebx] = dual; g[esi] = retained;
        } else {
            s.set(eax, f.read(0x1124be, g[esp] + 18, 1), 1);
            if (flags.logic(g[eax], 1)) {
                g[ebx] = f.read(0x1124c6, g[ebp] + 148);
                g[esi] = retained;
            }
        }
        f.push(0x1124d1, 63); f.push(0x1124d3, 38); f.push(0x1124d5, g[esi]);
        f.push(0x1124d6, g[ebx]); f.push(0x1124d7, retained);
        g[eax] = retained; g[ecx] = g[edi];
        call(0x1124e3, 0x1d5320);
        flags.logic(g[eax], 1);
        f.store(0x1124ea, g[esp] + 19, g[eax], 1);
        if (flags.zf) return;
        changed(0x1124f4, g[esp] + 24, g[ebx], edx);
        changed(0x112508, g[esp] + 20, g[esi], ecx);
        if (!flags.logic(g[edx], 1) && !flags.logic(g[ecx], 1)) return;
        transition();
        dual_class();
    }
    Word equip() {
        g[esp] = flags.minus(g[esp], 12, 4);
        g[edx] = f.read(0x112423, 0x4ecbd0);
        g[edx] = f.read(0x112429, g[edx] + 0x44);
        f.push(0x11242c, g[ebx]); g[ebx] = g[eax];
        g[eax] = f.read(0x11242f, g[esp] + 20);
        f.push(0x112433, g[ebp]);
        g[eax] = flags.logic(g[eax] & 0xffff, 4);
        f.push(0x112439, g[esi]);
        g[eax] *= 3;
        g[eax] = f.body(0x11243d, g[edx], g[eax]);
        g[ebp] = signed_word(f.read(0x112441, g[eax] + 0x33e, 2));
        f.push(0x112448, g[edi]);
        g[edi] = signed_word(f.read(0x112449, g[eax] + 0x12a, 2));
        g[edx] = f.read(0x112450, g[edi] + g[eax] + 116);
        g[edi] = flags.plus(g[edi], g[eax], 4);
        f.store(0x112456, g[esp] + 24, g[edx]);
        g[edx] = f.read(0x11245a, g[edi] + 120);
        g[ebp] = flags.plus(g[ebp], g[eax], 4);
        flags.logic(g[ecx], 1);
        f.store(0x112461, g[esp] + 20, g[edx]);
        g[esi] = default_class;
        const bool explicit_class = !flags.zf;
        if (!explicit_class && flags.minus(f.read(0x11246c, g[esp] + 36), g[esi], 4)) {
            f.store(0x112472, g[esp] + 17, 1, 1);
        } else {
            flags.logic(g[ecx], 1);
            f.store(0x11247b, g[esp] + 17, 0, 1);
        }
        if (!explicit_class) {
            flags.minus(f.read(0x112482, g[esp] + 36), g[esi], 4);
            f.store(0x112486, g[esp] + 18, 1, 1);
        }
        if (explicit_class || !flags.zf) f.store(0x11248d, g[esp] + 18, 0, 1);
        s.set(eax, f.read(0x112492, g[eax] + 0x10a, 1), 1);
        s.set(eax, flags.right(g[eax] & 255, 2, 1, false), 1);
        const bool skip = flags.logic(g[eax] & 1, 1);
        if (!skip) request();
        const Word pc = skip ? 0x11249f : 0x112613;
        g[edi] = pop(pc); g[esi] = pop(pc + 1); g[ebp] = pop(pc + 2);
        if (skip) s.set(eax, 1, 1);
        g[ebx] = pop(pc + (skip ? 5 : 3));
        g[esp] = flags.plus(g[esp], 12, 4);
        return leave(pc + (skip ? 9 : 7), 8);
    }
    Word run() {
        if constexpr (Entry == 0x112420) return equip();
        else if constexpr (Entry == 0xeab70) return mounted();
        else { static_assert(Entry == 0xd2db0); return attach(); }
    }
};

} // namespace halo2::native_update_common::actions
