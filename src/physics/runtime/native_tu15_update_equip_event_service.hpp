#pragma once
#include "physics/runtime/native_tu15_update_service.hpp"

namespace halo2::native_update_common::actions {

template<Word Entry, class State, class Route>
struct EquipEventService : Service<Entry, State, Route> {
    using Base = Service<Entry, State, Route>;
    using Base::f; using Base::s; using Base::g; using Base::flags; using Base::call;
    using Base::leave; using Base::pop; using Base::tag; using Base::tag_offset;
    static constexpr Word default_class = 0x07000001, dual = 0x0400054b, retained = 0x07000101;
    static constexpr Word ready = 0x05000024, headers = 0x4ecbd0;
    static Word widen(Word value) { return Word(std::int8_t(value)); }
    bool test(Word value) { return flags.logic(value, 1) != 0; }

    bool ready_pose(bool retry) {
        const Word pc = retry ? 0x1050de : 0x1050b2;
        f.push(pc, 63); f.push(pc + 2, 130);
        f.push(pc + 7, default_class); f.push(pc + 12, retry ? default_class : g[eax]);
        f.push(retry ? 0x1050ef : 0x1050bf, retained);
        g[eax] = ready; g[ecx] = g[ebx];
        call(retry ? 0x1050fb : 0x1050cb, 0x1d5320);
        return test(g[eax]);
    }
    void choose_pose() {
        g[ebx] = signed_word(f.read(0x105080, g[ebp] + 0x12a, 2));
        g[eax] = g[edi];
        g[ebx] = flags.plus(g[ebx], g[ebp], 4);
        f.store(0x10508b, g[esp] + 16, default_class);
        call(0x105093, 0x106ff0);
        if (flags.minus(g[eax], none, 4)) {
            call(0x10509d, 0xcfb40);
            if (test(g[eax])) f.store(0x1050a6, g[esp] + 16, dual);
        }
        g[eax] = f.read(0x1050ae, g[esp] + 16);
        if (ready_pose(false) ||
            (!flags.minus(f.read(0x1050d4, g[esp] + 16), dual, 4) && ready_pose(true)))
            f.store(0x105104, g[ebp] + 0x178, 9);
        g[ebx] = f.read(0x10510e, g[esp] + 20);
    }
    void check_holder() {
        f.object_table(0x105112);
        g[esi] = f.read(0x10511b, g[edx] + g[esi] + 8);
        if (!test(f.read(0x10511f, g[esi] + 0x12c, 1) & 1)) return;
        g[eax] = f.read(0x105128, g[esi] + 0x154);
        if (!flags.minus(g[eax], none, 4)) return;
        g[eax] = flags.logic(g[eax] & 0xffff, 4);
        g[ecx] = g[edx]; g[eax] *= 3;
        g[eax] = f.body(0x10513d, g[ecx], g[eax]);
        s.set(ecx, widen(f.read(0x105141, g[eax] + 0x212, 1)), 2);
        g[edx] = flags.logic(none, 4);
        if (flags.minus(g[ecx], none, 2)) {
            g[edx] = signed_word(g[ecx]);
            g[edx] = f.read(0x105155, g[eax] + 0x218 + g[edx]*4);
        }
        s.set(eax, !flags.minus(g[edi], g[edx], 4), 1);
        f.store(0x105161, g[esp] + 15, g[eax], 1);
    }
    void duration() {
        f.store(0x10519e, g[ebx] + 0x16c, flags.logic(f.read(0x10519e, g[ebx] + 0x16c, 1) & 0xdf, 1), 1);
        g[edx] = f.read(0x1051a5, 0x51df54);
        g[eax] = signed_word(f.read(0x1051ab, g[edx] + 2, 2));
        g[ecx] = f.read(0x1051af, g[esp] + 24);
        auto &time = s.xmm[0];
        time = _mm_cvtsi32_ss(time, std::int32_t(g[eax]));
        time = mul_ss(time, f.scalar(0x1051b7, g[ecx] + 0x138));
        f.write_scalar(0x1051bf, g[esp] + 32, time);
        s.fp.push(fp::ext(fp::f(f.read(0x1051c5, g[esp] + 32))));
        f.position(0x1051c9);
        f.store(0x1051c9, g[esp] + 36, physics_contact_runtime_detail::integer_spill(s.fp.st(0), s.fp.status));
        s.fp.pop();
        s.set(edx, f.read(0x1051cd, g[esp] + 36, 2), 2);
        f.push(0x1051d2, 1); f.push(0x1051d4, ready);
        g[ecx] = g[edi];
        f.store(0x1051db, g[ebx] + 0x19e, g[edx], 2);
        call(0x1051e2, 0x16b44a);
    }
    Word activate_item() {
        g[esp] = flags.minus(g[esp], 16, 4);
        f.push(0x105013, g[ebx]); f.push(0x105014, g[ebp]); f.push(0x105015, g[esi]);
        g[eax] = flags.logic(g[edi] & 0xffff, 4);
        g[esi] = g[eax]*3;
        g[eax] = f.read(0x105020, headers);
        g[ecx] = f.read(0x105025, g[eax] + 0x44);
        g[eax] = f.read(0x105028, 0x4f0414);
        g[esi] = flags.shift(g[esi], 2, 4);
        g[ebx] = f.read(0x105030, g[ecx] + g[esi] + 8);
        g[edx] = tag_offset(f.read(0x105034, g[ebx]));
        g[ecx] = tag(0x10503f, g[eax], g[edx]);
        f.push(0x105043, g[edi]);
        f.store(0x105044, g[esp] + 24, g[ebx]);
        f.store(0x105048, g[esp] + 28, g[ecx]);
        call(0x10504c, 0x109150);
        g[edx] = f.read(0x105051, headers);
        g[eax] = f.read(0x105057, g[edx] + 0x44);
        g[ebp] = f.read(0x10505a, g[eax] + g[esi] + 8);
        g[eax] = g[edi];
        call(0x105060, 0xb9390);
        f.object_table(0x105065);
        g[eax] = f.read(0x10506e, g[edx] + g[esi] + 8);
        if (flags.minus(f.read(0x105072, g[eax] + 0x12a, 2), none, 2)) choose_pose();
        check_holder();
        s.set(eax, f.read(0x105165, g[esp] + 32, 1), 1);
        if (!test(g[eax])) {
            g[ecx] = f.read(0x10516d, g[esp] + 24);
            g[eax] = f.read(0x105171, g[ecx] + 0x144);
            f.push(0x105177, 0); f.push(0x105179, 0); f.push(0x10517b, none);
            g[ecx] = g[edi];
            call(0x10517f, 0x108a70);
        }
        s.set(eax, f.read(0x105184, g[esp] + 36, 1), 1);
        const bool skip = test(g[eax]);
        if (!skip) duration();
        const Word pc = skip ? 0x10518c : 0x1051e7;
        g[esi] = pop(pc); g[ebp] = pop(pc + 1);
        f.store(pc + 2, g[ebx] + 0x17c, skip ? 0 : g[eax], 2);
        g[ebx] = pop(skip ? 0x105197 : 0x1051f0);
        g[esp] = flags.plus(g[esp], 16, 4);
        return leave(skip ? 0x10519b : 0x1051f4, 8);
    }

