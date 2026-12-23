#pragma once
#include "physics/runtime/native_tu15_update_service.hpp"
#include "gameplay/units/native_tu15_effect_runtime_locations.hpp"
#include "gameplay/units/native_tu15_effect_combat.hpp"

namespace halo2::native_update_common::actions {

// The location kernels are shared with the death-cycle and combat copies.
// Keep the LiveSupport service routes, caller-visible stack and verifier.
// Its 17B7A1 store rounds to single precision without recording a new C1.
template<Word Entry, class State, class Route>
struct LocationService : Service<Entry, State, Route> {
    using Frame = moves::Frame<State>;
    using Call = native_effect_runtime::Call<Entry, entry(Entry).last, State, Route>;
    struct LiveCall : Call {
        Frame &frame;
        static Word round_single(long double value, std::uint16_t &) {
            return fp::u(fp::spill(value));
        }
        LiveCall(Frame &access, Route route)
            : Call(access.s, round_single, nullptr, route), frame(access) {
            this->trace = access.trace;
        }
        Word slot(Word pc, Word offset) {
            // A returning child can rebind both the memory and the cursor.
            frame.cursor = this->cursor;
            return frame.field(pc, Fields(this->s.memory, this->gp[esp] + offset, 4), 0);
        }
    };
    Word run() {
        using Owner = std::conditional_t<Entry == 0x17b880,
            native_effect_combat::Location<Entry, LiveCall>, native_effect_runtime::Locations<Entry, LiveCall>>;
        Owner owner(this->f, this->route);
        return owner.run([&] { owner.execute(); });
    }
};
} // namespace halo2::native_update_common::actions
