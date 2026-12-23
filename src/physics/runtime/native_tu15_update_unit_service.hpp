#pragma once
#include "physics/runtime/native_tu15_update_service.hpp"

namespace halo2::native_update_common::actions {
using moves::add_ss;

// Services used during an object's first update: allocate its record,
// visit child definitions, and dispatch authored attachment events.
template<Word Entry, class State, class Route>
struct UnitService : Service<Entry, State, Route> {
    using Base = Service<Entry, State, Route>;
    using Base::f; using Base::s; using Base::g; using Base::flags; using Base::call;
    using Base::pop; using Base::leave; using Base::tag; using Base::tag_offset; using Base::object_offset;
    decltype((s.xmm)) x = s.xmm;
    static constexpr Word headers = moves::object::globals::object_headers;
    static constexpr Word tags = moves::animation::globals::tag_instances;

    bool eligible() {
        const Fields definition(s.memory, g[ebp], 0xa6);
        flags.minus(f.template field<2>(0xc2297, definition, 0xa4), 2, 2);
        s.set(edx, flags.zf, 1);
        if (flags.logic(f.template field<1>(0xc22a2, definition, 0) & 1, 1) &&
            !flags.minus(f.field(0xc22a8, definition, 0x94), g[ebx], 4))
            return false;
        return flags.logic(g[ecx], 1) || !flags.logic(g[edx], 1);
    }

    void populate() {
        g[ecx] = f.read(0xc22d6, g[edx] + 0x44);
        {
            const Fields args(s.memory, g[esp] + 20, 10);
            g[eax] = f.field(0xc22d9, args, 0);
            s.set(edx, f.template field<2>(0xc22dd, args, 8), 2);
        }
        x[0] = f.scalar(0xc22e2, 0x46a0d0);
        g[esi] = flags.product(flags.logic(g[edi] & 0xffff, 4), 0x110);
        g[esi] = flags.plus(g[esi], g[ecx], 4);
        g[ecx] = f.read(0xc22fa, g[esp] + 24);
        f.store(0xc22fe, g[esi] + 4, g[eax]);
        g[eax] = f.read(0xc2301, g[esp] + 32);
        f.store(0xc2305, g[esi] + 0x4c, g[ecx]);
        s.set(ecx, f.read(0xc2308, g[esp] + 36, 2), 2);
        f.store(0xc230d, g[esi] + 2, 0, 2);
        f.store(0xc2313, g[esi] + 0x54, g[edx], 2);
        f.store(0xc2317, g[esi] + 0x50, g[eax]);
        f.store(0xc231a, g[esi] + 0x14, g[ebx]);
        f.store(0xc231d, g[esi] + 8, g[ebx]);
        f.store(0xc2320, g[esi] + 0x56, g[ecx], 2);
        f.store(0xc2324, g[esi] + 0x58, g[ebx]);
        f.store(0xc2327, g[esi] + 0x5c, g[ebx], 2);
        f.write_scalar(0xc232b, g[esi] + 0xd0, x[0]);
        f.write_scalar(0xc2333, g[esi] + 0xcc, x[0]);
        s.set(edx, flags.logic(~f.read(0xc233b, g[ebp], 1) & 1, 1), 1);
        s.set(eax, g[edx] & 255, 2);
        f.store(0xc2347, g[esi] + 2, g[eax], 2);
        f.store(0xc234b, g[esi] + 2, flags.logic(f.read(0xc234b, g[esi] + 2, 1) & 0xef, 1), 1);
        f.push(0xc234f, g[edi]);
        f.store(0xc2350, g[esi] + 16, g[ebx]);
        call(0xc2353, 0xc2cb0);
        g[ecx] = flags.increment(f.read(0xc2358, 0x4ecbd8), 4, true);
        f.store(0xc235f, g[esi] + 12, g[ecx]);
        f.store(0xc2362, g[esi] + 0x10c, g[ebx]);
    }

