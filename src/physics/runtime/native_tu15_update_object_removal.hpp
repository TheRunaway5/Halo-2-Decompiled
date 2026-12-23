#pragma once
#include "physics/runtime/native_tu15_update_service.hpp"

namespace halo2::native_update_common::actions {
// LiveSupport uses two different object indices. The low word selects
// the object row. The caller's full stack argument selects the slot.
template<Word Entry, class State, class Route>
struct ObjectRemoval : Service<Entry, State, Route> {
    using Base = Service<Entry, State, Route>;
    using Base::s; using Base::g; using Base::flags; using Base::f;
    using Base::leave; using Base::call; using Base::tag; using Base::tag_offset;
    static constexpr Word slot_table = 0x4f63b8, mode = 0x4f3218;
    static constexpr Word one = 0x46a0d0, tags = 0x4f0414;

    Word run() {
        static_assert(Entry == 0xfa670 || Entry == 0x15dc40);
        f.object_table(Entry);
        if constexpr (Entry == 0x15dc40) g[ecx] = f.read(0x15dc49, mode);
        g[eax] = Base::object_offset(g[eax]);
        g[eax] = f.body(Entry == 0xfa670 ? 0xfa681 : 0x15dc57, g[edx], g[eax]);
        if constexpr (Entry == 0xfa670) {
            g[ecx] = f.read(0xfa685, g[eax]);
            g[edx] = f.read(0xfa687, tags);
            g[ecx] = tag_offset(g[ecx]);
            g[eax] = tag(0xfa696, g[edx], g[ecx]);
            g[eax] = f.read(0xfa69a, g[eax] + 0x138);
            if (flags.minus(g[eax], none, 4)) {
                s.xmm[0] = f.scalar(0xfa6a5, one);
                f.push(0xfa6ad, g[eax]);
                call(0xfa6ae, 0x18c4b0);
            }
            return leave(0xfa6b3, 0);
        }
        if (!flags.minus(f.read(0x15dc5b, g[ecx] + 12, 1), 4, 1)) {
            f.store(0x15dc80, g[eax] + 0xaf, 0xff, 1);
            return leave(0x15dc87, 4);
        }
        g[edx] = f.read(0x15dc61, g[esp] + 4);
        f.push(0x15dc65, g[esi]);
        g[esi] = f.read(0x15dc66, slot_table);
        g[ecx] = flags.logic(none, 4);
        f.store(0x15dc6f, g[esi] + 0x7dc + g[edx] * 8, g[ecx]);
        f.store(0x15dc76, g[eax] + 0xaf, g[ecx], 1);
        return leave(0x15dc7c, 4, esi);
    }
};
} // namespace halo2::native_update_common::actions
