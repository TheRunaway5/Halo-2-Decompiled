#pragma once
#include "physics/runtime/native_tu15_update_service.hpp"
#include "gameplay/objects/native_tu15_projectile_constructor.hpp"

namespace halo2::native_update_common::actions {

template<Word Entry, class State, class Route>
struct CombatSpin : Service<Entry, State, Route> {
    using Base = Service<Entry, State, Route>;
    using Base::f; using Base::s; using Base::g; using Base::flags;
    using Base::call; using Base::pop; using Base::leave;

    struct Frame {
        moves::Frame<State> &calls;
        decltype(State::gp)& gp = calls.gp;
        decltype(State::flags)& flags = calls.flags;
        void at(Word pc) { calls.position(pc); }
        Word read(Word pc, Word address) { return calls.read(pc, address); }
        void store(Word pc, Word address, Word width, Word value) {
            calls.store(pc, address, value, width);
        }
        void finish(Word pc, Word bytes) {
            calls.pop(pc, Fields(calls.s.memory,gp[esp],4));
            gp[esp] += bytes;
        }
    };

    Word run() {
        static_assert(Entry == 0x100d40);
        Frame frame{f};
        native_tu15_projectile_constructor::angular_motion_body(
            s, frame, native_tu15_x87::fsin, native_tu15_x87::fcos, [&](Word pc, Word at) {
                f.store(pc, at, native_tu15_x87::single_spill(s.fp.st(0), s.fp.status));
            });
        return 0;
    }
};
} // namespace halo2::native_update_common::actions
