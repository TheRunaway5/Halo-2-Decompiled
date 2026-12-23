#pragma once
#include "physics/runtime/native_tu15_update_service.hpp"

namespace halo2::native_update_common::actions {
// Resolve the two slot arrays and the owning unit at each live child boundary.
template<Word Entry, class State, class Route>
struct CommandItem : Service<Entry, State, Route> {
    using Base = Service<Entry, State, Route>;
    using Base::f; using Base::s; using Base::g; using Base::flags; using Base::call;
    using Base::pop; using Base::leave; using Base::tag; using Base::tag_offset; using Base::object_offset;
    static constexpr Word tags = moves::animation::globals::tag_instances;
    static constexpr Word trigger_count = 0x2c8, chamber_count = 0x2c0, parent_player = 0x13c;
    struct Chamber {
        std::int16_t mode;
        std::byte data[10];
        std::int16_t current, capacity;
    };
    static_assert(sizeof(Chamber) == 16 && offsetof(Chamber, current) == 12);
    static Word widen(Word value) {
        return Word(std::int32_t(std::bit_cast<std::int8_t>(std::uint8_t(value))));
    }

    bool below_half() {
        g[eax] = flags.shift(g[eax], 4, 4);
        const Fields slot(s.memory, g[esi] + 0x224 + g[eax], sizeof(Chamber));
        flags.minus(f.template field<2>(0x1066b3, slot, offsetof(Chamber, mode)), 1, 2);
        g[eax] = slot.base;
        if (!flags.zf) return false;
        g[edx] = signed_word(f.template field<2>(0x1066c5, slot, offsetof(Chamber, current)));
        g[eax] = signed_word(f.template field<2>(0x1066c9, slot, offsetof(Chamber, capacity)));
        g[edx] = flags.shift(g[edx], 1, 4);
        flags.minus(g[edx], g[eax], 4);
        return flags.sf != flags.of;
    }

    Word update() {
        f.object_table(0x106670);
        g[ecx] = f.read(0x106679, tags);
        f.push(0x10667f, g[ebx]);
        g[ebx] = g[eax];
        g[eax] = object_offset(g[eax]);
        f.push(0x10668a, g[ebp]);
        f.push(0x10668b, g[esi]);
        g[esi] = f.body(0x10668c, g[edx], g[eax]);
        g[eax] = tag_offset(f.read(0x106690, g[esi]));
        g[ebp] = tag(0x10669a, g[ecx], g[eax]);
        g[eax] = f.read(0x10669e, g[ebp] + chamber_count);
        f.push(0x1066a4, g[edi]);
        f.reached(std::bit_cast<std::int32_t>(g[eax]) > 0);
        g[edi] = 0;
        flags.logic(g[eax], 4);
        if (!flags.zf && flags.sf == flags.of) {
            g[eax] = flags.logic(0, 4);
            do {
                if (below_half()) {
                    f.reached(2);
                    f.push(0x1066d3, g[ebx]);
                    call(0x1066d4, 0x107c60);
                    f.push(0x1066d9, 0);
                    call(0x1066db, 0x10b060);
                    f.push(0x1066e0, g[edi]);
                    f.push(0x1066e1, g[ebx]);
                    g[eax] = 5;
                    call(0x1066e7, 0x10ab50);
                }
                g[ecx] = f.read(0x1066ec, g[ebp] + chamber_count);
                g[eax] = signed_word(++g[edi]);
                flags.minus(g[eax], g[ecx], 4);
            } while (flags.sf != flags.of);
        }
        f.push(0x1066fa, g[ebx]);
        call(0x1066fb, 0x109150);
        return leave(0x106700, 0, edi, esi, ebp, ebx);
    }

