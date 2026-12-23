#pragma once
#include "physics/runtime/native_tu15_frame_stores.hpp"
#include "physics/runtime/native_tu15_update_service.hpp"

namespace halo2::native_update_common::actions {
// Three 32-byte animation channels share the same defaults. Construction
// and rebinding use different publication orders, including repeated writes
// before the graph reference and child-call arguments are installed.
template<Word Entry, class State, class Route>
struct ChannelSetup : Service<Entry, State, Route> {
    using Base = Service<Entry, State, Route>;
    using Base::f; using Base::s; using Base::g; using Base::flags; using Base::route;
    using Base::call; using Base::pop; using Base::leave; using Base::tag; using Base::tag_offset;
    using Field = native_frame_stores::Field;

    void write(Word base, std::initializer_list<Field> fields) {
        native_frame_stores::publish(f, base, fields);
    }
    Word default_weight(Word pc) {
        s.xmm[0] = _mm_setzero_ps();
        const auto weight = f.read(pc, 0x46a0d0);
        s.xmm[1] = _mm_set_ss(std::bit_cast<float>(weight));
        return weight;
    }
    void construct(Word pc, Word base) {
        write(base, {{pc, 4, 2, none}, {pc+4, 6, 2, none}, {pc+8, 0, 4, none},
            {pc+10, 4, 2, none}, {pc+14, 6, 2, none}});
    }
    void clear_controls(Word pc, Word base) {
        write(base, {{pc, 16, 1, 0}, {pc+3, 17, 1, 0}, {pc+6, 18, 2, 0},
            {pc+10, 20, 2, 0}, {pc+14, 22, 2, 0}});
    }
    void clear_keys(Word pc, Word base, Word weight) {
        write(base, {{pc, 28, 4, 0}, {pc+5, 24, 4, weight}, {pc+10, 8, 4, none},
            {pc+13, 14, 2, none}, {pc+17, 12, 1, none}, {pc+20, 13, 1, none}});
    }

    Word initialize() {
        const auto weight = default_weight(0x1d3183);
        g[edx] = flags.logic(none, 4);
        construct(0x1d318e, g[eax]);
        clear_keys(0x1d31a0, g[eax], weight);
        g[ecx] = g[eax] + 32;
        f.push(0x1d31ba, g[ebx]);
        g[ebx] = flags.logic(0, 4);
        clear_controls(0x1d31bd, g[eax]);
        construct(0x1d31cf, g[ecx]);
        clear_controls(0x1d31e1, g[ecx]);
        g[ecx] = flags.plus(g[ecx], 32, 4);
        clear_keys(0x1d31f6, g[ecx] - 32, weight);
        construct(0x1d320d, g[ecx]);
        clear_controls(0x1d321f, g[ecx]);
        clear_keys(0x1d3231, g[ecx], weight);
        write(g[eax] + 96, {{0x1d3248, 0, 1, 0}, {0x1d324b, 1, 1, 0},
            {0x1d324e, 2, 1, 0}, {0x1d3251, 3, 1, 0}, {0x1d3254, 4, 1, 0},
            {0x1d3257, 5, 1, 0}, {0x1d325a, 6, 1, 0}, {0x1d325d, 7, 1, 0}});
        g[ebx] = pop(0x1d3260);
        f.position(0x1d3261);
        f.enter(0x1d3270, [&](State &v) { route(v, 0x1d3270, 0x1d3261); });
        return 0;
    }

    bool compatible() {
        if (!flags.minus(g[edx], g[ecx], 4)) return true;
        if (!flags.minus(g[edi], g[ecx], 4)) return false;
        g[eax] = f.read(0x1d3394, moves::animation::globals::tag_instances);
        f.push(0x1d3399, g[ebp]);
        g[ebp] = tag_offset(g[edi]);
        g[ebp] = tag(0x1d33a5, g[eax], g[ebp]);
        g[ebp] = signed_word(f.read(0x1d33a9, g[ebp] + 12, 2));
        g[edx] = tag_offset(g[edx]);
        g[eax] = tag(0x1d33b6, g[eax], g[edx]);
        flags.minus(g[ebp], f.read(0x1d33ba, g[eax] + 0x78), 4);
        s.set(eax, flags.zf, 1);
        flags.minus(g[eax], g[ebx], 1);
        g[ebp] = pop(0x1d33c2);
        if (!flags.zf) return true;
        s.set(eax, flags.logic(0, 1), 1);
        return false;
    }

