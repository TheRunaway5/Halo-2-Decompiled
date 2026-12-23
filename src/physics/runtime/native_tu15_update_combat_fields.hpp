#pragma once
#include "physics/runtime/native_tu15_update_service.hpp"

namespace halo2::native_update_common::actions {

// The two selected equipment slots are signed bytes. A missing first
// slot does not suppress the second read. A present first item only
// suppresses the second item's state lookup, never its handle lookup.
template<Word Entry, class State, class Route>
struct CombatFields : Service<Entry, State, Route> {
    using Base = Service<Entry, State, Route>;
    using Base::f; using Base::s; using Base::g; using Base::flags; using Base::leave;
    struct Selection {
        std::byte object[0x212];
        std::int8_t indices[2];
        std::byte rest[4];
        Word handles[4];
    };
    static constexpr Word selected = offsetof(Selection, indices), equipped = offsetof(Selection, handles);
    static_assert(selected == 0x212 && equipped == 0x218);
    static constexpr Word item_state = 0x20c;
    static constexpr Word table_offset = equipped - selected;
    static constexpr Word window_size = sizeof(Selection) - selected;
    static constexpr Word objects = moves::object::globals::object_headers;
    static constexpr Word data = 0x44, payload = 8;
    static constexpr Word channels = 0x4f7220, handles = 0x4d4fb8;

    bool lookup(const Fields& fields, unsigned slot) {
        const Word index = f.template field<1>(slot ? 0xce5fa : 0xce5b7, fields, slot);
        const Word ordinal = Word(std::int8_t(index));
        s.set(ecx, ordinal, 2);
        if (!slot) s.set(eax, flags.logic(0, 1), 1);
        flags.minus(g[ecx], none, 2);
        if (flags.zf) return false;
        g[ecx] = ordinal;
        g[ecx] = f.field(slot ? 0xce60b : 0xce5ca, fields, table_offset + 4 * ordinal);
        flags.minus(g[ecx], none, 4);
        return !flags.zf;
    }

    bool active(Word pc) {
        const auto state = f.read(pc, g[eax] + item_state, 1);
        s.set(eax, state, 1);
        flags.minus(state, 1, 1);
        if (!flags.zf) flags.minus(state, 2, 1);
        if (flags.zf) s.set(eax, 1, 1);
        else s.set(eax, flags.logic(0, 1), 1);
        return state == 1 || state == 2;
    }

    Word equipment() {
        g[ecx] = flags.logic(g[ecx] & 0xffff, 4);
        f.push(0xce5a6, g[esi]);
        g[esi] = f.read(0xce5a7, objects);
        const Fields table(s.memory, g[esi] + data, 4);
        g[edx] = f.field(0xce5ad, table, 0);
        g[ecx] *= 3;
        g[edx] = f.read(0xce5b3, g[edx] + 4*g[ecx] + payload);
        const Fields fields(s.memory, g[edx] + selected, window_size);
        if (lookup(fields, 0)) {
            g[ecx] = flags.logic(g[ecx] & 0xffff, 4);
            g[eax] = 3*g[ecx];
            g[ecx] = f.field(0xce5df, table, 0);
            g[eax] = f.read(0xce5e2, g[ecx] + 4*g[eax] + payload);
            active(0xce5e6);
        }
        if (lookup(fields, 1) && !flags.logic(g[eax], 1)) {
            g[eax] = f.field(0xce61b, table, 0);
            g[ecx] = flags.logic(g[ecx] & 0xffff, 4);
            g[edx] = 3*g[ecx];
            g[eax] = f.read(0xce627, g[eax] + 4*g[edx] + payload);
            if (!active(0xce62b)) return leave(0xce63b, 0, esi);
        }
        return leave(0xce63f, 0, esi);
    }

    Word channel_flag() {
        const Fields args(s.memory, g[esp], 8);
        g[eax] = f.field(0x43840, args, 4);
        g[edx] = f.read(0x43844, channels);
        g[eax] = flags.logic(g[eax] & 0xffff, 4);
        g[ecx] = f.read(0x4384f, handles + 4*g[eax]);
        g[eax] = f.read(0x43856, g[edx] + data);
        g[ecx] = flags.shift(flags.logic(g[ecx] & 0xffff, 4), 6, 4);
        const auto bits = f.read(0x43862, g[eax] + g[ecx] + 2, 1);
        s.set(eax, bits, 2);
        const bool set = flags.logic(bits & 3, 1) != 0;
        g[eax] = set ? 1 : flags.logic(0, 4);
        f.pop(set ? 0x43876 : 0x4386e, args);
        g[esp] += 4;
        return 0;
    }

    Word run() {
        if constexpr (Entry == 0xce5a0) return equipment();
        if constexpr (Entry == 0x43840) return channel_flag();
    }
};
} // namespace halo2::native_update_common::actions