    Word create_record() {
        g[eax] = f.read(0xc2260, g[esp] + 4);
        g[ecx] = f.read(0xc2264, tags);
        g[edx] = f.read(0xc226a, 0x4f3218);
        g[eax] = flags.logic(g[eax] & 0xffff, 4);
        f.push(0xc2275, g[ebx]);
        g[eax] = flags.shift(g[eax], 4, 4);
        f.push(0xc2279, g[ebp]);
        g[ebp] = tag(0xc227a, g[ecx], g[eax]);
        g[ecx] = f.read(0xc227e, g[edx] + 8);
        g[ebx] = flags.logic(none, 4);
        flags.minus(g[ecx], 5, 4);
        f.push(0xc2287, g[esi]);
        g[eax] = g[ebx];
        s.set(ecx, flags.zf || !flags.minus(g[ecx], 4, 4) ? 1 : flags.logic(0, 1), 1);
        if (eligible()) {
            g[edx] = f.read(0xc22c0, 0x4ecbdc);
            f.push(0xc22c6, g[edi]);
            call(0xc22c7, 0x16e6a0);
            g[edi] = g[eax];
            if (flags.minus(g[edi], g[ebx], 4)) {
                f.reached(1);
                populate();
            } else f.reached(2);
            g[eax] = g[edi];
            g[edi] = pop(0xc236a);
        } else f.reached(0);
        return leave(0xc236b, 20, esi, ebp, ebx);
    }

    void default_transform() {
        g[ecx] = f.read(0xc16cc, 0x474ce8);
        f.store(0xc16d2, g[esp] + 12, 0, 2);
        g[edx] = f.read(0xc16d9, g[ecx]);
        f.store(0xc16db, g[esp] + 0x38, g[edx]);
        g[eax] = f.read(0xc16df, g[ecx] + 4);
        g[edx] = f.read(0xc16e2, 0x474d08);
        f.store(0xc16e8, g[esp] + 0x3c, g[eax]);
        g[ecx] = f.read(0xc16ec, g[ecx] + 8);
        f.store(0xc16ef, g[esp] + 0x40, g[ecx]);
        g[eax] = f.read(0xc16f3, g[edx]);
        f.store(0xc16f5, g[esp] + 0x14, g[eax]);
        g[ecx] = f.read(0xc16f9, g[edx] + 4);
        f.store(0xc16fc, g[esp] + 0x18, g[ecx]);
        g[edx] = f.read(0xc1700, g[edx] + 8);
        f.store(0xc1703, g[esp] + 0x1c, g[edx]);
    }

    bool resolve_marker() {
        g[eax] = f.read(0xc16a9, g[ebp] + 16);
        if (!flags.minus(g[eax], none, 4) || !flags.minus(g[eax], 0x600008a, 4)) return false;
        f.push(0xc16b8, 1);
        f.push(0xc16ba, g[eax]);
        f.push(0xc16bb, g[esi]);
        s.set(ecx, flags.logic(0, 1), 1);
        g[ebx] = g[esp] + 24;
        call(0xc16c2, 0xbad60);
        return flags.logic(g[eax], 2);
    }

    void play_sound() {
        g[esi] = f.read(0xc165e, g[esp] + 0x80);
        g[eax] = object_offset(g[esi]);
        g[eax] = f.body(0xc166f, g[ecx], g[eax]);
        s.set(ecx, f.read(0xc1673, g[eax] + 0xaa, 1), 1);
        g[ebx] = flags.shift(1, g[ecx] & 255, 4);
        g[edx] = flags.logic(none, 4);
        if (flags.logic(g[ebx] & 3, 1)) {
            f.push(0xc1688, 3);
            g[eax] = g[esi];
            call(0xc168c, 0xbcdf0);
            g[edx] = flags.logic(none, 4);
            if (flags.logic(g[eax], 4)) g[edx] = f.read(0xc1698, g[eax] + 0x13c);
        }
        if (!flags.logic(f.read(0xc169e, g[ebp] + 12, 1) & 1, 1) && flags.minus(g[edx], none, 4)) return;
        if (!resolve_marker()) default_transform();
        g[eax] = f.read(0xc1707, g[esp] + 12);
        g[ebx] = f.read(0xc170b, g[ebp] + 4);
        f.push(0xc170e, 0x3f800000);
        f.push(0xc1713, g[eax]);
        f.push(0xc1714, g[esi]);
        g[eax] = g[esp] + 0x20;
        g[ecx] = g[esp] + 0x44;
        call(0xc171d, 0x18be50);
    }

