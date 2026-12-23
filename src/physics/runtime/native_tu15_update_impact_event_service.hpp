#pragma once
#include "physics/runtime/native_tu15_update_service.hpp"
#include "physics/runtime/native_tu15_frame_root_words.hpp"
#include "physics/runtime/native_tu15_frame_packed_color.hpp"

namespace halo2::native_update_common::actions {

template<Word Entry, class State, class Route>
struct ImpactEventService : Service<Entry, State, Route> {
    using Base = Service<Entry, State, Route>;
    using Base::f; using Base::s; using Base::g; using Base::flags; using Base::call;
    using Base::pop; using Base::tag; using Base::object_offset;
    decltype((s.xmm)) x = s.xmm;
    static constexpr Word properties = 0x12c, parent = 20, threshold = 0xe6;
    static constexpr Word object_headers = 0x4ecbd0, tags = 0x4f0414, game = 0x4f3218;
    // Original local offsets after saving all four nonvolatile registers.
    enum Local : Word {
        count = 16, material = 20, grouped = 24, direction = 28, definition = 40,
        unbound = 44, source = 48, position = 60, ordinal = 72, scale = 76,
        distance = 80, ray = 84, contact = 132, object = 408
    };
    Word at(Word offset) const { return g[esp] + offset; }
    bool positive() const { return !flags.zf && flags.sf == flags.of; }
    bool bit(Word &value, unsigned shift) {
        value = flags.right(value, shift, 4, false);
        return flags.logic(value & 1, 1);
    }
    void point(Word pc, Word address, auto a, auto b, auto c) {
        const Fields value(s.memory, address, 12);
        g[a] = f.field(pc, value, 0);
        g[b] = f.field(pc + 2, value, 4);
        g[c] = f.field(pc + 5, value, 8);
    }
    void count_children() {
        g[eax] = f.read(0x101408, g[esi] + 16);
        if (!flags.minus(g[eax], none, 4)) return;
        g[edi] = f.read(0x101410, g[ebp]);
        do {
            g[eax] = flags.logic(g[eax] & 0xffff, 4);
            g[edx] = 3*g[eax];
            g[eax] = f.body(0x10141b, g[ecx], g[edx]);
            if (!flags.minus(f.read(0x10141f, g[eax]), g[edi], 4)) {
                g[edx] = f.read(0x101423, g[eax] + properties);
                if (!bit(g[edx], 6))
                    f.store(0x101431, at(count), flags.increment(f.read(0x101431, at(count)), 4, false));
            }
            g[eax] = f.read(0x101435, g[eax] + 12);
        } while (flags.minus(g[eax], none, 4));
    }
    bool collect() {
        g[eax] = g[edi];
        if (bit(g[eax], 6)) return false;
        g[eax] = f.read(0x1013d8, g[ebp] + parent);
        if (!flags.minus(g[eax], none, 4)) return false;
        g[ecx] = f.read(0x1013e4, g[ecx] + 68);
        g[eax] = flags.logic(g[eax] & 0xffff, 4);
        g[edx] = g[eax]*3;
        g[esi] = f.body(0x1013ef, g[ecx], g[edx]);
        s.set(eax, f.read(0x1013f3, g[esi] + 0x10a, 1), 1);
        s.set(eax, flags.right(g[eax] & 255, 2, 1, false), 1);
        flags.logic(g[eax] & 1, 1);
        f.store(0x1013fe, at(count), 0);
        if (flags.zf) count_children();
        s.set(eax, f.read(0x10143d, g[esi] + 0xaa, 1), 1);
        if (flags.logic(g[eax], 1)) return false;
        s.set(eax, f.read(0x10144b, g[ebx] + threshold, 2), 2);
        if (!flags.logic(g[eax], 2)) return false;
        flags.minus(f.read(0x10145b, at(count), 2), g[eax], 2);
        if (!positive()) return false;
        if (flags.minus(f.read(0x101466, g[esi] + 0x13c), none, 4)) {
            g[eax] = f.read(0x10146f, game);
            if (!flags.minus(f.read(0x101474, g[eax] + 8), 1, 4)) return false;
        }
        return true;
    }

