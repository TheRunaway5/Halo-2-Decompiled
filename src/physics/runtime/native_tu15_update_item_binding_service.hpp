#pragma once
#include "physics/runtime/native_tu15_update_service.hpp"
#include "physics/runtime/native_tu15_frame_root_flag.hpp"

namespace halo2::native_update_common::actions {

template<Word Entry, class State, class Route>
struct ItemBindingService : Service<Entry, State, Route> {
    using Base = Service<Entry, State, Route>;
    using Base::f; using Base::s; using Base::g; using Base::flags; using Base::call; using Base::leave;
    static constexpr Word item_state = 0x12c, holder = 0x154, slots = 0x218, slot_ticks = 0x228;

    void item_flags(Word pc, Word item, Word clear, Word set = 0) {
        const Word address = item + item_state;
        f.store(pc, address, flags.logic((f.read(pc, address, 1) & ~clear) | set, 1), 1);
    }
    void object_flags(Word pc, Word object, Word clear, Word set = 0) {
        f.store(pc, object + 4, flags.logic((f.read(pc, object + 4) & ~clear) | set, 4));
    }
    // All four transitions share the same five arguments. Visibility
    // changes occur on opposite sides of the child when clearing/setting.
    template<bool hide>
    void visibility(Word pc) {
        if (!native_frame_root_flag::transfer_port(f, pc, pc + 5u, g[eax]))
            call(pc, 0xbbd50);
        if (flags.logic(g[eax], 1)) {
            f.push(pc + 9, 0); f.push(pc + 11, 0);
            f.push(pc + 13, !hide); f.push(pc + 15, hide);
            f.push(pc + 17, g[esi]);
            call(pc + 18, 0xc0f60);
        }
        if constexpr (hide) {
            object_flags(pc + 23, g[edi], 0, 1);
            call(pc + 27, 0xbaba0);
        } else call(pc + 23, 0xbaba0);
    }
    void hide_item(Word test, Word pc) {
        if (flags.logic(f.read(test, g[edi] + 4, 1) & 1, 1)) return;
        g[eax] = g[esi];
        visibility<true>(pc);
    }
    bool type(Word pc, Word table, Word offset) {
        s.set(ecx, f.read(pc, table + offset + 3, 1), 1);
        g[eax] = flags.shift(1, g[ecx] & 255, 4);
        return flags.logic(g[eax] & 4, 1);
    }
    bool special(Word pc) {
        s.set(ecx, f.read(pc, g[ebp] + 0x16c, 1), 1);
        s.set(ecx, flags.right(g[ecx] & 255, 6, 1, false), 1);
        return flags.logic(g[ecx] & 1, 1);
    }
    void detach_constraint() {
        g[edx] = flags.right(f.read(0xfc072, g[ebp] + 4), 29, 4, false);
        if (!flags.logic(g[edx] & 1, 1) || !flags.minus(g[esi], g[ecx], 4) ||
            !flags.minus(f.read(0xfc081, g[ebp] + 0x112, 2), g[ecx], 2)) return;
        g[eax] = flags.right(f.read(0xfc08a, g[ebp] + 4), 29, 4, false);
        if (flags.logic(g[eax] & 1, 1)) {
            f.push(0xfc094, 0); g[eax] = g[esi];
            call(0xfc098, 0xc1a70);
        }
        object_flags(0xfc09d, g[ebp], 1u << 29);
    }
    bool bind() {
        detach_constraint();
        item_flags(0xfc0a4, g[ebp], 0, 5);
        g[ecx] = f.read(0xfc0ab, g[esp] + 32);
        f.store(0xfc0af, g[ebp] + holder, g[ecx]);
        g[edx] = f.read(0xfc0b5, g[ebx] + 68);
        g[eax] = f.read(0xfc0b8, g[edi] + g[edx] + 8);
        if (flags.logic(f.read(0xfc0bc, g[eax] + 4, 1) & 1, 1)) {
            object_flags(0xfc0c2, g[eax], 1);
            g[eax] = g[esi];
            visibility<false>(0xfc0c8);
        }
        item_flags(0xfc0e4, g[ebp], 2);
        f.push(0xfc0eb, none); f.push(0xfc0ed, 0); g[eax] = g[esi];
        call(0xfc0f1, 0xbd980);
        item_flags(0xfc0f6, g[ebp], 0xe0);
        g[eax] = flags.logic(none, 4);
        f.store(0xfc100, g[ebp] + 40, g[eax]);
        f.store(0xfc103, g[ebp] + 44, g[eax], 2);
        s.set(eax, f.read(0xfc107, 0x474c24, 2), 2);
        f.store(0xfc10d, g[ebp] + 46, g[eax], 2);
        g[eax] = g[esi];
        call(0xfc113, 0xfd100);
        g[eax] = g[esi];
        call(0xfc11a, 0xb1c90);
        f.object_table(0xfc11f);
        if (!type(0xfc128, g[edx], g[edi])) return false;
        if (special(0xfc13b)) {
            g[edx] = f.read(0xfc149, g[esp] + 32);
            f.push(0xfc14d, g[edx]); f.push(0xfc14e, g[esi]);
            call(0xfc14f, 0x160c90);
        }
        g[ecx] = f.read(0xfc154, g[esp] + 32);
        g[eax] = g[esi];
        call(0xfc15a, 0x10b160);
        return true;
    }
    void release_time() {
        s.set(ecx, f.read(0xfc186, g[ebp] + item_state, 1), 1);
        s.set(ecx, flags.right(g[ecx] & 255, 3, 1, false), 1);
        flags.logic(g[ecx] & 1, 1);
        f.store(0xfc192, g[esp] + 32, 1, 1);
        if (!flags.zf && !flags.minus(f.read(0xfc199, g[eax] + 3, 1), 2, 1)) {
            g[eax] = g[esi];
            call(0xfc1a1, 0x105fd0);
            if (flags.logic(g[eax], 1) && !flags.logic(f.read(0xfc1aa, g[ebp] + 0x12d, 1) & 1, 1))
                f.store(0xfc1b3, g[esp] + 32, 0, 1);
        }
        g[edx] = f.read(0xfc1b8, 0x51df54);
        g[eax] = signed_word(f.read(0xfc1be, g[edx] + 2, 2));
        auto &time = s.xmm[0];
        time = _mm_cvtsi32_ss(time, std::int32_t(g[eax]));
        time = mul_ss(time, f.scalar(0xfc1c6, 0x46a20c));
        f.write_scalar(0xfc1ce, g[esp] + 16, time);
        s.fp.push(fp::ext(fp::f(f.read(0xfc1d4, g[esp] + 16))));
        f.position(0xfc1d8);
        f.store(0xfc1d8, g[esp] + 20, physics_contact_runtime_detail::integer_spill(s.fp.st(0), s.fp.status));
        s.fp.pop();
        {
            const Fields args(s.memory, g[esp] + 20, 16);
            g[ecx] = f.field(0xfc1dc, args, 0);
            g[edx] = f.field(0xfc1e0, args, 12);
        }
        f.push(0xfc1e4, g[ecx]); f.push(0xfc1e5, g[edx]);
        g[eax] = g[esi];
        call(0xfc1e8, 0xbd980);
    }
    void unbind() {
        g[ecx] = f.read(0xfc170, g[ebp] + holder);
        g[edx] = f.read(0xfc176, 0x4f3218);
        f.store(0xfc17c, g[esp] + 24, g[ecx]);
        if (!flags.minus(f.read(0xfc180, g[edx] + 8), 1, 4)) release_time();
        g[eax] = f.read(0xfc1ed, g[ebx] + 68);
        g[ecx] = f.read(0xfc1f0, g[edi] + g[eax] + 8);
        g[edx] = f.read(0xfc1f4, 0x51df54);
        g[eax] = f.read(0xfc1fa, g[edx] + 8);
        f.store(0xfc1fd, g[ecx] + 0x150, g[eax]);
        item_flags(0xfc203, g[ebp], 9);
        g[eax] = g[esi];
        f.store(0xfc20c, g[ebp] + holder, none);
        call(0xfc216, 0xfd100);
        f.push(0xfc21b, g[esi]);
        call(0xfc21c, 0xb1a70);
        f.object_table(0xfc221);
        if (!type(0xfc22a, g[edx], g[edi]) || !special(0xfc239)) return;
        g[edx] = f.read(0xfc247, 0x4f63b8);
        g[eax] = f.read(0xfc24d, g[edx] + 0xc14);
        g[ecx] = f.read(0xfc253, 0x56dfa0 + g[eax]*4);
        if (!flags.logic(g[ecx], 4)) return;
        g[ecx] = f.read(0xfc25e, g[esp] + 24);
        f.push(0xfc262, g[ecx]);
        g[edi] = g[esi];
        call(0xfc265, 0x160ea0);
    }
    Word assign() {
        g[edx] = f.read(0xfc040, g[esp] + 4);
        g[esp] = flags.minus(g[esp], 12, 4);
        f.push(0xfc047, g[ebx]);
        g[ebx] = f.read(0xfc048, 0x4ecbd0);
        f.push(0xfc04e, g[ebp]); f.push(0xfc04f, g[esi]);
        g[esi] = g[eax];
        g[eax] = flags.logic(g[eax] & 0xffff, 4);
        f.push(0xfc057, g[edi]);
        g[edi] = 3*g[eax];
        g[eax] = f.read(0xfc05b, g[ebx] + 68);
        g[edi] = flags.shift(g[edi], 2, 4);
        g[ebp] = f.read(0xfc061, g[eax] + g[edi] + 8);
        g[eax] = flags.plus(g[eax], g[edi], 4);
        g[ecx] = flags.logic(none, 4);
        bool bound = false;
        if (flags.minus(g[edx], g[ecx], 4)) bound = bind();
        else unbind();
        g[eax] = g[esi];
        call(bound ? 0xfc161 : 0xfc26c, 0xfc280);
        const Word pc = bound ? 0xfc166 : 0xfc271;
        const Fields saved(s.memory, g[esp], 32);
        g[edi] = f.pop(pc, saved); g[esi] = f.pop(pc + 1, saved);
        g[ebp] = f.pop(pc + 2, saved); g[ebx] = f.pop(pc + 3, saved);
        return f.finish(pc + 7, 12, 4, saved);
    }

