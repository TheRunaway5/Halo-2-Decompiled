#pragma once
#include "physics/runtime/native_tu15_update_service.hpp"
#include "physics/runtime/native_tu15_frame_stores.hpp"

namespace halo2::native_update_common::actions {
template<Word Entry, class State, class Route>
struct BitmapService : Service<Entry, State, Route> {
    using Base = Service<Entry, State, Route>;
    using Base::f; using Base::s; using Base::g; using Base::flags;
    using Base::pop; using Base::call; using Base::leave;
    struct Record {
        std::uint16_t identifier;
        std::uint8_t flags, ready;
        Word level, priority, request, bitmap;
        Word descriptor[5];
    };
    struct Bitmap {
        Word signature;
        std::int16_t width, height;
        std::int8_t depth;
        std::uint8_t unused;
        std::int16_t type, format, flags;
        std::byte metadata[12];
        Word offset[3], resource[3], size[3], address[3];
    };
    static_assert(sizeof(Record) == 40 && offsetof(Record, descriptor) == 20);
    static_assert(offsetof(Bitmap, offset) == 28 && offsetof(Bitmap, resource) == 40 &&
                  offsetof(Bitmap, size) == 52 && offsetof(Bitmap, address) == 64);

    Word allocate() {
        f.push(0x1300b0, g[ebx]); f.push(0x1300b1, g[ebp]);
        g[ebp] = f.read(0x1300b2, g[esp] + 12);
        s.set(ebx, g[eax], 1);
        flags.logic(g[ebx], 1);
        f.push(0x1300ba, g[edi]);
        g[edi] = g[ecx];
        if (flags.zf) {
            s.set(eax, f.read(0x1300bf, g[esp] + 20, 1), 1);
            flags.logic(g[eax], 1);
        }
        s.set(eax, flags.zf ? flags.logic(0, 1) : 1, 1);
        g[ecx] = f.read(0x1300cd, g[edi] + offsetof(Bitmap, size) + 4*g[ebp]);
        s.set(eax, flags.minus(0, g[eax], 1), 1);
        g[eax] = flags.borrow(g[eax], g[eax], 4);
        g[eax] = flags.plus(flags.logic(g[eax] & ~2u, 4), 5, 4);
        f.push(0x1300db, g[eax]);
        g[eax] = f.read(0x1300dc, 0x4f2d34);
        f.push(0x1300e1, g[ecx]); f.push(0x1300e2, g[eax]);
        call(0x1300e3, 0x13fe50);
        flags.logic(g[ebx], 1);
        f.store(0x1300ea, g[esp] + 16, g[eax]);
        if (!flags.zf) {
            s.set(ecx, f.read(0x1300f0, g[esp] + 20, 1), 1);
            if (!flags.logic(g[ecx], 1)) f.store(0x1300f8, g[esp] + 24, 7);
        }
        if (!flags.minus(g[eax], none, 4)) {
            g[edi] = pop(0x1301cf); g[ebp] = pop(0x1301d0);
            s.set(eax, flags.logic(0, 1), 1);
            return leave(0x1301d3, 12, ebx);
        }
        g[ecx] = f.read(0x130109, 0x4f2d34);
        g[edx] = f.read(0x13010f, g[ecx] + 100);
        g[edx] = f.read(0x130112, g[edx] + 68);
        g[ecx] = f.read(0x130115, g[ecx] + 52);
        f.push(0x130118, g[esi]);
        g[esi] = flags.logic(g[eax] & 0xffff, 4);
        g[ebx] = g[esi]*3;
        g[ebx] = f.read(0x130124, g[edx] + g[ebx]*8 + 8);
        g[edx] = f.read(0x130128, 0x4f2d24);
        g[ebx] = flags.shift(g[ebx], g[ecx] & 255, 4);
        g[ebx] = flags.plus(g[ebx], f.read(0x130130, 0x4f2d30), 4);
        call(0x130136, 0x16e770);
        g[ecx] = f.read(0x13013b, g[edx] + 68);
        g[eax] = g[esi]*5;
        g[esi] = g[ecx] + g[eax]*8;
        f.store(0x130144, g[esi] + offsetof(Record, ready), 0, 1);
        const Word state = g[esi] + offsetof(Record, flags);
        f.store(0x130148, state, flags.logic(f.read(0x130148, state, 1) & 254, 1), 1);
        f.store(0x13014c, g[esi] + offsetof(Record, level), g[ebp]);
        f.store(0x13014f, g[esi] + offsetof(Record, bitmap), g[edi]);
        g[edx] = flags.logic(0, 4);
        flags.logic(g[ebp], 4);
        g[eax] = g[esi] + offsetof(Record, descriptor);
        g[ecx] = g[eax];
        static constexpr native_frame_stores::Field defaults[]{
            {0x13015b,0,4,0}, {0x13015d,4,4,0}, {0x130160,8,4,0}, {0x130163,12,4,0}, {0x130166,16,4,0}};
        native_frame_stores::publish(f, g[ecx], defaults);
        g[edx] = f.read(0x130169, g[esp] + 20);
        f.store(0x13016d, g[edi] + offsetof(Bitmap, resource) + 4*g[ebp], g[edx]);
        f.store(0x130171, g[edi] + offsetof(Bitmap, address) + 4*g[ebp], g[ebx]);
        if (flags.zf) f.store(0x130177, g[edi] + 84, g[ebx]);
        f.push(0x13017a, g[eax]); f.push(0x13017b, g[ebp]);
        g[eax] = g[edi];
        call(0x13017e, 0x1301e0);
        g[eax] = f.read(0x130183, g[edi] + offsetof(Bitmap, size) + 4*g[ebp]);
        if (flags.logic(g[eax] & 511, 4))
            g[eax] = flags.increment(flags.logic(g[eax] | 511, 4), 4, false);
        g[ecx] = f.read(0x130194, g[edi] + 76);
        g[ebp] = f.read(0x130197, g[edi] + offsetof(Bitmap, offset) + 4*g[ebp]);
        g[edi] = f.read(0x13019b, g[esp] + 28);
        f.push(0x13019f, g[edi]); f.push(0x1301a0, 3);
        f.store(0x1301a2, g[esp] + 32, g[ecx]);
        g[ecx] = g[esi] + offsetof(Record, ready);
        f.push(0x1301a9, g[ecx]); f.push(0x1301aa, 0);
        f.push(0x1301ac, g[ebx]); f.push(0x1301ad, g[eax]);
        g[ecx] = g[ebp];
        call(0x1301b0, 0x1a3b70);
        f.store(0x1301b5, g[esi] + offsetof(Record, request), g[eax]);
        g[eax] = f.read(0x1301b8, 0x4f2d54);
        f.store(0x1301bd, g[esi] + offsetof(Record, priority), g[edi]);
        {
            const Fields saved(s.memory, g[esp], 12);
            g[esi] = f.pop(0x1301c0, saved); g[edi] = f.pop(0x1301c1, saved);
            g[eax] = flags.increment(g[eax], 4, false);
            g[ebp] = f.pop(0x1301c3, saved);
        }
        f.store(0x1301c4, 0x4f2d54, g[eax]);
        s.set(eax, 1, 1);
        return leave(0x1301cb, 12, ebx);
    }