    Word event() {
        g[esp] = flags.minus(g[esp], 0x70, 4);
        f.push(0xc1633, g[ebx]);
        f.push(0xc1634, g[ebp]);
        g[ebp] = f.read(0xc1635, g[esp] + 0x84);
        s.set(eax, f.read(0xc163c, g[ebp], 2), 2);
        if (!flags.minus(g[eax], 1, 2) && flags.minus(f.read(0xc164a, g[ebp] + 4), none, 4)) {
            f.reached(0);
            g[ecx] = f.read(0xc1654, headers);
            g[ecx] = f.read(0xc165a, g[ecx] + 0x44);
            f.push(0xc165d, g[esi]);
            play_sound();
            g[esi] = pop(0xc1722);
            g[ebp] = pop(0xc1723);
            g[ebx] = pop(0xc1724);
            return f.finish(0xc1728, 0x70, 12, Fields(s.memory, g[esp] + 0x70, 4));
        }
        if (!flags.minus(g[eax], 2, 2)) {
            g[eax] = f.read(0xc1731, g[ebp] + 4);
            if (flags.minus(g[eax], none, 4)) {
                f.reached(1);
                g[edx] = f.read(0xc1739, g[esp] + 0x7c);
                x[0] = _mm_setzero_ps();
                f.push(0xc1740, 0);
                f.push(0xc1742, 0);
                f.push(0xc1744, 0);
                f.push(0xc1746, g[eax]);
                g[ebx] = flags.logic(0, 4);
                call(0xc1749, 0x179610);
                g[ebp] = pop(0xc174e);
                g[ebx] = pop(0xc174f);
                return f.finish(0xc1753, 0x70, 12, Fields(s.memory, g[esp] + 0x70, 4));
            }
        }
        f.reached(2);
        g[edx] = f.read(0xc1756, headers);
        f.push(0xc175c, g[edi]);
        g[edi] = f.read(0xc175d, g[esp] + 0x80);
        g[eax] = flags.logic(g[edi] & 0xffff, 4);
        g[ecx] = g[eax] * 3;
        g[eax] = f.read(0xc176e, g[edx] + 0x44);
        s.set(edx, f.read(0xc1771, g[eax] + g[ecx] * 4 + 3, 1), 1);
        if (!flags.logic(g[edx], 1)) {
            f.push(0xc1779, g[ebp]);
            call(0xc177a, 0xe7590);
        }
        g[edi] = pop(0xc177f);
        g[ebp] = pop(0xc1780);
        g[ebx] = pop(0xc1781);
        return f.finish(0xc1785, 0x70, 12, Fields(s.memory, g[esp] + 0x70, 4));
    }

    void link_child() {
        g[edx] = f.read(0xc0881, headers);
        g[edx] = f.read(0xc0887, g[edx] + 0x44);
        f.push(0xc088a, g[eax]);
        g[ecx] = g[eax];
        g[eax] = f.read(0xc088d, g[edi]);
        g[ecx] = flags.logic(g[ecx] & 0xffff, 4);
        f.push(0xc0895, g[eax]);
        g[eax] = f.read(0xc0896, g[edi] + 4);
        g[ecx] *= 3;
        g[esi] = f.body(0xc089c, g[edx], g[ecx]);
        f.push(0xc08a0, g[ebp]);
        call(0xc08a1, 0xbaf10);
        f.store(0xc08a6, g[esi] + 4, flags.logic(f.read(0xc08a6, g[esi] + 4) | 0x4000000, 4));
    }

