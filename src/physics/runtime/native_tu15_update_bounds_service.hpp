#pragma once
#include "physics/runtime/native_tu15_update_shape_base.hpp"

namespace halo2::native_update_common::actions {

template<Word Entry, class State, class Route>
struct BoundsService : ShapeCalls<Entry, State, Route> {
    using Base = ShapeCalls<Entry, State, Route>;
    using Base::f; using Base::s; using Base::g; using Base::x;
    using Base::pop; using Base::leave; using Base::call;
    struct Settings {
        Word header, metadata, mode;
        float outer, inner;
    };
    static_assert(sizeof(Settings) == 20);

    Word construct() {
        static_assert(Entry == 0x2e60a0 || Entry == 0x2e91d0 || Entry == 0x2e9200 || Entry == 0x315700);
        constexpr Word child = Entry == 0x2e60a0 ? 0x2e91d0 : Entry == 0x2e91d0 ? 0x2e9200 :
                               Entry == 0x2e9200 ? 0x2e9210 : 0x31fcf0;
        f.push(Entry, g[esi]);
        g[esi] = g[ecx];
        call(Entry + 3, child);
        if constexpr (Entry == 0x2e60a0) {
            f.store(0x2e60a8, g[esi] + offsetof(Settings, mode), 0);
            f.store(0x2e60af, g[esi] + offsetof(Settings, outer), fp::u(20.0f));
            f.store(0x2e60b6, g[esi] + offsetof(Settings, inner), fp::u(5.0f));
        } else if constexpr (Entry == 0x2e91d0) {
            g[eax] = f.read(0x2e91d8, 0x46e44c);
            f.store(0x2e91dd, g[esi] + offsetof(Settings, metadata), g[eax]);
        }
        g[eax] = g[esi];
        return leave(entry(Entry).last - 1, 0, esi);
    }

    // Keep each extended-precision square until its own binary32 store.
    // The input and destination may alias, so reload after publishing.
    void square(Word pc, Word offset) {
        auto &st = s.fp;
        f.position(pc);
        st.push(st.st(0));
        st.st(0) = fp::mul(st.st(0), st.st(1));
        f.store(pc + 4, g[esi] + offset, fp::u(fp::spill(st.st(0))));
        st.pop();
    }
    Word apply() {
        f.push(0x2e5d60, g[esi]);
        f.push(0x2e5d61, g[edi]);
        g[edi] = f.read(0x2e5d62, g[esp] + 12);
        f.push(0x2e5d66, g[edi]);
        g[esi] = g[ecx];
        call(0x2e5d69, 0x2e93e0);
        auto &st = s.fp;
        g[eax] = f.read(0x2e5d6e, g[edi] + offsetof(Settings, outer));
        f.store(0x2e5d71, g[esi] + 36, g[eax]);
        st.push(fp::ext(fp::f(f.read(0x2e5d74, g[edi] + offsetof(Settings, outer)))));
        square(0x2e5d77, 32);
        st.pop();
        st.push(fp::ext(fp::f(f.read(0x2e5d80, g[edi] + offsetof(Settings, inner)))));
        g[edi] = pop(0x2e5d83);
        f.store(0x2e5d84, g[esi] + 40, fp::u(fp::spill(st.st(0))));
        st.st(0) = fp::sub(fp::ext(fp::f(f.read(0x2e5d87, g[esi] + 36))), st.st(0));
        square(0x2e5d8a, 44);
        g[esi] = pop(0x2e5d91);
        st.pop();
        return leave(0x2e5d94, 4);
    }
    Word run() {
        if constexpr (Entry == 0x2e9210) {
            g[eax] = g[ecx];
            f.store(0x2e9212, g[eax], 0);
            return leave(0x2e9218, 0);
        } else if constexpr (Entry == 0x2e93e0) {
            g[eax] = f.read(0x2e93e0, g[esp] + 4);
            g[edx] = f.read(0x2e93e4, g[eax]);
            f.store(0x2e93e6, g[ecx] + 8, g[edx]);
            return leave(0x2e93e9, 4);
        } else if constexpr (Entry == 0x306750) {
            g[eax] = f.read(0x306750, g[esp] + 4);
            x[0] = this->load_vector(0x306754, g[ecx] + 16);
            this->store_vector(0x306758, g[eax], x[0]);
            return leave(0x30675b, 4);
        } else if constexpr (Entry == 0xad710) {
            g[eax] = 10;
            return leave(0xad715, 0);
        } else if constexpr (Entry == 0x2e5d60) return apply();
        else return construct();
    }
};
} // namespace halo2::native_update_common::actions