    Word update_flags() {
        f.push(0xfc280, g[ebx]);
        g[ebx] = f.read(0xfc281, 0x4ecbd0);
        f.push(0xfc287, g[esi]); g[esi] = g[eax];
        g[eax] = this->object_offset(g[eax]);
        f.push(0xfc292, g[edi]);
        g[edi] = f.read(0xfc293, g[ebx] + 68);
        g[eax] = flags.shift(g[eax], 2, 4);
        g[edx] = f.read(0xfc299, g[edi] + g[eax] + 8);
        s.set(ecx, flags.logic(0, 1), 1);
        if (flags.logic(f.read(0xfc29f, g[edx] + item_state, 1) & 1, 1)) {
            g[ecx] = this->object_offset(f.read(0xfc2a8, g[edx] + holder));
            g[ecx] = f.body(0xfc2b7, g[edi], g[ecx]);
            flags.minus(f.read(0xfc2bb, g[ecx] + 0x13c), none, 4);
            s.set(ecx, !flags.zf, 1);
        }
        if (flags.logic(g[ecx], 1)) item_flags(0xfc2c9, g[edx], 0, 8);
        else item_flags(0xfc2d2, g[edx], 8);
        g[ecx] = f.read(0xfc2d9, g[ebx] + 68);
        s.set(ecx, f.read(0xfc2dc, g[ecx] + g[eax] + 3, 1), 1);
        g[ebx] = flags.shift(1, g[ecx] & 255, 4);
        if (flags.logic(g[ebx] & 4, 1)) {
            s.set(edx, f.read(0xfc2ec, g[edx] + 0x16c, 1), 1);
            s.set(edx, flags.right(g[edx] & 255, 6, 1, false), 1);
            if (flags.logic(g[edx] & 1, 1)) call(0xfc2fa, 0x160d40);
        }
        return leave(0xfc2ff, 0, edi, esi, ebx);
    }
    Word stow() {
        f.push(0xfc310, g[ebx]);
        g[ebx] = f.read(0xfc311, 0x4ecbd0);
        f.push(0xfc317, g[ebp]); f.push(0xfc318, g[esi]); g[esi] = g[eax];
        g[eax] = flags.logic(g[eax] & 0xffff, 4);
        g[ebp] = g[eax]*3;
        g[eax] = f.read(0xfc323, g[ebx] + 68);
        g[ebp] = flags.shift(g[ebp], 2, 4);
        f.push(0xfc329, g[edi]);
        g[edi] = f.read(0xfc32a, g[eax] + g[ebp] + 8);
        if (flags.minus(f.read(0xfc32e, g[edi] + 20), none, 4)) {
            g[ebx] = g[esi];
            call(0xfc336, 0xbbac0);
            g[ebx] = f.read(0xfc33b, 0x4ecbd0);
        }
        item_flags(0xfc341, g[edi], 0, 2);
        g[ecx] = f.read(0xfc348, g[ebx] + 68);
        g[edi] = f.read(0xfc34b, g[ecx] + g[ebp] + 8);
        hide_item(0xfc34f, 0xfc357);
        g[edx] = f.read(0xfc377, g[ebx] + 68);
        g[ebp] = f.read(0xfc37a, g[edx] + g[ebp] + 8);
        g[edx] = g[esi];
        call(0xfc380, 0xb9330);
        g[eax] = flags.right(f.read(0xfc385, g[ebp] + 4), 8, 4, false);
        if (flags.logic(g[eax] & 1, 1)) {
            f.push(0xfc38f, g[esi]);
            call(0xfc390, 0xba7e0);
        }
        g[eax] = flags.logic(f.read(0xfc395, g[ebp] + 4) | 128, 4);
        g[edi] = g[esi];
        f.store(0xfc39f, g[ebp] + 4, g[eax]);
        call(0xfc3a2, 0xb92c0);
        return leave(0xfc3a7, 0, edi, esi, ebp, ebx);
    }
    Word expose() {
        f.push(0xfc3b0, g[ebx]); f.push(0xfc3b1, g[ebp]); f.push(0xfc3b2, g[esi]);
        g[esi] = g[eax];
        g[eax] = flags.logic(g[eax] & 0xffff, 4);
        g[ebx] = g[eax]*3;
        g[eax] = f.read(0xfc3bd, 0x4ecbd0);
        g[ecx] = f.read(0xfc3c2, g[eax] + 68);
        g[ebx] = flags.shift(g[ebx], 2, 4);
        g[ebp] = f.read(0xfc3c8, g[ecx] + g[ebx] + 8);
        g[eax] = f.read(0xfc3cc, g[ebp]);
        flags.minus(g[eax], none, 4);
        f.push(0xfc3d2, g[edi]);
        if (!flags.zf) {
            g[edx] = f.read(0xfc3d5, 0x4f0414);
            g[eax] = this->tag_offset(g[eax]);
            g[eax] = this->tag(0xfc3e3, g[edx], g[eax]);
            g[eax] = flags.plus(g[eax], 180, 4);
            f.push(0xfc3ec, g[eax]);
            g[edi] = 1;
            call(0xfc3f2, 0x171440);
        }
        item_flags(0xfc3f7, g[ebp], 2);
        f.object_table(0xfc3fe);
        g[eax] = f.read(0xfc407, g[edx] + g[ebx] + 8);
        g[edi] = flags.logic(f.read(0xfc40b, g[eax] + 4) & ~128u, 4);
        f.store(0xfc414, g[eax] + 4, g[edi]);
        g[eax] = flags.right(g[edi], 8, 4, false);
        if (!flags.logic(g[eax] & 1, 1)) {
            g[eax] = f.read(0xfc420, 0x4eabc4);
            if (flags.logic(g[eax], 4) && flags.minus(f.read(0xfc429, g[eax], 1), 0, 1)) {
                f.push(0xfc42e, 0); f.push(0xfc430, g[esi]);
                call(0xfc431, 0xba630);
            }
        }
        f.object_table(0xfc436);
        g[ebx] = f.read(0xfc43f, g[edx] + g[ebx] + 8);
        if (flags.logic(f.read(0xfc443, g[ebx] + 4, 1) & 1, 1)) {
            g[edx] = flags.logic(f.read(0xfc449, g[ebx] + 4) & ~1u, 4);
            g[eax] = g[esi];
            f.store(0xfc451, g[ebx] + 4, g[edx]);
            visibility<false>(0xfc454);
        }
        return leave(0xfc470, 0, edi, esi, ebp, ebx);
    }
    Word attach() {
        f.push(0xfc480, g[esi]); f.push(0xfc481, g[edi]);
        g[esi] = g[ecx]; g[edi] = g[eax]; g[eax] = g[esi];
        call(0xfc488, 0xfc3b0);
        g[eax] = f.read(0xfc48d, g[esp] + 12);
        f.push(0xfc491, g[esi]); f.push(0xfc492, g[eax]);
        g[eax] = f.read(0xfc493, g[esp] + 24);
        f.push(0xfc497, g[edi]);
        call(0xfc498, 0xbaf10);
        g[ecx] = f.read(0xfc49d, 0x4ecbd0);
        g[ecx] = f.read(0xfc4a3, g[ecx] + 68);
        g[edi] = flags.logic(g[edi] & 0xffff, 4);
        g[edx] = g[edi]*3;
        g[eax] = f.body(0xfc4af, g[ecx], g[edx]);
        g[edx] = f.read(0xfc4b3, g[eax]);
        g[eax] = f.read(0xfc4b5, 0x4f0414);
        g[edx] = this->tag_offset(g[edx]);
        g[edx] = this->tag(0xfc4c3, g[eax], g[edx]);
        g[eax] = flags.right(f.read(0xfc4c7, g[edx] + 188), 5, 4, false);
        if (flags.logic(g[eax] & 1, 1)) {
            g[eax] = flags.logic(g[esi] & 0xffff, 4);
            g[edx] = g[eax]*3;
            g[edi] = f.body(0xfc4de, g[ecx], g[edx]);
            hide_item(0xfc4e2, 0xfc4ea);
        }
        return leave(0xfc50a, 8, edi, esi);
    }