    void post(Word pc, Word mode) {
        g[edi] = mode; g[ecx] = g[ebx];
        call(pc, 0xe8eb0);
    }
    void request(Word mode) {
        g[ecx] = mode;
        f.push(0xe94a9, g[ebx]);
        call(0xe94aa, 0xe8e10);
    }
    void pair(Word pc, Word first, Word second) {
        f.store(pc, g[esp] + 16, first);
        f.store(pc + 8, g[esp] + 12, second);
    }
    void active_item() {
        const bool secondary = flags.minus(g[esi], 0x06000007, 4) != 0;
        if (secondary && flags.minus(g[esi], 0x0b00053f, 4)) return;
        f.object_table(secondary ? 0xe944d : 0xe93df);
        g[ebp] = f.read(secondary ? 0xe9456 : 0xe93e8, g[edx] + g[ebp] + 8);
        s.set(eax, widen(f.read(secondary ? 0xe945a : 0xe93ec, g[ebp] + 0x212 + secondary, 1)), 2);
        if (!flags.minus(g[eax], 0xffff, 2)) return;
        g[eax] = signed_word(g[eax]);
        g[eax] = f.read(secondary ? 0xe946b : 0xe9401, g[ebp] + 0x218 + g[eax]*4);
        if (!flags.minus(g[eax], none, 4)) return;
        g[eax] = flags.logic(g[eax] & 0xffff, 4);
        g[edx] = g[eax]*3;
        g[eax] = f.read(secondary ? 0xe947f : 0xe9419, g[ecx] + 0x44);
        g[ecx] = f.body(secondary ? 0xe9482 : 0xe941c, g[eax], g[edx]);
        g[edx] = f.read(secondary ? 0xe9486 : 0xe9420, g[ecx]);
        g[eax] = f.read(secondary ? 0xe9488 : 0xe9422, 0x4f0414);
        g[edx] = tag_offset(g[edx]);
        g[ecx] = tag(secondary ? 0xe9496 : 0xe9430, g[eax], g[edx]);
        if (!flags.minus(f.read(secondary ? 0xe949a : 0xe9434, g[ecx] + 0x292, 2), 3, 2))
            request(secondary ? 58 : 55);
    }
    void current_activity() {
        g[ecx] = signed_word(f.read(0xe90b0, g[esi] + 0x12a, 2));
        g[esi] = f.read(0xe90b7, g[esi] + g[ecx] + 112);
        switch (g[esi]) {
        case 0x05000281:
            flags.minus(g[esi], g[esi], 4);
            post(0xe90ee, 42);
            g[esi] = f.read(0xe90f3, g[esp] + 24);
            f.store(0xe90f7, g[esp] + 12, 0x0800001e);
            f.store(0xe93cf, g[esp] + 16, 0x06000086);
            break;
        case 0x05000534:
            flags.minus(g[esi], g[esi], 4);
            post(0xe9113, 43);
            g[esi] = f.read(0xe9118, g[esp] + 24);
            f.store(0xe93c7, g[esp] + 12, 0x0400000c);
            f.store(0xe93cf, g[esp] + 16, 0x06000086);
            break;
        case 0x110001b4: case 0x120001b5: case 0x0c0006c3:
        case 0x0f000545: case 0x10000546: case 0x11000555: case 0x12000547:
            flags.minus(g[esi], g[esi], 4);
            post(0xe915d, g[esi] == 0x110001b4 || g[esi] == 0x120001b5 || g[esi] == 0x0c0006c3 ? 36 : 45);
            g[esi] = f.read(0xe9162, g[esp] + 24);
            pair(0xe9166, retained, 0x0400000c);
            break;
        default:
            flags.minus(g[esi], 0x12000547, 4);
            post(0xe9148, 28);
            g[esi] = f.read(0xe914d, g[esp] + 24);
            break;
        }
        active_item();
    }
    void jump_event() {
        g[ecx] = g[ebx]; g[eax] = g[esp] + 24;
        call(0xe91dc, 0xe9600);
        if (!flags.minus(f.read(0xe91e1, g[eax], 2), 0, 2)) {
            post(0xe927b, 29);
        } else {
            g[edi] = f.read(0xe91e7, g[edi] + 8);
            g[edx] = flags.right(g[edi], 8, 4, false);
            if (test(g[edx] & 1)) {
                post(0xe91fb, 40);
                pair(0xe9200, 0x06000542, 0x0400000c);
                return;
            }
            g[eax] = flags.right(g[edi], 14, 4, false);
            if (test(g[eax] & 1)) {
                post(0xe92db, 46);
                pair(0xe92e0, 0x06000086, 0x0400000c);
                return;
            }
            post(0xe927b, 39);
        }
        pair(0xe9280, 0x06000086, 0x0800001e);
    }
    void activity() {
        g[esi] = f.read(0xe9182, g[esp] + 24);
        // Equal comparisons all leave the same flags at the call boundary.
        flags.minus(g[esi], g[esi], 4);
        switch (g[esi]) {
        case 0x0400004a: jump_event(); return;
        case 0x0400069d: case 0x060006ac:
            post(0xe92db, g[esi] == 0x0400069d ? 47 : 53);
            pair(0xe92e0, 0x06000086, 0x0400000c);
            return;
        case 0x050000c3: post(0xe923d, 31); return;
        case 0x060000cc:
            post(0xe925a, 34);
            pair(0xe925f, 0x050000cb, 0x0400000c);
            return;
        case 0x060000cd:
            post(0xe927b, 35);
            pair(0xe9280, 0x06000086, 0x0800001e);
            return;
        case 0x07000543:
            post(0xe92ba, 44);
            pair(0xe92bf, 0x06000542, 0x0400000c);
            return;
        case 0x08000025: post(0xe92fc, 8); return;
        case 0x080000c4: post(0xe9319, 32); return;
        case 0x0800061e:
            f.store(0xe9323, g[esp] + 12, 0x0400000c);
            f.store(0xe932b, g[esp] + 16, retained);
            return;
        case 0x0b00006d: request(55); return;
        case 0x0d000539: post(0xe9390, 18); return;
        case 0x0e00003b: case 0x0f00003a:
            post(0xe93c2, 49);
            f.store(0xe93c7, g[esp] + 12, 0x0400000c);
            f.store(0xe93cf, g[esp] + 16, 0x06000086);
            break;
        case 0x0f00067f: case 0x1000067e: request(58); return;
        default:
            if (g[esi] > 0x0800061e && g[esi] < 0x0b00006d) {
                g[eax] = flags.minus(g[esi], 0x0a00003e, 4);
                if (flags.zf) {
                    post(0xe936f, 48);
                    f.store(0xe9374, g[esp] + 12, 0x0d00003f);
                    return;
                }
                g[eax] = flags.minus(g[eax], 40, 4);
                if (flags.zf) { request(55); return; }
            }
            break;
        }
        active_item();
    }
    Word animation_event() {
        g[esp] = flags.minus(g[esp], 8, 4);
        f.push(0xe9053, g[ebp]);
        g[eax] = flags.logic(g[ebx] & 0xffff, 4);
        g[ebp] = g[eax]*3;
        g[eax] = f.read(0xe905e, headers);
        g[ecx] = f.read(0xe9063, g[eax] + 0x44);
        g[ebp] = flags.shift(g[ebp], 2, 4);
        f.push(0xe9069, g[esi]);
        g[esi] = f.read(0xe906a, g[ecx] + g[ebp] + 8);
        f.push(0xe906e, g[edi]);
        g[edi] = signed_word(f.read(0xe906f, g[esi] + 0x346, 2));
        g[eax] = retained;
        f.store(0xe907b, g[esp] + 16, retained);
        f.store(0xe907f, g[esp] + 12, retained);
        g[eax] = f.read(0xe9083, g[esp] + 28);
        g[edi] = flags.plus(g[edi], g[esi], 4);
        if (flags.logic(g[eax], 4)) {
            g[edx] = f.read(0xe908d, g[eax]);
            f.store(0xe908f, g[esp] + 16, g[edx]);
        }
        g[eax] = f.read(0xe9093, g[esp] + 32);
        if (flags.logic(g[eax], 4)) {
            g[eax] = f.read(0xe909b, g[eax]);
            f.store(0xe909d, g[esp] + 12, g[eax]);
        }
        g[ecx] = g[ebx]; call(0xe90a3, 0xc9550);
        if (test(g[eax])) current_activity();
        else activity();
        g[eax] = flags.logic(f.read(0xe94af, g[esp] + 28), 4);
        g[edi] = pop(0xe94b5); g[esi] = pop(0xe94b6); g[ebp] = pop(0xe94b7);
        if (!flags.zf) {
            g[edx] = f.read(0xe94ba, g[esp] + 4);
            f.store(0xe94be, g[eax], g[edx]);
        }
        g[eax] = flags.logic(f.read(0xe94c0, g[esp] + 20), 4);
        if (!flags.zf) {
            g[ecx] = f.read(0xe94c8, g[esp]);
            f.store(0xe94cb, g[eax], g[ecx]);
        }
        g[esp] = flags.plus(g[esp], 8, 4);
        return leave(0xe94d0, 12);
    }
    Word run() {
        if constexpr (Entry == 0x105010) return activate_item();
        else { static_assert(Entry == 0xe9050); return animation_event(); }
    }
};

} // namespace halo2::native_update_common::actions
