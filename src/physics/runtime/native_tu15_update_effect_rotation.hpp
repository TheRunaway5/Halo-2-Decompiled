#pragma once
#include "physics/runtime/native_tu15_update_service.hpp"
#include "gameplay/weapons/native_tu15_projectile_spread_perturbation.hpp"
#include <optional>

namespace halo2::native_update_common::actions {

template<Word Entry, class State, class Route>
struct EffectRotation : Service<Entry, State, Route> {
    using Base = Service<Entry, State, Route>;
    using Base::f; using Base::s; using Base::g; using Base::flags;
    using Base::call; using Base::pop; using Base::leave;

    static_assert(Entry == 0x148e20);
    struct Port {
        moves::Frame<State> &frame;
        State &state = frame.s;
        decltype((state.gp)) gp = state.gp;
        decltype((state.flags)) flags = state.flags;
        std::optional<Fields> direction;

        // The Death Cycle body keeps C1 across FLD and FABS. It
        // records the new value at the next single-precision spill.
        void clear_rounding() {}
        void at(Word pc) { frame.position(pc); }
        static __m128 product_ss(__m128 a, __m128 b) { return mul_ss(a, b); }
        static __m128 sum_ss(__m128 a, __m128 b) { return moves::add_ss(a, b); }

        Word read(Word pc, Word address) {
            const Word offset = address - gp[eax];
            if (offset <= 8) {
                if (!direction) direction.emplace(state.memory, gp[eax], 12);
                if (!direction->bytes.empty()) return frame.field(pc, *direction, offset);
            }
            direction.reset();
            return frame.read(pc, address);
        }
        void store(Word pc, Word address, Word width, Word value) {
            direction.reset();
            frame.store(pc, address, value, width);
        }
        void publish_spill(Word pc, Word address, Word value) { store(pc, address, 4, value); }
        void push(Word pc, Word value) { frame.push(pc, value); }
        void pop(Word pc, unsigned reg) {
            gp[reg] = frame.pop(pc, Fields(state.memory, gp[esp], 4));
        }
        void finish(Word pc, Word bytes) {
            frame.pop(pc, Fields(state.memory, gp[esp], 4));
            gp[esp] += bytes;
        }
    };

    Word run() {
        namespace rotation = native_tu15_projectile_spread_perturbation;
        using namespace native_tu15_x87;
        using Kernel = rotation::Spread<State, decltype(&single_spill), decltype(&fsin), decltype(&fcos), Port>;
        Kernel{Port{f}, single_spill, fsin, fcos}.run();
        return 0;
    }
};
} // namespace halo2::native_update_common::actions