    void reset_id(Word pc, Word at, bool first = false) {
        const Word next = pc + (first ? 2 : 3);
        write(at, {{pc, 0, 4, none}, {next, 4, 2, none}, {next+4, 6, 2, none}});
    }

    void reset_name(Word pc, Word at) {
        write(at, {{pc, 8, 4, none}, {pc+3, 12, 1, none}, {pc+6, 13, 1, none}, {pc+9, 14, 2, none}});
    }

    void reset_weight(Word pc, Word at, Word weight) {
        write(at, {{pc, 28, 4, 0}, {pc+5, 16, 1, 0}, {pc+8, 17, 1, 0}, {pc+11, 18, 2, 0},
            {pc+15, 24, 4, weight}, {pc+20, 20, 2, 0}, {pc+24, 22, 2, 0}});
    }

    Word bind() {
        f.push(0x1d3380, g[ebx]);
        g[ecx] = flags.logic(none, 4);
        g[ebx] = flags.logic(0, 4);
        s.set(eax, flags.logic(0, 1), 1);
        if (!compatible()) return leave(0x1d34dc, 4, ebx);
        f.reached(0);
        const bool enabled = flags.minus(f.read(0x1d33c9, g[esp] + 8, 1), g[ebx], 1);
        const Word pc = enabled ? 0x1d33cf : 0x1d33d5;
        const Word mode = f.read(pc, g[esi] + 0x6c, 1);
        f.store(pc, g[esi] + 0x6c, flags.logic(enabled ? mode | 2 : mode & 0xfd, 1), 1);
        write(g[esi], {{0x1d33d9, 0x70, 4, none}, {0x1d33dc, 0x7c, 4, none},
            {0x1d33df, 0x74, 4, none}, {0x1d33e2, 0x78, 4, none}, {0x1d33e5, 0x68, 4, g[edi]}});
        const auto weight = default_weight(0x1d33eb);
        reset_id(0x1d33f3, g[esi], true);
        reset_name(0x1d33fd, g[esi]);
        f.push(0x1d340a, 0x3f);
        reset_weight(0x1d340c, g[esi], weight);
        reset_id(0x1d3428, g[esi] + 32);
        f.push(0x1d3433, 0x317);
        reset_name(0x1d3438, g[esi] + 32);
        reset_weight(0x1d3445, g[esi] + 32, weight);
        reset_id(0x1d3461, g[esi] + 64);
        constexpr Word default_key = 0x07000001;
        f.push(0x1d346c, default_key);
        f.push(0x1d3471, default_key);
        reset_name(0x1d3476, g[esi] + 64);
        f.push(0x1d3483, default_key);
        g[eax] = default_key;
        g[ecx] = g[esi];
        reset_weight(0x1d348f, g[esi] + 64, weight);
        call(0x1d34ab, 0x1d5320);
        s.xmm[0] = _mm_setzero_ps();
        write(g[esi], {{0x1d34b3, 0x65, 1, g[ebx]}, {0x1d34b6, 0x64, 1, g[ebx]},
            {0x1d34b9, 0x67, 1, g[ebx]}});
        s.set(eax, 1, 1);
        write(g[esi], {{0x1d34be, 0x66, 1, 1}, {0x1d34c1, 0x61, 1, g[ebx]},
            {0x1d34c4, 0x60, 1, g[ebx]}, {0x1d34c7, 0x63, 1, g[ebx]},
            {0x1d34ca, 0x6e, 2, g[ebx]}, {0x1d34ce, 0x80, 4, 0}});
        return leave(0x1d34d6, 4, ebx);
    }

    Word run() {
        if constexpr (Entry == 0x1d3180) return initialize();
        if constexpr (Entry == 0x1d3380) return bind();
    }
};
} // namespace halo2::native_update_common::actions