    bool remapped(Word format) {
        return !flags.minus(format, 10, 2) || !flags.minus(format, 11, 2);
    }
    void linear() {
        flags.logic(g[ecx] & 32, 1);
        s.set(edx, f.read(0x130205, g[esi] + offsetof(Bitmap, format), 2), 2);
        g[eax] = signed_word(g[edx]);
        g[eax] = f.read(0x13020c, 0x45c4e8 + g[eax]*4);
        if (!flags.zf && remapped(g[edx])) g[eax] = 54;
        g[eax] = flags.logic(flags.shift(g[eax], 8, 4) | 0x10029, 4);
        g[ecx] = flags.logic(0, 4);
        f.store(0x130230, g[edi] + 12, g[eax]);
        call(0x130233, 0x139080);
        g[ecx] = signed_word(f.read(0x130238, g[esi] + offsetof(Bitmap, height), 2));
        g[eax] = flags.increment(g[eax], 4, true);
        g[edx] = flags.logic(g[eax] & 0x80000000u ? 63 : 0, 4);
        g[eax] = flags.plus(g[eax], g[edx], 4);
        g[edx] = signed_word(f.read(0x130243, g[esi] + offsetof(Bitmap, width), 2));
        g[eax] = flags.shift(flags.right(g[eax], 6, 4, true), 12, 4);
        g[ecx] = flags.increment(g[ecx], 4, true);
        g[eax] = flags.shift(flags.logic(g[eax] | g[ecx], 4), 12, 4);
        g[edx] = flags.increment(g[edx], 4, true);
        g[eax] = flags.logic(g[eax] | g[edx], 4);
        f.store(0x130256, g[edi] + 16, g[eax]);
    }
    // The descriptor stores floor(log2(dimension)). The original loop
    // leaves each nonzero operand at one with a successful CMP 1.
    void exponent(Word &dimension, Word &power) {
        power = flags.logic(0, 4);
        if (!flags.logic(dimension, 4)) return;
        power = std::bit_width(dimension) - 1;
        dimension = 1;
        flags.minus(dimension, 1, 4);
    }