    void accumulate() {
        g[edx] = f.read(0x1014e7, g[edi] + properties);
        x[0] = _mm_setzero_ps();
        g[edx] = flags.logic(g[edx] | 64, 4);
        g[ecx] = g[edx];
        f.store(0x1014f5, g[edi] + properties, g[edx]);
        g[ecx] = flags.logic(g[ecx] | 0x1000, 4);
        f.store(0x101501, g[edi] + properties, g[ecx]);
        g[esi] = at(source);
        f.write_scalar(0x10150b, g[edi] + 0x158, x[0]);
        f.write_scalar(0x101513, g[edi] + 0x160, x[0]);
        call(0x10151b, 0xbbe00);
        // The last component reverses the operands. This matters for NaNs.
        for (Word i = 0; i < 3; ++i) {
            const Word pc = 0x101520 + 18*i;
            const Word a = at(direction + 4*i), b = at(source + 4*i);
            x[0] = f.scalar(pc, i == 2 ? b : a);
            x[0] = moves::add_ss(x[0], f.scalar(pc + 6, i == 2 ? a : b));
            f.write_scalar(pc + 12, a, x[0]);
        }
    }
    template<class Spill>
    void adjust(Spill spill) {
        g[esi] = f.read(0x101558, 0x4f3cd8);
        for (Word i = 0; i < 2; ++i) {
            g[ecx] = g[esi];
            call(i ? 0x101573 : 0x101560, 0x25980);
            const Word pc = i ? 0x101578 : 0x101565;
            const Word address = g[edi] + (i ? 0x160 : 0x158);
            f.position(pc);
            s.fp.st(0) = fp::mul(s.fp.st(0), fp::ext(fp::f(f.read(pc, address))));
            if (!i) g[ecx] = g[esi];
            const Word write = i ? 0x10157e : 0x10156d;
            f.position(write);
            f.store(write, address, spill(s.fp.st(0), s.fp.status));
            s.fp.pop();
        }
    }
    template<class Spill>
    void combine(Spill spill) {
        g[ecx] = f.read(0x10147e, 0x474ce8);
        point(0x101484, g[ecx], edx, eax, ecx);
        f.store(0x10148c, at(direction + 4), g[eax]);
        g[eax] = f.read(0x101490, g[esi] + 16);
        flags.minus(g[eax], none, 4);
        f.store(0x101496, at(direction), g[edx]);
        f.store(0x10149a, at(direction + 8), g[ecx]);
        while (!flags.zf) {
            g[ecx] = flags.logic(g[eax] & 0xffff, 4);
            g[edx] = g[ecx]*3;
            g[ecx] = f.read(0x1014af, object_headers);
            g[ecx] = f.read(0x1014b5, g[ecx] + 68);
            g[edi] = f.body(0x1014b8, g[ecx], g[edx]);
            g[edx] = f.read(0x1014bc, g[edi]);
            if (!flags.minus(g[edx], f.read(0x1014be, g[ebp]), 4)) {
                g[ecx] = f.read(0x1014c7, g[edi] + properties);
                if (!bit(g[ecx], 6)) {
                    s.set(edx, f.read(0x1014d9, at(count), 2), 2);
                    flags.minus(g[edx], f.read(0x1014de, g[ebx] + threshold, 2), 2);
                    if (positive()) adjust(spill);
                    else accumulate();
                    f.store(0x101584, at(count), flags.increment(f.read(0x101584, at(count)), 4, true));
                }
            }
            g[eax] = f.read(0x101588, g[edi] + 12);
            flags.minus(g[eax], none, 4);
        }
        g[eax] = signed_word(f.read(0x101594, g[ebx] + threshold, 2));
        x[0] = f.scalar(0x10159b, 0x46a0d0);
        g[ecx] = f.read(0x1015a3, g[ebp] + parent);
        g[ebx] = f.read(0x1015a6, at(object));
        x[1] = _mm_cvtsi32_ss(x[1], std::bit_cast<std::int32_t>(g[eax]));
        x[0] = _mm_div_ss(x[0], x[1]);
        for (Word i = 0; i < 3; ++i) {
            const Word slot = at(direction + 4*i);
            x[1] = f.scalar(0x1015b5 + i*16, slot);
            x[1] = mul_ss(x[1], x[0]);
            f.write_scalar(0x1015bf + i*16, slot, x[1]);
        }
        f.store(0x1015e5, at(material), g[ecx]);
        call(0x1015e9, 0xbbac0);
        g[edx] = g[ebp] + 100;
        point(0x1015f1, g[edx], eax, ecx, edx);
        f.push(0x1015f9, 0); f.push(0x1015fb, 0);
        f.store(0x1015fd, at(56), g[eax]);
        f.store(0x101601, at(60), g[ecx]);
        f.store(0x101605, at(64), g[edx]);
        g[edi] = g[ebx];
        f.push(0x10160b, g[edi]);
        g[edx] = flags.logic(0, 4);
        g[ecx] = flags.logic(0, 4);
        g[eax] = at(40);
        call(0x101614, 0xb95d0);
        g[eax] = f.read(0x101619, g[ebp] + parent);
        f.push(0x10161c, g[eax]);
        g[ecx] = at(52);
        call(0x101621, 0xbe200);
        g[ebx] = f.read(0x101626, at(definition));
        f.store(0x10162a, at(grouped), 1, 1);
    }

