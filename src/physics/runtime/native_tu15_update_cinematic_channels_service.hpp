#pragma once
#include "campaign/native_tu15_unit_cinematic_reset_systems.hpp"
#include "halo2/source_unit_speech_channel_symbols_tu15.hpp"
#include "physics/runtime/native_tu15_frame_stores.hpp"
#include "physics/runtime/native_tu15_update_service.hpp"

namespace halo2::native_update_common::actions {

template<Word Entry, class State, class Route>
struct CinematicChannelsService : Service<Entry, State, Route> {
    using Base = Service<Entry, State, Route>;
    using Base::f; using Base::s; using Base::g; using Base::flags; using Base::call;
    using Base::leave; using Base::pop;
    using Unit = native_unit_cinematic_reset::ObjectUnitLayout;
    using Field = native_frame_stores::Field;
    static constexpr Word animation = offsetof(Unit, animation_offset);
    static constexpr Word cinematic = offsetof(Unit, cinematic_offset);

    void indices(Word pc, Word offset, Word count) {
        g[edx] = g[eax] + offset; g[esi] = count;
        do {
            f.store(pc, g[edx], g[ecx], 2);
            f.store(pc + 3, g[edx] + 2, g[ecx], 2);
            g[edx] = flags.plus(g[edx], 4, 4);
            g[esi] = flags.increment(g[esi], 4, true);
        } while (!flags.zf);
    }
    Word substate() {
        f.push(0x111720, g[esi]);
        f.object_table(0x111721);
        s.xmm[0] = _mm_setzero_ps();
        s.xmm[1] = f.scalar(0x11172d, 0x46a0d0);
        g[eax] = this->object_offset(g[eax]);
        g[ecx] = f.body(0x11173d, g[edx], g[eax]);
        g[eax] = signed_word(f.read(0x111741, g[ecx] + cinematic, 2));
        g[eax] = flags.plus(g[eax], g[ecx], 4);
        g[ecx] = flags.logic(none, 4);
        const Word scale = fp::u(_mm_cvtss_f32(s.xmm[1]));
        const Field initial[]{
            {0x11174d,152,4,none}, {0x111753,148,4,none}, {0x111759,156,4,none},
            {0x11175f,160,2,none}, {0x111766,162,2,none}, {0x11176d,184,4,0},
            {0x111775,180,4,scale}, {0x11177d,164,4,none}, {0x111783,168,1,none},
            {0x111789,169,1,none}, {0x11178f,170,2,none}};
        native_frame_stores::publish(f, g[eax], initial);
        g[edx] = flags.logic(0, 4);
        static constexpr Field cleared[]{{0x111798,172,1,0}, {0x11179e,173,1,0},
            {0x1117a4,174,2,0}, {0x1117ab,176,2,0}, {0x1117b2,178,2,0}};
        native_frame_stores::publish(f, g[eax], cleared);
        for (Word i = 0; i < 2; ++i) {
            const Word pc = 0x1117b9 + i*94;
            const Field channel[]{
                {pc,0,4,none}, {pc+6,4,2,none}, {pc+13,6,2,none},
                {pc+20,16,1,0}, {pc+26,17,1,0}, {pc+32,18,2,0}, {pc+39,20,2,0}, {pc+46,22,2,0},
                {pc+53,28,4,0}, {pc+61,24,4,scale}, {pc+69,8,4,none},
                {pc+75,12,1,none}, {pc+81,13,1,none}, {pc+87,14,2,none}};
            native_frame_stores::publish(f, g[eax] + 188 + i*32, channel);
        }
        f.store(0x111875, g[eax] + 3, g[edx], 1);
        indices(0x111883, 252, 7);
        indices(0x1118a0, 280, 3);
        f.store(0x1118ad, g[eax], flags.logic(f.read(0x1118ad, g[eax], 1) & 0xfd, 1), 1);
        return leave(0x1118b0, 0, esi);
    }
    Word dialogue() {
        f.object_table(0x115f50);
        g[eax] = this->object_offset(g[eax]);
        g[ecx] = f.body(0x115f61, g[edx], g[eax]);
        g[eax] = signed_word(f.read(0x115f65, g[ecx] + cinematic, 2));
        g[eax] = flags.plus(g[eax], g[ecx], 4);
        s.set(ecx, flags.logic(0, 1), 1);
        static constexpr Field reset[]{
            {0x115f70,1,1,0}, {0x115f76,0,1,0}, {0x115f7c,3,1,0},
            {0x115f82,5,1,0}, {0x115f88,4,1,0}, {0x115f8e,7,1,0},
            {0x115f94,9,1,0}, {0x115f9a,8,1,0}, {0x115fa0,11,1,0},
            {0x115fa6,13,1,0}, {0x115fac,12,1,0}, {0x115fb2,15,1,0},
            {0x115fb8,17,1,0}, {0x115fbe,16,1,0}, {0x115fc4,19,1,0}};
        native_frame_stores::publish(f, g[eax] + 128, reset);
        s.set(ecx, 1, 1);
        static constexpr Field modes[]{{0x115fcc,2,1,1}, {0x115fd2,6,1,1},
            {0x115fd8,10,1,2}, {0x115fdf,14,1,1}, {0x115fe5,18,1,1}};
        native_frame_stores::publish(f, g[eax] + 128, modes);
        return leave(0x115feb, 0);
    }
    Word emotions() {
        f.push(0x111000, g[ecx]);
        f.object_table(0x111001);
        g[eax] = this->object_offset(g[eax]);
        g[eax] = f.body(0x111012, g[edx], g[eax]);
        {
            const Fields object(s.memory, g[eax] + animation, cinematic - animation + 2);
            g[ecx] = signed_word(f.template field<2>(0x111016, object, cinematic - animation));
            g[edx] = signed_word(f.template field<2>(0x11101d, object, 0));
        }
        g[ecx] = flags.plus(g[ecx], g[eax], 4);
        g[edx] = flags.plus(g[edx], g[eax], 4);
        g[eax] = flags.logic(0, 4);
        f.push(0x11102a, g[esi]); f.push(0x11102b, g[edi]);
        g[esi] = g[ecx] + 92; g[edi] = g[esi];
        static constexpr Field reset[]{{0x111031,0,4,0}, {0x111033,4,4,0}, {0x111036,8,4,0},
            {0x111039,12,4,0}, {0x11103c,16,4,0}, {0x11103f,20,4,0}, {0x111042,24,4,0}, {0x111045,28,4,0}};
        native_frame_stores::publish(f, g[edi], reset);
        g[eax] = f.read(0x111048, 0x4f0414);
        f.store(0x11104d, g[ecx] + 108, none, 2);
        g[edx] = flags.logic(f.read(0x111053, g[edx] + 104) & 0xffff, 4);
        f.push(0x11105c, 0x800004d);
        g[ecx] = g[esp] + 12;
        g[edx] = flags.shift(g[edx], 4, 4);
        g[edx] = this->tag(0x111068, g[eax], g[edx]);
        f.push(0x11106c, g[ecx]);
        call(0x11106d, 0x1e5360);
        g[ecx] = f.read(0x111072, g[esp] + 8);
        g[edi] = pop(0x111076);
        f.store(0x111077, g[esi], g[ecx]);
        return leave(0x111079, 0, esi, ecx);
    }
    void symbol(Word pc, Word raw) {
        f.position(pc);
        f.push(pc, source_unit_speech_channel_symbol_tu15(s.memory, pc, raw));
    }
    Word speech() {
        f.push(0x1102a0, g[ecx]);
        f.object_table(0x1102a1);
        f.push(0x1102aa, g[ebx]);
        g[eax] = flags.logic(g[eax] & 0xffff, 4);
        f.push(0x1102b0, g[ebp]);
        g[eax] *= 3;
        g[eax] = f.body(0x1102b4, g[edx], g[eax]);
        g[ebx] = signed_word(f.read(0x1102b8, g[eax] + animation, 2));
        g[edx] = f.read(0x1102bf, 0x4f0414);
        f.push(0x1102c5, g[esi]);
        g[esi] = signed_word(f.read(0x1102c6, g[eax] + cinematic, 2));
        g[esi] = flags.plus(g[esi], g[eax], 4);
        f.push(0x1102cf, g[edi]);
        g[ebx] = flags.plus(g[ebx], g[eax], 4);
        g[ebp] = g[esi] + 48;
        g[eax] = flags.logic(0, 4);
        g[ecx] = 11; g[edi] = g[ebp];
        while (g[ecx]) {
            f.store(0x1102de, g[edi], g[eax]);
            g[edi] += (s.other_flags & 1024u) ? -4u : 4u;
            --g[ecx];
        }
        g[ecx] = flags.logic(f.read(0x1102e0, g[ebx] + 104) & 0xffff, 4);
        symbol(0x1102e9, 0x08000145);
        g[eax] = g[esp] + 20;
        g[ecx] = flags.shift(g[ecx], 4, 4);
        g[edx] = this->tag(0x1102f5, g[edx], g[ecx]);
        f.push(0x1102f9, g[eax]);
        call(0x1102fa, 0x1e5360);
        g[eax] = f.read(0x1102ff, g[esp] + 16);
        f.store(0x110303, g[esi] + 52, g[eax]);
        g[edx] = f.read(0x110306, g[ebx] + 104);
        g[eax] = f.read(0x110309, 0x4f0414);
        g[edx] = flags.logic(g[edx] & 0xffff, 4);
        symbol(0x110314, 0x0c00024d);
        g[ecx] = g[esp] + 20;
        g[edx] = flags.shift(g[edx], 4, 4);
        g[edx] = this->tag(0x110320, g[eax], g[edx]);
        f.push(0x110324, g[ecx]);
        call(0x110325, 0x1e5360);
        s.xmm[0] = _mm_setzero_ps();
        g[ecx] = f.read(0x11032d, g[esp] + 16);
        g[edi] = pop(0x110331);
        f.write_scalar(0x110332, g[esi] + 64, s.xmm[0]);
        f.store(0x110337, g[esi] + 56, none);
        g[esi] = pop(0x11033e);
        f.store(0x11033f, g[ebp], g[ecx]);
        return leave(0x110342, 0, ebp, ebx, ecx);
    }