    Word reset() {
        f.push(0x109150, g[ebx]);
        f.push(0x109151, g[ebp]);
        g[ebp] = f.read(0x109152, g[esp] + 12);
        f.push(0x109156, g[esi]);
        g[eax] = flags.logic(g[ebp] & 0xffff, 4);
        f.push(0x10915e, g[edi]);
        g[edi] = g[eax] * 3;
        g[eax] = f.read(0x109162, moves::object::globals::object_headers);
        g[ecx] = f.read(0x109167, g[eax] + 0x44);
        g[edi] = flags.shift(g[edi], 2, 4);
        g[edx] = f.read(0x10916d, g[ecx] + g[edi] + 8);
        g[eax] = f.read(0x109171, g[edx]);
        g[ecx] = f.read(0x109173, tags);
        g[eax] = tag_offset(g[eax]);
        g[esi] = tag(0x109181, g[ecx], g[eax]);
        g[eax] = f.read(0x109185, g[esi] + trigger_count);
        f.reached(std::bit_cast<std::int32_t>(g[eax]) > 0);
        g[ebx] = g[ecx] = 0;
        flags.minus(g[eax], 0, 4);
        if (!flags.zf && flags.sf == flags.of) {
            g[eax] = flags.logic(0, 4);
            do {
                g[eax] = g[edx] + 0x20c + 12 * g[eax];
                g[ecx] = flags.increment(g[ecx], 4, false);
                f.store(0x1091a0, g[eax], 0, 1);
                f.store(0x1091a2, g[eax] + 2, 0, 2);
                g[eax] = signed_word(g[ecx]);
                flags.minus(g[eax], f.read(0x1091a9, g[esi] + trigger_count), 4);
            } while (flags.sf != flags.of);
        }
        flags.minus(f.read(0x1091b1, g[esi] + chamber_count), 0, 4);
        if (!flags.zf && flags.sf == flags.of) {
            do {
                f.push(0x1091c0, g[ebx]);
                f.push(0x1091c1, g[ebp]);
                g[eax] = flags.logic(0, 4);
                call(0x1091c4, 0x10ab50);
                g[eax] = f.read(0x1091c9, g[esi] + chamber_count);
                g[ecx] = signed_word(++g[ebx]);
                flags.minus(g[ecx], g[eax], 4);
            } while (flags.sf != flags.of);
        }
        g[edx] = f.read(0x1091d7, moves::object::globals::object_headers);
        g[eax] = f.read(0x1091dd, g[edx] + 0x44);
        g[edi] = f.read(0x1091e0, g[eax] + g[edi] + 8);
        s.xmm[0] = _mm_setzero_ps();
        g[eax] = flags.logic(none, 4);
        f.store(0x1091ea, g[edi] + 0x254, none, 2);
        f.store(0x1091f1, g[edi] + 0x256, none, 2);
        f.store(0x1091f8, g[edi] + 0x250, none);
        g[eax] = g[ebp];
        f.store(0x109200, g[edi] + 0x258, 0);
        call(0x109208, 0xb9390);
        return leave(0x10920d, 4, edi, esi, ebp, ebx);
    }

    Word attachment() {
        f.push(0xf0d50, g[ebx]);
        f.push(0xf0d51, g[ebp]);
        f.push(0xf0d52, g[esi]);
        f.push(0xf0d53, g[edi]);
        g[esi] = g[ecx];
        g[ebx] = g[eax];
        f.push(0xf0d58, 3);
        g[eax] = g[esi];
        call(0xf0d5c, 0xbcdf0);
        if (flags.logic(g[eax], 4) && flags.minus(f.read(0xf0d65, g[eax] + parent_player), none, 4)) {
            // The first lookup can rebind the player, so both calls are observable.
            f.push(0xf0d73, 3);
            g[eax] = g[esi];
            call(0xf0d77, 0xbcdf0);
            g[ecx] = none;
            if (flags.logic(g[eax], 4)) g[ecx] = f.read(0xf0d83, g[eax] + parent_player);
            g[eax] = f.read(0xf0d89, 0x4f54f4);
            g[edx] = f.read(0xf0d8e, g[eax] + 0x44);
            g[ecx] = flags.product(flags.logic(g[ecx] & 0xffff, 4), 0x21c);
            g[ebp] = signed_word(f.read(0xf0d9d, g[edx] + g[ecx] + 0x28, 2));
        } else {
            g[ebp] = flags.logic(none, 4);
        }
        g[eax] = flags.minus(g[ebx], 19, 4);
        if (g[eax]) g[eax] = flags.minus(g[eax], 2, 4);
        if (g[eax]) g[eax] = flags.minus(g[eax], 4, 4);
        g[edi] = g[eax] ? flags.logic(0, 4) : 1;
        f.object_table(0xf0dbc);
        g[esi] = flags.logic(g[esi] & 0xffff, 4);
        g[eax] = g[esi] * 3;
        g[eax] = f.body(0xf0dce, g[edx], g[eax]);
        {
            const Fields slots(s.memory, g[eax] + 0x212, 0x16);
            s.set(ecx, widen(f.template field<1>(0xf0dd2, slots, g[edi])), 2);
            g[edx] = flags.logic(none, 4);
            if (flags.minus(g[ecx], none, 2)) {
                g[ecx] = signed_word(g[ecx]);
                g[edx] = f.field(0xf0de7, slots, 6 + 4 * g[ecx]);
            }
        }
        f.reached(g[edi] + (g[edx] == none ? 2 : 0));
        f.push(0xf0dee, g[edi]);
        f.push(0xf0def, g[edx]);
        f.push(0xf0df0, g[ebp]);
        call(0xf0df1, 0x16b736);
        return leave(0xf0df6, 0, edi, esi, ebp, ebx);
    }