    void attachment() {
        {
            const Fields origin(s.memory, at(position), 12);
            g[eax] = f.field(0x10165c, origin, 8);
            g[ecx] = f.field(0x101660, origin, 0);
            g[edx] = f.field(0x101664, origin, 4);
        }
        f.store(0x101668, at(104), g[eax]);
        g[eax] = g[esi];
        f.store(0x10166e, at(96), g[ecx]);
        f.store(0x101672, at(100), g[edx]);
        if (!native_frame_packed_color::transfer_port(f, 0x101676u, 0x10167bu))
            call(0x101676, 0x18bbc0);
        g[ecx] = f.read(0x10167b, 0x474d04);
        g[edx] = f.read(0x101681, g[ecx]);
        x[0] = f.scalar(0x101683, 0x46a0d0);
        f.store(0x10168b, at(108), g[eax]);
        {
            const Fields axes(s.memory, g[ecx] + 4, 8);
            g[eax] = f.field(0x10168f, axes, 0);
            g[ecx] = f.field(0x101692, axes, 4);
        }
        f.store(0x101695, at(112), g[edx]);
        g[edx] = f.read(0x101699, g[ebp] + 40);
        f.store(0x10169c, at(120), g[ecx]);
        g[ecx] = f.read(0x1016a0, g[ebx] + 0x124);
        f.store(0x1016a6, at(116), g[eax]);
        g[eax] = f.read(0x1016aa, g[ebp] + 44);
        f.store(0x1016ad, at(124), g[edx]);
        f.push(0x1016b1, g[ecx]);
        g[edx] = at(100);
        f.store(0x1016b6, at(132), g[eax]);
        call(0x1016bd, 0x18c3e0);
    }
    void locate() {
        g[eax] = f.read(0x10162f, at(object));
        g[esi] = at(position);
        call(0x10163a, 0xbbe00);
        g[eax] = f.read(0x10163f, at(object));
        g[edi] = at(ray);
        g[esi] = at(direction);
        call(0x10164e, 0xbbff0);
        if (flags.minus(f.read(0x101653, g[ebx] + 0x124), none, 4)) attachment();
        s.set(eax, f.read(0x1016c2, at(object + 4), 1), 1);
        if (!flags.logic(g[eax], 1)) return;
        g[eax] = f.read(0x1016cd, at(object));
        call(0x1016d4, 0x102410);
        if (!flags.minus(g[eax], none, 4)) return;
        g[edx] = f.read(0x1016de, 0x51df54);
        x[0] = f.scalar(0x1016e4, g[edx] + 4);
        x[0] = _mm_sub_ss(x[0], f.scalar(0x1016e9, at(object + 8)));
        f.push(0x1016f2, g[ecx]);
        f.write_scalar(0x1016f3, g[esp], x[0]);
        f.push(0x1016f8, 0);
        g[esi] = g[eax];
        call(0x1016fc, 0x17ea60);
    }