    void spawn_child() {
        g[edx] = f.read(0xc082a, headers);
        g[edx] = f.read(0xc0830, g[edx] + 0x44);
        g[eax] = f.read(0xc0833, g[edx] + g[eax] + 8);
        g[edx] = f.read(0xc0837, g[eax] + 0xc8);
        f.store(0xc083d, g[esp] + 0x20, g[edx]);
        {
            const Fields status(s.memory, g[eax] + 0xc2, 6);
            g[edx] = f.field(0xc0841, status, 2);
            s.set(eax, f.template field<2>(0xc0847, status, 0), 2);
        }
        f.store(0xc084e, g[esp] + 0x1c, g[edx]);
        g[edx] = g[esp] + 0x1c;
        f.push(0xc0856, g[edx]);
        f.push(0xc0857, g[ebp]);
        f.push(0xc0858, g[ecx]);
        g[esi] = g[esp] + 0x34;
        f.store(0xc085d, g[esp] + 0x30, g[eax], 2);
        call(0xc0862, 0xb9960);
        g[esi] = g[esp] + 0x44;
        g[eax] = g[ebp];
        call(0xc086d, 0xbbe00);
        g[eax] = g[esp] + 0x28;
        f.push(0xc0876, g[eax]);
        call(0xc0877, 0xb9b70);
        if (flags.minus(g[eax], none, 4)) link_child();
        g[eax] = f.read(0xc08ad, g[esp] + 24);
    }

    void children() {
        f.store(0xc080f, g[esp] + 12, g[ecx]);
        f.push(0xc0813, g[edi]);
        do {
            g[edi] = f.read(0xc0814, g[ebx] + 0x20);
            g[esi] = f.read(0xc0817, g[esp] + 16);
            g[ecx] = f.read(0xc081b, g[edi] + g[esi] + 12);
            g[edi] = flags.plus(g[edi], g[esi], 4);
            if (flags.minus(g[ecx], none, 4)) spawn_child();
            {
                const Fields index(s.memory, g[esp] + 16, 8);
                g[ecx] = f.field(0xc08b1, index, 4);
                g[esi] = f.field(0xc08b5, index, 0);
            }
            g[edx] = f.read(0xc08b9, g[ebx] + 0x1c);
            g[ecx] = flags.increment(g[ecx], 4, false);
            g[esi] = flags.plus(g[esi], 16, 4);
            flags.minus(g[ecx], g[edx], 4);
            f.store(0xc08c2, g[esp] + 20, g[ecx]);
            f.store(0xc08c6, g[esp] + 16, g[esi]);
        } while (flags.sf != flags.of);
        g[edi] = pop(0xc08d0);
    }

    Word spawn_variant() {
        g[esp] = flags.minus(g[esp], 0xdc, 4);
        f.object_table(0xc0796);
        f.push(0xc079f, g[ebp]);
        g[ebp] = f.read(0xc07a0, g[esp] + 0xe4);
        g[eax] = flags.shift(object_offset(g[ebp]), 2, 4);
        g[ecx] = f.read(0xc07b4, g[edx] + g[eax] + 8);
        s.set(edx, f.read(0xc07b8, g[ecx] + 0xb1, 1), 1);
        flags.minus(g[edx], 0xff, 1);
        f.store(0xc07c1, g[esp] + 12, g[eax]);
        if (!flags.zf) {
            f.push(0xc07cb, g[ebx]);
            f.push(0xc07cc, g[esi]);
            g[esi] = f.read(0xc07cd, g[ecx]);
            g[ecx] = f.read(0xc07cf, tags);
            g[esi] = tag_offset(g[esi]);
            g[esi] = tag(0xc07de, g[ecx], g[esi]);
            g[esi] = f.read(0xc07e2, g[esi] + 0x38);
            g[ebx] = flags.product(tick::sx8(g[edx]), 0x38);
            g[esi] = tag_offset(g[esi]);
            g[ecx] = tag(0xc07f4, g[ecx], g[esi]);
            g[esi] = f.read(0xc07f8, g[ecx] + 0x54);
            g[edx] = f.read(0xc07fb, g[ebx] + g[esi] + 0x1c);
            g[ebx] = flags.plus(g[ebx], g[esi], 4);
            g[ecx] = flags.logic(0, 4);
            flags.minus(g[edx], g[ecx], 4);
            f.store(0xc0805, g[esp] + 16, g[ecx]);
            if (!flags.zf && flags.sf == flags.of) {
                f.reached(1);
                children();
            } else f.reached(0);
            g[esi] = pop(0xc08d1);
            g[ebx] = pop(0xc08d2);
        } else f.reached(2);
        g[ebp] = pop(0xc08d3);
        return f.finish(0xc08da, 0xdc, 4, Fields(s.memory, g[esp] + 0xdc, 4));
    }