    void publish_event() {
        s.set(eax, widen(f.read(0xb2eec, g[esi] + 0x23c, 1)), 2);
        g[ecx] = f.read(0xb2ef4, 0x4db714);
        f.push(0xb2efa, g[ecx]);
        f.store(0xb2efb, g[esp] + 12, g[eax], 2);
        g[eax] = g[esp] + 12;
        f.push(0xb2f04, g[eax]);
        f.push(0xb2f05, 2);
        g[ecx] = g[esp] + 28;
        f.push(0xb2f0b, g[ecx]);
        f.push(0xb2f0c, 1);
        f.push(0xb2f0e, 14);
        g[eax] = g[edx];
        call(0xb2f12, 0xb8050);
    }

    void event_owner() {
        g[edx] = flags.logic(none, 4);
        flags.minus(g[ecx], 5, 4);
        s.set(ecx, f.read(0xb2ea0, g[esi] + 0xaa, 1), 1);
        g[eax] = flags.shift(1, g[ecx] & 0xff, 4);
        if (!flags.logic(g[eax] & 3, 1)) return;
        g[edx] = f.read(0xb2eb1, g[esi] + parent_player);
        if (flags.minus(g[edx], none, 4)) return;
        g[eax] = f.read(0xb2ebc, g[esi] + 0x24c);
        if (flags.minus(g[eax], g[edx], 4)) {
            g[eax] = flags.logic(g[eax] & 0xffff, 4);
            g[ecx] = g[eax] * 3;
            g[edx] = f.body(0xb2ece, g[edi], g[ecx]);
            g[edx] = f.read(0xb2ed2, g[edx] + parent_player);
        }
    }

    Word event() {
        f.push(0xb2e40, g[ecx]);
        g[eax] = f.read(0xb2e41, 0x4f3218);
        g[ecx] = widen(f.read(0xb2e46, g[eax] + 12, 1));
        flags.minus(g[ecx], 4, 4);
        g[edx] = f.read(0xb2e4d, g[esp] + 8);
        f.reached(g[ecx] == 4 ? 1 : g[ecx] == 5 ? 2 : 0);
        if (flags.sf != flags.of) return leave(0xb2f19, 4, ecx);
        flags.minus(g[ecx], 5, 4);
        if (!flags.zf && flags.sf == flags.of) return leave(0xb2f19, 4, ecx);
        g[eax] = f.read(0xb2e60, moves::object::globals::object_headers);
        f.push(0xb2e65, g[esi]);
        f.push(0xb2e66, g[edi]);
        g[edi] = f.read(0xb2e67, g[eax] + 0x44);
        g[eax] = object_offset(g[edx]);
        g[esi] = f.body(0xb2e74, g[edi], g[eax]);
        s.set(eax, f.read(0xb2e78, g[esi] + 0x23c, 1), 1);
        flags.logic(g[eax], 1);
        if (!flags.sf) {
            flags.minus(g[eax], 2, 1);
            if (flags.sf != flags.of) {
                if (!flags.minus(g[ecx], 4, 4)) {
                    f.push(0xb2eda, g[edx]);
                    g[edx] = 1;
                    call(0xb2ee0, 0xb18b0);
                    g[edx] = flags.logic(none, 4);
                    if (flags.logic(g[eax], 1)) publish_event();
                } else {
                    event_owner();
                    publish_event();
                }
            }
        }
        return leave(0xb2f17, 4, edi, esi, ecx);
    }

    Word run() {
        if constexpr (Entry == 0x106670) return update();
        if constexpr (Entry == 0x109150) return reset();
        if constexpr (Entry == 0xf0d50) return attachment();
        if constexpr (Entry == 0xb2e40) return event();
    }
};
} // namespace halo2::native_update_common::actions