    void notify_parent() {
        f.push(0x101749, g[eax]);
        g[edx] = at(0x110);
        f.store(0x101751, at(0x18c), 0xffff, 2);
        call(0x10175b, 0xd8bb0);
        g[edx] = f.read(0x101760, at(definition));
        s.set(eax, f.read(0x101764, g[edx] + 0x128, 1), 1);
        g[ecx] = f.read(0x10176a, at(0x110));
        x[0] = f.scalar(0x101771, at(scale));
        s.set(eax, flags.logic(g[eax] & 63, 1), 1);
        s.set(eax, flags.logic(g[eax] | 128, 1), 1);
        f.store(0x10177b, at(0x190), g[eax], 1);
        g[eax] = f.read(0x101782, at(object));
        g[ecx] = flags.logic(g[ecx] | 0x1008, 4);
        g[edi] = flags.logic(0, 4);
        g[esi] = at(0x148);
        f.write_scalar(0x101798, at(0x160), x[0]);
        f.store(0x1017a1, at(0x110), g[ecx]);
        call(0x1017a8, 0xbbff0);
        g[edi] = f.read(0x1017ad, at(object));
        g[esi] = at(0x130);
        g[eax] = g[edi];
        call(0x1017bd, 0xbbe00);
        {
            const Fields origin(s.memory, at(0x130), 12);
            g[ecx] = f.field(0x1017c2, origin, 0);
            g[eax] = f.field(0x1017c9, origin, 8);
            g[edx] = f.field(0x1017d0, origin, 4);
        }
        f.store(0x1017d7, at(0x13c), g[ecx]);
        s.set(ecx, f.read(0x1017de, g[ebp] + 0x1a8, 2), 2);
        f.store(0x1017e5, at(0x144), g[eax]);
        f.store(0x1017ec, at(0x18a), g[ecx], 2);
        g[ecx] = at(0x114);
        g[eax] = g[edi];
        f.store(0x1017fd, at(0x140), g[edx]);
        call(0x101804, 0xbe1c0);
        f.push(0x101809, 0); f.push(0x10180b, none);
        f.push(0x10180d, none); f.push(0x10180f, none);
        f.push(0x101811, g[ebx]);
        g[edx] = at(0x120);
        f.push(0x101819, g[edx]);
        call(0x10181a, 0xda0d0);
    }
    void direct_event() {
        g[eax] = f.read(0x101701, game);
        if (!flags.minus(f.read(0x101706, g[eax] + 12, 1), 4, 1)) return;
        g[ecx] = f.read(0x101710, g[ebp] + properties);
        bool use_group = bit(g[ecx], 10);
        if (use_group) g[eax] = f.read(0x101722, g[ebx] + 0x160);
        else {
            s.set(eax, f.read(0x10187e, at(grouped), 1), 1);
            use_group = flags.logic(g[eax], 1);
            g[eax] = use_group ? f.read(0x101886, g[ebx] + 0x130) : f.read(0x101891, g[ebx] + 0x10c);
        }
        if (use_group) {
            s.set(ecx, f.read(0x101728, at(grouped), 1), 1);
            flags.logic(g[ecx], 1);
            g[ebx] = f.read(0x10172e, at(material));
        }
        if (!use_group || flags.zf) g[ebx] = f.read(0x101734, g[ebp] + parent);
        if (flags.minus(g[ebx], none, 4) && flags.minus(g[eax], none, 4)) notify_parent();
        g[ebx] = f.read(0x10181f, at(definition));
    }