    // A small set of animation event IDs changes the current unit state.
    // For two events the owner passes an explicit mode to the same callback.
    enum class Response { ignored, reset, first, second };
    Response response() {
        if (flags.zf) return Response::reset;
        if (flags.sf != flags.of) {
            if (!flags.minus(g[eax], 0xa0005b9, 4)) return Response::reset;
            if (flags.sf != flags.of) {
                if (!flags.minus(g[eax], 0x500000a, 4)) return Response::reset;
                if (!flags.minus(g[eax], 0x90006b2, 4)) return Response::first;
                flags.minus(g[eax], 0xa000040, 4);
            } else {
                g[eax] = flags.minus(g[eax], 0xb0005b2, 4);
                if (g[eax]) g[eax] = flags.minus(g[eax], 0xfffac1, 4);
                if (g[eax]) g[eax] = flags.minus(g[eax], 2, 4);
            }
        } else {
            if (!flags.minus(g[eax], 0xe00067d, 4)) return Response::reset;
            if (flags.sf != flags.of) {
                g[eax] = flags.minus(g[eax], 0xc0006b3, 4);
                if (flags.zf) return Response::second;
                g[eax] = flags.minus(g[eax], 0x1a, 4);
                if (g[eax]) g[eax] = flags.minus(g[eax], 0x1fff96b, 4);
            } else {
                g[eax] = flags.minus(g[eax], 0x11000074, 4);
                if (g[eax]) g[eax] = flags.minus(g[eax], 2, 4);
                if (g[eax]) g[eax] = flags.minus(g[eax], 0x300053d, 4);
            }
        }
        return flags.zf ? Response::reset : Response::ignored;
    }

    Word transition() {
        if (!flags.logic(f.read(0xe8f70, g[esp] + 4, 1) & 1, 1)) return leave(0xe9046, 8);
        flags.minus(g[eax], 0xc000077, 4);
        f.push(0xe8f80, g[edi]);
        const auto event = response();
        f.reached(unsigned(event));
        if (event == Response::first || event == Response::second) {
            const Word pc = event == Response::first ? 0xe8fa3 : 0xe8fdf;
            f.push(pc, event == Response::first ? 1 : 2);
            g[edi] = g[esi];
            call(pc + 4, 0xd1530);
            return leave(pc + 9, 8, edi);
        }
        if (event == Response::reset) {
            f.object_table(0xe8fff);
            g[eax] = object_offset(g[esi]);
            g[eax] = f.body(0xe9012, g[edx], g[eax]);
            g[ecx] = signed_word(f.read(0xe9016, g[eax] + 0x346, 2));
            g[edx] = flags.right(f.read(0xe901d, g[ecx] + g[eax] + 4), 26, 4, false);
            if (flags.logic(g[edx] & 1, 1)) {
                f.push(0xe9029, 0);
                g[edi] = g[esi];
                call(0xe902d, 0xd1530);
                if (!flags.logic(f.read(0xe9032, g[esp] + 12, 1) & 1, 1)) {
                    g[edi] = 26;
                    g[ecx] = g[esi];
                    call(0xe9040, 0xe8eb0);
                }
            }
        }
        return leave(0xe9045, 8, edi);
    }

