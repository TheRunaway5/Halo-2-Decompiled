#pragma once
#include "physics/runtime/native_tu15_update_common.hpp"

namespace halo2::native_update_common::actions {
using moves::none;

// Calls made by the timed actions, animation and sound owners share the
// object table, the tag instance layout and the same callback contract.
template<Word Entry, class State, class Route>
struct Service : Calls<Entry, State, Route> {
    using Base = Calls<Entry, State, Route>;
    using Base::f; using Base::s; using Base::g; using Base::flags;
    Word tag_offset(Word id) { return flags.shift(flags.logic(id & 0xffff, 4), 4, 4); }
    Word tag(Word pc, Word table, Word offset) {
        return f.read(pc, table + offset + moves::animation::tag_data);
    }
    Word object_offset(Word id) { return flags.logic(id & 0xffff, 4) * 3; }
    Word pop(Word pc) { return f.pop(pc, Fields(s.memory, g[esp], 4)); }
    template<class... Restored>
    Word leave(Word pc, Word arguments, Restored... saved) {
        const Fields stack(s.memory, g[esp], sizeof(Word) * (sizeof...(saved) + 1));
        ((g[saved] = f.pop(pc++, stack)), ...);
        f.pop(pc, stack);
        g[esp] += arguments;
        return 0;
    }
};
template<Word Entry, template<Word, class, class> class Operation, class State, class Reference, class Route>
Word service(State &s, Reference reference, Route route) {
    return execute<Entry>(s, reference, [&](moves::Frame<State> &frame) {
        return Operation<Entry, State, Route>{{{frame, route}}}.run();
    });
}
} // namespace halo2::native_update_common::actions