    Word release() {
        f.push(0xd0950, g[edi]); g[edi] = g[eax];
        g[eax] = f.read(0xd0953, 0x4ecbd0);
        g[ecx] = f.read(0xd0958, g[eax] + 68);
        g[eax] = flags.logic(g[esi] & 0xffff, 4);
        g[edx] = g[eax]*3;
        g[eax] = f.body(0xd0965, g[ecx], g[edx]);
        g[edx] = f.read(0xd0969, g[eax]);
        g[eax] = f.read(0xd096b, 0x4f0414);
        g[edx] = this->tag_offset(g[edx]);
        g[edx] = this->tag(0xd0979, g[eax], g[edx]);
        g[eax] = this->object_offset(g[ebx]);
        g[ecx] = f.body(0xd0987, g[ecx], g[eax]);
        if (flags.logic(f.read(0xd098b, g[ecx] + 0x136, 1) & 1, 1)) g[edi] = 1;
        if (!flags.minus(f.read(0xd0999, g[edx] + 56), none, 4)) g[edi] = 1;
        g[eax] = g[esi];
        call(0xd09a6, 0xfc3b0);
        f.push(0xd09ab, none);
        g[eax] = g[esi];
        call(0xd09af, 0xfc040);
        if (!flags.minus(g[edi], 1, 4)) {
            f.push(0xd09b9, g[esi]);
            call(0xd09ba, 0xba570);
            return leave(0xd09bf, 0, edi);
        }
        g[eax] = flags.logic(0, 4);
        g[edi] = flags.minus(g[edi], 2, 4);
        if (flags.zf) g[eax] = 0xa0005ad;
        else {
            g[edi] = flags.increment(g[edi], 4, true);
            if (flags.zf) {
                f.push(0xd09cb, 0x3f800000);
                g[eax] = 0x9000536;
                f.push(0xd09d5, g[esi]);
                g[ecx] = g[ebx];
                call(0xd09d8, 0xd0b90);
                return leave(0xd09dd, 0, edi);
            }
        }
        f.push(0xd09e4, 0x3f800000); f.push(0xd09e9, g[esi]);
        g[ecx] = g[ebx];
        call(0xd09ec, 0xd0b90);
        return leave(0xd09f1, 0, edi);
    }
    Word slot() {
        f.push(0xd0f60, g[ebx]); f.push(0xd0f61, g[ebp]); f.push(0xd0f62, g[esi]);
        g[ebx] = g[ecx];
        f.push(0xd0f65, g[edi]);
        s.set(edi, g[edx], 2);
        g[edx] = f.read(0xd0f69, g[esp] + 20);
        g[ecx] = flags.logic(g[edx] & 0xffff, 4);
        g[ebp] = g[ecx]*3;
        g[ecx] = f.read(0xd0f78, 0x4ecbd0);
        g[ecx] = f.read(0xd0f7e, g[ecx] + 68);
        g[ebp] = flags.shift(g[ebp], 2, 4);
        flags.minus(g[ebx], none, 4);
        g[esi] = f.read(0xd0f87, g[ecx] + g[ebp] + 8);
        if (!flags.zf) {
            f.push(0xd0f8d, g[edx]); g[eax] = g[ebx];
            call(0xd0f90, 0xfc040);
            g[eax] = g[ebx];
            call(0xd0f97, 0xfc310);
            g[edi] = signed_word(g[edi]);
            f.store(0xd0f9f, g[esi] + slots + g[edi]*4, g[ebx]);
            f.store(0xd0fa6, g[esi] + slot_ticks + g[edi]*4, 0);
        } else {
            flags.minus(g[eax], 4, 4);
            g[edi] = signed_word(g[edi]);
            const Word address = g[esi] + slots + g[edi]*4;
            g[ecx] = f.read(0xd0fb9, address);
            f.store(0xd0fc0, address, none);
            if (!flags.zf) {
                g[esi] = g[ecx]; g[ebx] = g[edx];
                call(0xd0fd1, 0xd0950);
            }
        }
        g[edx] = f.read(0xd0fd6, 0x4ecbd0);
        g[eax] = f.read(0xd0fdc, g[edx] + 68);
        g[ebp] = f.read(0xd0fdf, g[eax] + g[ebp] + 8);
        g[eax] = f.read(0xd0fe3, g[ebp] + 212);
        if (flags.minus(g[eax], none, 4)) {
            g[ecx] = g[edi] + 18;
            g[edx] = flags.shift(1, g[ecx] & 255, 4);
            g[ecx] = g[edi] + 14;
            g[esi] = flags.shift(1, g[ecx] & 255, 4);
            g[edx] = flags.logic(g[edx] | g[esi], 4);
            f.push(0xd1004, g[edx]); f.push(0xd1005, g[eax]);
            call(0xd1006, 0xb7e50);
        }
        g[eax] = f.read(0xd100b, g[esp] + 20);
        call(0xd100f, 0xd0ef0);
        return leave(0xd1014, 4, edi, esi, ebp, ebx);
    }
    Word run() {
        if constexpr (Entry == 0xfc040) return assign();
        else if constexpr (Entry == 0xfc280) return update_flags();
        else if constexpr (Entry == 0xfc310) return stow();
        else if constexpr (Entry == 0xfc3b0) return expose();
        else if constexpr (Entry == 0xfc480) return attach();
        else if constexpr (Entry == 0xd0950) return release();
        else { static_assert(Entry == 0xd0f60); return slot(); }
    }
};
} // namespace halo2::native_update_common::actions