    void speed() {
        g[ecx] = f.read(0xe75b9, g[ecx] + 0x44);
        g[eax] = f.read(0xe75bc, g[ecx] + g[eax] + 8);
        {
            const Fields velocity(s.memory, g[eax] + 0x88, 12);
            x[2] = _mm_set_ss(fp::f(f.field(0xe75c0, velocity, 0)));
            x[1] = _mm_set_ss(fp::f(f.field(0xe75c8, velocity, 4)));
            x[0] = _mm_set_ss(fp::f(f.field(0xe75d0, velocity, 8)));
        }
        g[ecx] = signed_word(f.read(0xe75d8, g[eax] + 0x12a, 2));
        x[3] = mul_ss(x[2], x[2]);
        x[2] = mul_ss(x[1], x[1]);
        x[1] = mul_ss(x[0], x[0]);
        x[0] = f.scalar(0xe75f4, 0x46a19c);
        x[3] = add_ss(x[3], x[2]);
        g[ecx] = flags.plus(g[ecx], g[eax], 4);
        x[3] = add_ss(x[3], x[1]);
        flags.scalar_compare(x[0], x[3], false);
        s.set(edx, flags.cf ? flags.logic(0, 1) : 1, 1);
    }

    void channel_weight() {
        x[0] = f.scalar(0xe763b, g[ecx] + 0x80);
        x[0] = add_ss(x[0], f.scalar(0xe7643, 0x46a0ec));
        x[2] = _mm_setzero_ps();
        flags.scalar_compare(x[2], x[0], false);
        if (!flags.cf && !flags.zf) x[0] = x[2];
        else {
            x[1] = f.scalar(0xe7658, 0x46a188);
            flags.scalar_compare(x[0], x[1], false);
            if (!flags.cf && !flags.zf) x[0] = x[1];
        }
        x[0] = mul_ss(x[0], f.scalar(0xe7668, 0x46a184));
        flags.scalar_compare(x[2], x[0], false);
        if (!flags.cf && !flags.zf) x[1] = x[2];
        else {
            flags.scalar_compare(x[0], x[3], false);
            x[1] = !flags.cf && !flags.zf ? x[3] : x[0];
        }
        x[0] = _mm_sub_ss(x[3], x[1]);
        flags.scalar_compare(x[2], x[0], false);
        f.write_scalar(0xe768f, g[esp], x[0]);
        if (!flags.cf && !flags.zf) {
            x[0] = x[2];
            f.write_scalar(0xe7699, g[esp], x[0]);
            s.set(edx, 1, 1);
            return;
        }
        flags.scalar_compare(x[0], x[3], false);
        if (!flags.cf && !flags.zf) {
            x[0] = x[3];
            f.write_scalar(0xe76a8, g[esp], x[0]);
            return;
        }
        x[1] = f.scalar(0xe76af, 0x46a0cc);
        flags.scalar_compare(x[1], x[0], false);
        if (!flags.cf && !flags.zf) s.set(edx, 1, 1);
    }