    bool probe_surface() {
        s.set(eax, f.read(0x101823, g[ebp] + 0x132, 2), 2);
        x[0] = f.scalar(0x10182a, g[ebx] + 0x134);
        g[edi] = flags.logic(0, 4);
        flags.scalar_compare(x[0], f.scalar(0x101834, 0x46a0e8), true);
        f.store(0x10183b, at(material), g[eax], 2);
        s.set(eax, flags.bits() | 2, 1, 8);
        flags.logic((g[eax] >> 8) & 0x44, 1);
        f.write_scalar(0x101844, at(distance), x[0]);
        f.store(0x10184a, at(count), g[edi]);
        if (!flags.pf || flags.minus(f.read(0x101854, g[ebp] + parent), none, 4) ||
            flags.logic(f.read(0x10185e, g[ebp] + 0xc1, 1) & 1, 1)) return false;
        s.set(ecx, f.read(0x10186b, 0x48a0b0, 2), 2);
        f.store(0x101872, at(material), g[ecx], 2);
        g[esi] = 0x45efb4;
        for (;;) {
            g[eax] = f.read(0x1018a2, at(object));
            x[1] = f.scalar(0x1018a9, g[esi] - 8);
            g[edx] = at(contact);
            f.push(0x1018b5, g[edx]); f.push(0x1018b6, none);
            x[1] = mul_ss(x[1], x[0]);
            f.write_scalar(0x1018bc, at(92), x[1]);
            x[1] = f.scalar(0x1018c2, g[esi] - 4);
            f.push(0x1018c7, g[eax]);
            g[ecx] = at(96);
            x[1] = mul_ss(x[1], x[0]);
            f.push(0x1018d0, g[ecx]);
            g[edx] = at(76);
            f.write_scalar(0x1018d5, at(104), x[1]);
            x[1] = f.scalar(0x1018db, g[esi]);
            f.push(0x1018df, g[edx]);
            x[1] = mul_ss(x[1], x[0]);
            f.push(0x1018e4, 0x2480000f);
            f.store(0x1018e9, at(192), 0xffff, 2);
            f.write_scalar(0x1018f3, at(116), x[1]);
            call(0x1018f9, 0x16c620);
            if (flags.logic(g[eax], 1)) {
                s.set(eax, f.read(0x10190f, at(168), 2), 2);
                f.store(0x101917, at(material), g[eax], 2);
                return false;
            }
            g[edi] = flags.plus(g[edi], 12, 4);
            g[esi] = flags.plus(g[esi], 12, 4);
            flags.minus(g[edi], 12, 4);
            if (!flags.cf) return true;
            x[0] = f.scalar(0x10189c, at(distance));
        }
    }

    void select_effect() {
        s.set(eax, f.read(0x101921, at(grouped), 1), 1);
        if (flags.logic(g[eax], 1)) g[esi] = f.read(0x101929, g[ebx] + 0x114);
        else {
            s.set(eax, f.read(0x101931, at(unbound), 1), 1);
            g[esi] = flags.logic(g[eax], 1) ? f.read(0x101939, g[ebx] + 0xf4)
                                            : f.read(0x101941, g[ebx] + 0xfc);
        }
        f.object_table(0x101947);
        g[eax] = f.read(0x101950, at(ordinal));
        g[eax] = f.read(0x101954, g[edx] + g[eax] + 8);
        {
            const Fields location(s.memory, g[eax] + 0xc2, 10);
            g[ecx] = f.field(0x101958, location, 6);
            g[edx] = f.field(0x10195e, location, 2);
            s.set(eax, f.template field<2>(0x101964, location, 0), 2);
        }
        g[edi] = flags.logic(none, 4);
        flags.minus(f.read(0x10196e, at(material), 2), g[edi], 2);
        f.store(0x101973, at(source + 4), g[ecx]);
        f.store(0x101977, at(source), g[edx]);
        f.store(0x10197b, at(source + 8), g[eax], 2);
        if (flags.zf) return;
        g[ecx] = f.read(0x101982, g[ebp] + properties);
        if (bit(g[ecx], 9)) return;
        g[ecx] = f.read(0x101990, g[ebp] + properties);
        g[eax] = f.read(0x101996, at(material));
        g[ecx] = flags.logic(g[ecx] | 0x200, 4);
        g[edx] = g[ebp] + 0x134;
        f.push(0x1019a6, g[edx]); f.push(0x1019a7, g[eax]);
        f.store(0x1019a8, g[ebp] + properties, g[ecx]);
        g[ecx] = at(56);
        f.push(0x1019b2, g[ecx]);
        g[edx] = at(40);
        f.push(0x1019b7, g[edx]);
        g[eax] = at(76);
        f.push(0x1019bc, g[eax]);
        g[eax] = f.read(0x1019bd, g[ebp]);
        f.store(0x1019c0, at(36), 4);
        call(0x1019c8, 0x101ea0);
    }
    void publish_effect() {
        if (flags.minus(g[esi], g[edi], 4)) {
            s.set(eax, f.read(0x1019d1, at(grouped), 1), 1);
            flags.logic(g[eax], 1);
            g[eax] = f.read(0x1019d7, at(count));
            g[eax] = flags.logic(g[eax] | (flags.zf ? 1u : 2u), 4);
            g[ecx] = f.read(0x1019e5, at(unbound));
            g[edx] = f.read(0x1019e9, at(grouped));
            f.push(0x1019ed, g[ecx]);
            f.store(0x1019ee, at(20), g[eax]);
            f.push(0x1019f2, g[edx]);
            g[edx] = f.read(0x1019f3, g[ebp]);
            g[esi] = at(56);
            g[ecx] = at(36);
            g[eax] = at(68);
            call(0x101a02, 0x101bc0);
        }
        flags.minus(f.read(0x101a07, g[ebx] + 0x124), g[edi], 4);
        g[ecx] = f.read(0x101a0d, at(count));
        if (!flags.zf) g[ecx] = flags.logic(g[ecx] | 8, 4);
        g[eax] = f.read(0x101a16, game);
        const auto mode = std::uint8_t(f.read(0x101a1b, g[eax] + 12, 1));
        g[eax] = Word(std::int32_t(std::bit_cast<std::int8_t>(mode)));
        g[eax] = flags.minus(g[eax], 2, 4);
        if (flags.zf) return;
        g[eax] = flags.minus(g[eax], 2, 4);
        if (flags.zf || !flags.logic(g[ecx], 4)) return;
        g[edx] = g[ebp] + 0x134;
        f.push(0x101a33, g[edx]);
        g[edx] = f.read(0x101a34, at(object + 4));
        g[eax] = at(24);
        f.push(0x101a3f, g[eax]); f.push(0x101a40, g[edx]);
        g[ebx] = g[ecx];
        call(0x101a43, 0xb2710);
        g[ebx] = f.read(0x101a48, at(definition));
    }

