#pragma once

// TU1.5 E9C80, called by the unit action timer. Keep the temporary
// placement and marker records in their original slots. The children
// may edit them, replace the object or turn on instruction tracing.
#include "physics/runtime/native_tu15_update_common.hpp"

namespace halo2::native_update_common::actions {
using moves::none;
inline Word signed_byte(Word bits) {
    return Word(std::int32_t(std::bit_cast<std::int8_t>(std::uint8_t(bits))));
}

struct PlacementOwner {
    std::uint16_t team;
    std::byte reserved[2];
    Word player;
};
struct Action {
    std::byte reserved[12];
    std::uint8_t stage, override_count;
    std::int8_t elapsed, duration;
    Word item;
    std::int16_t kind;
};
struct ItemDefinition { std::byte data[0x28]; Word object; };
static_assert(offsetof(Action, item) == 0x10 && offsetof(Action, kind) == 0x14);
static_assert(sizeof(PlacementOwner) == 8 && sizeof(ItemDefinition) == 0x2c);
constexpr Word selected = 0x23c, counts = 0x23e, action_offset = 0x346;

template<class State, class Route>
struct Create : Calls<0xe9c80, State, Route> {
    using Base = Calls<0xe9c80, State, Route>;
    using Base::f; using Base::s; using Base::g; using Base::flags; using Base::call;
    static constexpr Word locals = 0x14c;
    static constexpr Word allowed = 0x13, saved_action = 0x14, saved_slot = 0x18;

    bool consume() {
        g[ecx] = f.read(0xe9cca, 0x4ecc1c);
        {
            const Fields definitions(s.memory, g[ecx] + 0x100, 8);
            g[edx] = flags.logic(f.field(0xe9cd0, definitions, 0), 4);
            if (g[edx]) {
                g[edx] = f.field(0xe9cda, definitions, 4);
                g[esi] = flags.product(signed_byte(g[eax]), sizeof(ItemDefinition));
                g[esi] = flags.plus(g[esi], g[edx], 4);
            } else g[esi] = flags.logic(0, 4);
        }
        flags.minus(f.read(0xe9cec, g[edi] + 0x12c), none, 4);
        f.store(0xe9cf3, g[esp] + allowed, 1, 1);
        if (flags.zf) {
            s.set(ecx, f.read(0xe9cfa, g[ebx] + offsetof(Action, override_count), 1), 1);
            if (!flags.logic(g[ecx], 1)) {
                g[eax] = signed_byte(g[eax]);
                s.set(ecx, f.read(0xe9d04, g[edi] + counts + g[eax], 1), 1);
                flags.logic(g[ecx], 1);
                if (flags.zf || flags.sf != flags.of) f.store(0xe9d2d, g[esp] + allowed, 0, 1);
                else {
                    g[ecx] = signed_byte(f.read(0xe9d0f, g[edi] + selected, 1));
                    g[eax] = g[edi] + counts + g[ecx];
                    const auto remaining = flags.increment(f.read(0xe9d1d, g[eax], 1), 1, true);
                    f.store(0xe9d1d, g[eax], remaining, 1);
                    f.push(0xe9d1f, 0x400000);
                    g[eax] = g[ebp];
                    call(0xe9d26, 0xb1c30);
                }
            }
        }
        if (!flags.logic(g[esi], 4)) return false;
        s.set(eax, f.read(0xe9d3a, g[esp] + allowed, 1), 1);
        return flags.logic(g[eax], 1) != 0;
    }