    void quantize_weight() {
        x[3] = f.scalar(0xe7611, 0x46a0d0);
        f.push(0xe7619, g[ebx]);
        g[ebx] = f.read(0xe761a, g[ecx] + 0x20);
        x[0] = x[3];
        flags.minus(g[ebx], none, 4);
        f.write_scalar(0xe7623, g[esp] + 4, x[0]);
        g[ebx] = pop(0xe7629);
        if (!flags.zf && flags.minus(f.read(0xe7630, g[ecx] + 0x26, 2), none, 2))
            channel_weight();
        x[0] = mul_ss(x[0], f.scalar(0xe76be, 0x46a2dc));
        const int count = _mm_cvttss_si32(x[0]);
        g[ecx] = Word(std::clamp(count, 0, 127));
        flags.logic(g[edx], 1);
        f.store(0xe76de, g[eax] + 0x39f, g[ecx], 1);
        if (flags.zf) {
            const bool alternate = f.read(0xe76e6, g[eax] + 0x348, 1) & 0x10;
            g[eax] = flags.increment(flags.logic(alternate ? 5 : 0, 4), 4, false);
        } else g[eax] = flags.logic(0, 4);
    }

    Word weight_call(Word pc) {
        switch (pc) {
        case 0xe7713:
            g[ecx] = f.read(pc, g[esp]);
            f.push(0xe7716, g[ecx]);
            f.push(0xe7717, g[eax]);
            g[edx] = flags.logic(0, 4);
            f.push(0xe771a, g[edi]);
            call(0xe771b, 0xe72e0);
            return leave(0xe7720, 4, ecx);
        case 0xe7724:
            g[edx] = f.read(pc, g[esp]);
            f.push(0xe7727, g[edx]);
            f.push(0xe7728, g[eax]);
            g[edx] = 1;
            f.push(0xe772e, g[edi]);
            call(0xe772f, 0xe72e0);
            return leave(0xe7734, 4, ecx);
        case 0xe7738:
            g[eax] = f.read(pc, g[esp]);
            f.push(0xe773b, g[eax]);
            f.push(0xe773c, 3);
            g[edx] = 2;
            f.push(0xe7743, g[edi]);
            call(0xe7744, 0xe72e0);
            return leave(0xe7749, 4, ecx);
        case 0xe774d:
            g[ecx] = f.read(pc, g[esp]);
            f.push(0xe7750, g[ecx]);
            f.push(0xe7751, 7);
            g[edx] = 2;
            f.push(0xe7758, g[edi]);
            call(0xe7759, 0xe72e0);
            [[fallthrough]];
        case 0xe775e:
            return leave(0xe775e, 4, ecx);
        default: throw std::runtime_error("Required original solver dispatch target unavailable");
        }
    }

    template<class Branch>
    Word weight(Branch branch) {
        f.push(0xe7590, g[ecx]);
        f.object_table(0xe7591);
        g[eax] = flags.shift(object_offset(g[edi]), 2, 4);
        g[edx] = f.read(0xe75a7, g[edx] + g[eax] + 8);
        if (!flags.minus(f.read(0xe75ab, g[edx] + 0x12a, 2), none, 2)) return leave(0xe775e, 4, ecx);
        speed();
        quantize_weight();
        f.reached(g[eax] == 0 ? 0 : g[eax] == 1 ? 1 : 2);
        g[edx] = f.read(0xe76fd, g[esp] + 8);
        g[ecx] = flags.plus(f.read(0xe7701, g[edx] + 8), 0xfffffffe, 4);
        flags.minus(g[ecx], 8, 4);
        if (!flags.cf && !flags.zf) return leave(0xe775e, 4, ecx);
        // The event table is part of the original image and the unit's
        // branch resolver defines both allowed targets and failure modes.
        return weight_call(branch(f.read(0xe770c, 0xe7764 + g[ecx]*4), s.image));
    }

    Word run() {
        if constexpr (Entry == 0xc2260) return create_record();
        if constexpr (Entry == 0xc1630) return event();
        if constexpr (Entry == 0xc0790) return spawn_variant();
        if constexpr (Entry == 0xe8f70) return transition();
    }
};

template<class State, class Reference, class Route, class Branch>
Word unit_weight(State &s, Reference reference, Route route, Branch branch) {
    return execute<0xe7590>(s, reference, [&](moves::Frame<State> &frame) {
        return UnitService<0xe7590, State, Route>{{{frame, route}}}.weight(branch);
    });
}
} // namespace halo2::native_update_common::actions