    bool radial() {
        g[eax] = f.read(0x101a4c, game);
        if (!flags.minus(f.read(0x101a51, g[eax] + 12, 1), 4, 1)) return false;
        s.set(eax, f.read(0x101a5b, at(grouped), 1), 1);
        if (flags.logic(g[eax], 1)) g[eax] = f.read(0x101a63, g[ebx] + 0x11c);
        else {
            g[ecx] = f.read(0x101a6b, g[ebp] + properties);
            g[eax] = bit(g[ecx], 10) ? f.read(0x101a79, g[ebx] + 0x158)
                                     : f.read(0x101a81, g[ebx] + 0x104);
        }
        return flags.minus(g[eax], none, 4);
    }
    void radial_event() {
        f.push(0x101a90, g[eax]);
        g[edx] = at(136);
        f.store(0x101a98, at(260), 0xffff, 2);
        call(0x101aa2, 0xd8bb0);
        s.set(edx, f.read(0x101aa7, g[ebx] + 0x128, 1), 1);
        g[eax] = f.read(0x101aad, object_headers);
        g[esi] = f.read(0x101ab2, at(object));
        x[0] = f.scalar(0x101ab9, at(scale));
        s.set(edx, flags.logic(g[edx] & 63, 1), 1);
        f.store(0x101ac2, at(264), g[edx], 1);
        g[ecx] = f.read(0x101ac9, g[eax] + 68);
        g[edx] = f.read(0x101acc, at(ordinal));
        g[eax] = f.read(0x101ad0, g[ecx] + g[edx] + 8);
        g[ecx] = f.read(0x101ad4, g[eax] + 0xc8);
        f.store(0x101ada, at(144), g[ecx]);
        g[edx] = f.read(0x101ae1, g[eax] + 0xc4);
        f.store(0x101ae7, at(140), g[edx]);
        s.set(eax, f.read(0x101aee, g[eax] + 0xc2, 2), 2);
        f.store(0x101af5, at(148), g[eax], 2);
        g[eax] = at(160);
        g[ecx] = g[esi];
        f.write_scalar(0x101b06, at(216), x[0]);
        if (!native_frame_root_words::transfer_port(f, 0x101b0fu, 0x101b14u, g[ecx], g[eax]))
            call(0x101b0f, 0xbc330);
        {
            const Fields origin(s.memory, at(position), 12);
            g[edx] = f.field(0x101b14, origin, 8);
            g[ecx] = f.field(0x101b18, origin, 4);
            g[eax] = f.field(0x101b1c, origin, 0);
        }
        f.store(0x101b20, at(188), g[edx]); f.store(0x101b27, at(176), g[edx]);
        g[edx] = f.read(0x101b2e, at(direction + 4));
        f.store(0x101b32, at(184), g[ecx]); f.store(0x101b39, at(172), g[ecx]);
        g[ecx] = f.read(0x101b40, at(direction));
        f.store(0x101b44, at(196), g[edx]); f.store(0x101b4b, at(180), g[eax]);
        f.store(0x101b52, at(168), g[eax]);
        g[eax] = f.read(0x101b59, at(direction + 8));
        f.store(0x101b5d, at(192), g[ecx]);
        s.set(ecx, f.read(0x101b64, g[ebp] + 0x1a8, 2), 2);
        f.push(0x101b6b, none);
        g[edx] = at(136);
        f.push(0x101b74, g[edx]);
        f.store(0x101b75, at(208), g[eax]);
        f.store(0x101b7c, at(266), g[ecx], 2);
        call(0x101b84, 0xd91d0);
    }
    void finish_event() {
        if (radial()) radial_event();
        else g[esi] = f.read(0x101b8b, at(object));
        f.push(0x101b92, g[esi]);
        call(0x101b93, 0xd6e40);
        g[eax] = flags.logic(0, 4);
        s.set(eax, f.read(0x101b9a, g[ebx] + 0xe4, 2), 2);
        f.push(0x101ba1, 1);
        g[ecx] = at(64);
        f.push(0x101ba7, g[eax]); f.push(0x101ba8, 3);
        f.push(0x101baa, g[ecx]); f.push(0x101bab, g[esi]);
        call(0x101bac, 0x1d2940);
        const Fields saved(s.memory, g[esp], 12);
        g[edi] = f.pop(0x101bb1, saved); g[esi] = f.pop(0x101bb2, saved);
        g[ebx] = f.pop(0x101bb3, saved);
    }
    template<class Spill>
    Word run(Spill spill) {
        static_assert(Entry == 0x101330);
        g[esp] = flags.minus(g[esp], 0x184, 4);
        g[eax] = f.read(0x101336, at(0x188));
        f.object_table(0x10133d);
        g[eax] = flags.shift(object_offset(g[eax]), 2, 4);
        f.push(0x101351, g[ebp]);
        g[ebp] = f.read(0x101352, g[edx] + g[eax] + 8);
        f.store(0x101356, at(60), g[eax]);
        g[eax] = f.read(0x10135a, g[ebp] + properties);
        if (!bit(g[eax], 12)) {
            g[edx] = f.read(0x10136b, g[ebp]);
            g[eax] = f.read(0x10136e, tags);
            x[0] = f.scalar(0x101373, g[ebp] + 0x188);
            f.push(0x10137b, g[ebx]);
            g[edx] = flags.logic(g[edx] & 0xffff, 4);
            f.push(0x101382, g[esi]); f.push(0x101383, g[edi]);
            g[edi] = f.read(0x101384, g[ebp] + properties);
            g[edx] = flags.shift(g[edx], 4, 4);
            g[ebx] = tag(0x10138d, g[eax], g[edx]);
            g[edi] = flags.logic(g[edi] | 0x1000, 4);
            f.store(0x101397, g[ebp] + properties, g[edi]);
            g[edx] = f.read(0x10139d, g[ebx] + 0xbc);
            bit(g[edx], 3);
            f.store(0x1013a9, at(definition), g[ebx]);
            f.store(0x1013ad, at(grouped), 0, 1);
            f.store(0x1013b2, at(material), none);
            f.store(0x1013ba, at(unbound), 1, 1);
            f.write_scalar(0x1013bf, at(scale), x[0]);
            if (!flags.zf && collect()) combine(spill);
            locate();
            direct_event();
            if (!probe_surface()) f.store(0x10191c, at(unbound), 0, 1);
            select_effect();
            publish_effect();
            finish_event();
        }
        g[ebp] = pop(0x101bb4);
        return f.finish(0x101bbb, 0x184, 12, Fields(s.memory, at(0x184), 4));
    }
    Word run() {
        return run([](long double value, auto &) { return fp::u(fp::spill(value)); });
    }
};

// Combat publishes x87 C1 on single spills. LiveSupport's owner preserves
// the existing status word. Both copies share the callback-visible body.
template<class State, class Reference, class Route, class Spill>
Word impact_event(State &s, Reference reference, Route route, Spill spill) {
    return execute<0x101330>(s, reference, [&](moves::Frame<State> &frame) {
        return ImpactEventService<0x101330, State, Route>{{{frame, route}}}.run(spill);
    });
}
} // namespace halo2::native_update_common::actions