    void swizzled() {
        auto &x = s.xmm;
        x[0] = _mm_setzero_ps();
        g[eax] = f.read(0x130261, g[esp] + 32);
        g[edi] = signed_word(f.read(0x130265, g[esi] + offsetof(Bitmap, width), 2));
        f.push(0x130269, g[ebx]);
        f.write_scalar(0x13026a, g[esp] + 20, x[0]);
        x[0] = f.scalar(0x130270, 0x46a0d0);
        f.push(0x130278, g[ebp]);
        g[ebp] = signed_word(f.read(0x130279, g[esi] + offsetof(Bitmap, height), 2));
        f.write_scalar(0x13027d, g[esp] + 28, x[0]);
        x[0] = f.scalar(0x130283, 0x46a11c);
        f.write_scalar(0x13028b, g[esp] + 32, x[0]);
        g[eax] = Word(_mm_cvttss_si32(f.scalar(0x130291, g[esp] + 24 + g[eax]*4)));
        g[ebx] = signed_word(g[eax]);
        s.set(ecx, g[ebx], 1);
        const auto depth = std::uint8_t(f.read(0x13029c, g[esi] + offsetof(Bitmap, depth), 1));
        g[ebx] = Word(std::int32_t(std::bit_cast<std::int8_t>(depth)));
        g[ebp] = flags.right(g[ebp], g[ecx] & 255, 4, true);
        g[edx] = flags.logic(0, 4);
        s.set(edx, f.read(0x1302a4, g[esi] + 20, 2), 2);
        g[edi] = flags.right(g[edi], g[ecx] & 255, 4, true);
        s.set(ecx, g[eax], 1);
        g[ebx] = flags.right(g[ebx], g[ecx] & 255, 4, true);
        s.set(edx, flags.minus(g[edx], g[eax], 2), 2);
        g[ecx] = flags.logic(0, 4);
        s.set(ecx, f.read(0x1302b3, g[esi] + offsetof(Bitmap, format), 2), 2);
        g[eax] = g[ebx];
        f.push(0x1302b9, g[edx]); f.push(0x1302ba, 0);
        f.push(0x1302bc, g[ecx]); f.push(0x1302bd, g[ebp]);
        g[ecx] = g[edi];
        call(0x1302c0, 0x359d0);
        g[eax] = signed_word(g[eax]);
        f.store(0x1302c8, g[esp] + 20, g[eax]);
        s.set(eax, f.read(0x1302cc, g[esi] + offsetof(Bitmap, format), 2), 2);
        g[ecx] = signed_word(g[eax]);
        g[edx] = f.read(0x1302d3, 0x45c488 + g[ecx]*4);
        flags.logic(f.read(0x1302da, g[esi] + offsetof(Bitmap, flags), 1) & 32, 1);
        f.store(0x1302de, g[esp] + 16, g[edx]);
        if (!flags.zf && remapped(g[eax])) f.store(0x1302f0, g[esp] + 16, 51);
        exponent(g[edi], g[edx]);
        exponent(g[ebp], g[edi]);
        exponent(g[ebx], g[ecx]);
        s.set(eax, f.read(0x130338, g[esi] + offsetof(Bitmap, type), 2), 2);
        g[ecx] = flags.shift(signed_word(g[ecx]), 4, 4);
        g[edx] = signed_word(g[edx]);
        g[edi] = signed_word(g[edi]);
        g[ecx] = flags.logic(g[ecx] | g[edi], 4);
        g[edi] = f.read(0x13034a, g[esp] + 16);
        g[ecx] = flags.shift(g[ecx], 4, 4);
        g[ecx] = flags.logic(g[ecx] | g[edx], 4);
        g[ecx] = flags.shift(g[ecx], 12, 4);
        g[ecx] = flags.logic(g[ecx] | g[edi], 4);
        g[ecx] = flags.shift(g[ecx], 4, 4);
        s.set(edx, g[eax], 2);
        s.set(edx, flags.increment(g[edx], 2, true), 2);
        s.set(edx, flags.minus(0, g[edx], 2), 2);
        {
            const Fields saved(s.memory, g[esp], 8);
            g[ebp] = f.pop(0x130363, saved); g[ebx] = f.pop(0x130364, saved);
        }
        g[edx] = flags.borrow(g[edx], g[edx], 4);
        g[edx] = flags.plus(g[edx], 3, 4);
        g[ecx] = flags.shift(flags.logic(g[ecx] | g[edx], 4), 4, 4);
        g[edx] = flags.logic(0, 4);
        flags.minus(g[eax], 2, 2);
        g[eax] = f.read(0x130375, g[esp] + 12);
        s.set(edx, !flags.zf, 1);
        g[edx] = flags.logic(flags.increment(g[edx], 4, true) & 4, 4);
        g[ecx] = flags.logic(g[ecx] | g[edx], 4);
        g[eax] = flags.shift(flags.increment(g[eax], 4, false), 16, 4);
        g[ecx] = flags.logic(g[ecx] | g[eax], 4);
        g[eax] = f.read(0x130388, g[esp] + 36);
        g[ecx] = flags.logic(g[ecx] | 9, 4);
        f.store(0x13038f, g[eax] + 12, g[ecx]);
        f.store(0x130392, g[eax] + 16, 0);
        g[edi] = g[eax];
    }
    Word descriptor() {
        g[esp] = flags.minus(g[esp], 20, 4);
        f.push(0x1301e3, g[esi]);
        g[esi] = g[eax];
        g[eax] = flags.logic(0, 4);
        f.push(0x1301e8, g[edi]);
        g[edi] = f.read(0x1301e9, g[esp] + 36);
        static constexpr native_frame_stores::Field defaults[]{
            {0x1301ed,4,4,0}, {0x1301f0,8,4,0}, {0x1301f3,0,4,0x40001}};
        native_frame_stores::publish(f, g[edi], defaults);
        s.set(ecx, f.read(0x1301f9, g[esi] + offsetof(Bitmap, flags), 2), 2);
        if (flags.logic(g[ecx] & 16, 1)) linear();
        else swizzled();
        g[ecx] = f.read(0x13039b, g[esp] + 32);
        g[esi] = f.read(0x13039f, g[esi] + offsetof(Bitmap, address) + 4*g[ecx]);
        g[esi] = flags.logic(g[esi] & 0x0fffffff, 4);
        f.store(0x1303a9, g[edi] + 4, g[esi]);
        const Fields stack(s.memory, g[esp], 32);
        g[edi] = f.pop(0x1303ac, stack); g[esi] = f.pop(0x1303ad, stack);
        return f.finish(0x1303b1, 20, 8, stack);
    }
    Word run() {
        if constexpr (Entry == 0x1300b0) return allocate();
        else { static_assert(Entry == 0x1301e0); return descriptor(); }
    }
};
} // namespace halo2::native_update_common::actions