    void prepare_placement() {
        f.push(0xe9d46, 1);
        f.push(0xe9d48, 0x9000100);
        f.push(0xe9d4d, g[ebp]);
        s.set(ecx, flags.logic(0, 1), 1);
        g[ebx] = g[esp] + 0xf8;
        call(0xe9d57, 0xbad60);
        {
            const Fields owner(s.memory, g[edi] + 0x138, sizeof(PlacementOwner));
            g[edx] = f.field(0xe9d5c, owner, offsetof(PlacementOwner, player));
            s.set(eax, f.template field<2>(0xe9d62, owner, offsetof(PlacementOwner, team)), 2);
        }
        g[ecx] = g[esp] + 0x1c;
        f.push(0xe9d6d, g[ecx]);
        f.store(0xe9d6e, g[esp] + 0x20, g[edx]);
        g[edx] = f.read(0xe9d72, g[esi] + offsetof(ItemDefinition, object));
        f.push(0xe9d75, g[ebp]);
        f.push(0xe9d76, g[edx]);
        g[esi] = g[esp] + 0x34;
        f.store(0xe9d7b, g[esp] + 0x2c, g[ebp]);
        f.store(0xe9d7f, g[esp] + 0x30, g[eax], 2);
        call(0xe9d84, 0xb9960);

        // The placement initializer can rebind the object table. Copy the
        // orientation in source order, including overlap with the frame.
        g[ebx] = f.read(0xe9d89, g[esp] + 0x40);
        g[eax] = f.read(0xe9d8d, moves::object::globals::object_headers);
        g[edx] = f.read(0xe9d92, g[esp] + saved_slot);
        g[ebx] = flags.logic(g[ebx] | 4, 4);
        f.store(0xe9d99, g[esp] + 0x40, g[ebx]);
        g[ecx] = f.read(0xe9d9d, g[eax] + 0x44);
        g[eax] = flags.plus(f.read(0xe9da0, g[ecx] + g[edx] + 8), 0x168, 4);
        g[ecx] = f.read(0xe9da9, g[eax]);
        f.store(0xe9dab, g[esp] + 0x50, g[ecx]);
        g[edx] = f.read(0xe9daf, g[eax] + 4);
        f.store(0xe9db2, g[esp] + 0x54, g[edx]);
        g[eax] = f.read(0xe9db6, g[eax] + 8);
        f.store(0xe9db9, g[esp] + 0x58, g[eax]);
        g[eax] = g[esp] + 0x5c;
        g[ecx] = g[esp] + 0x50;
        call(0xe9dc5, 0x11f9c0);
        call(0xe9dca, 0x30bd0);
        {
            const Fields position(s.memory, g[esp] + 0x14c, 12);
            g[ecx] = f.field(0xe9dcf, position, 0);
            g[edx] = f.field(0xe9dd6, position, 4);
            g[eax] = f.field(0xe9ddd, position, 8);
        }
        f.store(0xe9de4, g[esp] + 0x44, g[ecx]);
        g[ecx] = g[esi];
        f.push(0xe9dea, g[ecx]);
        f.store(0xe9deb, g[esp] + 0x4c, g[edx]);
        f.store(0xe9def, g[esp] + 0x50, g[eax]);
        call(0xe9df3, 0xb9b70);
    }

    void restore(Word pc) {
        const Fields stack(s.memory, g[esp], 12);
        g[edi] = f.pop(pc, stack);
        g[esi] = f.pop(pc + 1, stack);
        g[ebp] = f.pop(pc + 2, stack);
    }
    Word finish(Word pc) {
        const Fields stack(s.memory, g[esp], locals + 8);
        g[ebx] = f.pop(pc, stack);
        return f.finish(pc + 7, locals, 4, stack);
    }

    Word run() {
        g[esp] = flags.minus(g[esp], locals, 4);
        f.object_table(0xe9c86);
        f.push(0xe9c8f, g[ebx]);
        f.push(0xe9c90, g[ebp]);
        g[ebp] = f.read(0xe9c91, g[esp] + 0x158);
        g[eax] = flags.shift(flags.logic(g[ebp] & 0xffff, 4) * 3, 2, 4);
        f.push(0xe9ca5, g[esi]);
        f.push(0xe9ca6, g[edi]);
        g[edi] = f.read(0xe9ca7, g[edx] + g[eax] + 8);
        g[ebx] = signed_word(f.read(0xe9cab, g[edi] + action_offset, 2));
        f.store(0xe9cb2, g[esp] + saved_slot, g[eax]);
        s.set(eax, f.read(0xe9cb6, g[edi] + selected, 1), 1);
        g[ebx] = flags.plus(g[ebx], g[edi], 4);
        flags.minus(g[eax] & 255, 255, 1);
        f.store(0xe9cc0, g[esp] + saved_action, g[ebx]);
        if (!flags.zf && consume()) {
            prepare_placement();
            g[esi] = g[eax];
            flags.minus(g[esi], none, 4);
            if (!flags.zf) {
                f.reached(1);
                g[edx] = f.read(0xe9dff, g[esp] + 0xec);
                f.push(0xe9e06, g[edx]);
                f.push(0xe9e07, g[esi]);
                f.push(0xe9e08, g[ebp]);
                call(0xe9e09, 0xbb3e0);
                g[eax] = f.read(0xe9e0e, g[esp] + saved_action);
                f.store(0xe9e12, g[eax] + offsetof(Action, item), g[esi]);
                s.set(ecx, signed_byte(f.read(0xe9e15, g[edi] + selected, 1)), 2);
                restore(0xe9e1d);
                f.store(0xe9e20, g[eax] + offsetof(Action, kind), g[ecx], 2);
                f.store(0xe9e24, g[eax] + offsetof(Action, stage), 2, 1);
                return finish(0xe9e28);
            }
            g[ebx] = f.read(0xe9e32, g[esp] + saved_action);
        }
        f.reached(0);
        restore(0xe9e36);
        f.store(0xe9e39, g[ebx] + offsetof(Action, stage), 3, 1);
        return finish(0xe9e3d);
    }
};
template<class State, class Reference, class Route>
Word create(State &s, Reference reference, Route route) {
    return execute<0xe9c80>(s, reference, [&](moves::Frame<State> &frame) {
        return Create<State, Route>{{frame, route}}.run();
    });
}
} // namespace halo2::native_update_common::actions