    Word location() {
        flags.minus(g[ecx], none, 4);
        f.store(0x11e5c3, g[eax], g[ecx]);
        if (!flags.zf) {
            g[edx] = f.read(0x11e5c7, 0x4ecc18);
            g[edx] = f.read(0x11e5cd, g[edx] + 48);
            g[ecx] = signed_word(f.read(0x11e5d0, g[edx] + g[ecx]*8, 2));
            f.store(0x11e5d4, g[eax] + 4, g[ecx], 2);
            s.set(ecx, f.read(0x11e5d8, 0x474c24, 2), 2);
            f.store(0x11e5df, g[eax] + 6, g[ecx], 2);
            return leave(0x11e5e3, 0);
        }
        s.set(edx, f.read(0x11e5e4, 0x474c24, 2), 2);
        g[ecx] = flags.logic(none, 4);
        f.store(0x11e5ee, g[eax] + 4, g[ecx], 2);
        f.store(0x11e5f2, g[eax] + 6, g[edx], 2);
        return leave(0x11e5f6, 0);
    }
    Word selected() {
        f.object_table(0x1136a0);
        g[eax] = this->object_offset(g[eax]);
        g[ecx] = f.body(0x1136b1, g[edx], g[eax]);
        g[edx] = signed_word(f.read(0x1136b5, g[ecx] + cinematic, 2));
        g[ecx] = f.read(0x1136bc, g[edx] + g[ecx] + 164);
        s.set(eax, flags.logic(0, 1), 1);
        flags.minus(g[ecx], 0x0a000066, 4);
        if (!flags.zf && flags.sf == flags.of) {
            if (flags.minus(g[ecx], 0x0f00067f, 4)) return leave(0x1136ea, 0);
        } else if (!flags.zf) {
            flags.minus(g[ecx], 0x09000008, 4);
            if (flags.sf != flags.of) return leave(0x1136ea, 0);
            flags.minus(g[ecx], 0x09000009, 4);
            if (!flags.zf && flags.sf == flags.of) return leave(0x1136df, 0);
        }
        s.set(eax, 1, 1);
        return leave(0x1136ea, 0);
    }
    Word run() {
        if constexpr (Entry == 0x111720) return substate();
        else if constexpr (Entry == 0x1102a0) return speech();
        else if constexpr (Entry == 0x111000) return emotions();
        else if constexpr (Entry == 0x115f50) return dialogue();
        else if constexpr (Entry == 0x11e5c0) return location();
        else { static_assert(Entry == 0x1136a0); return selected(); }
    }
};
} // namespace halo2::native_update_common::actions
