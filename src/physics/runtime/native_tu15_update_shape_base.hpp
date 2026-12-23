#pragma once
#include "physics/runtime/native_tu15_update_service.hpp"
#include "physics/runtime/native_tu15_packed_sse.hpp"

namespace halo2::native_update_common::actions {
using moves::add_ss;

// Shared storage and method dispatch for the TU1.5 shape services.
// Virtual functions are read after the arguments are published.
template<Word Entry, class State, class Route>
struct ShapeCalls : Service<Entry, State, Route> {
    using Base = Service<Entry, State, Route>;
    using Base::f; using Base::s; using Base::g; using Base::flags; using Base::pop; using Base::leave;
    using Base::call;
    decltype((s.xmm)) x = s.xmm;
    static constexpr Word bounds_slot = 24;
    struct Bounds { __m128 lower, upper; };
    static_assert(sizeof(Bounds) == 32 && offsetof(Bounds, upper) == 16);

    __m128 load_vector(Word pc, Word address) {
        f.position(pc);
        const auto v = fp::v(s.memory, address);
        if (f.trace) {
            const auto lanes = std::bit_cast<std::array<Word, 4>>(v);
            for (Word lane = 0; lane < 4; ++lane)
                f.trace->events.push_back({0, pc, address + 4*lane, 4, lanes[lane]});
        }
        return v;
    }
    void store_vector(Word pc, Word address, __m128 value) {
        f.position(pc);
        fp::vw(s.memory, s.observe, pc, address, value);
        if (f.trace) {
            const auto halves = std::bit_cast<std::array<std::uint64_t, 2>>(value);
            for (Word i = 0; i < 2; ++i)
                f.trace->events.push_back(tick::wide_event(1, pc, address + i*8, 8, &halves[i]));
        }
    }

    void indirect(Word pc, Word resume, Word address) {
        const Word target = f.read(pc, address);
        f.push(pc, resume);
        f.enter(target, [&](State &v) { this->route(v, target, pc); });
        if (!admitted<Entry>(s, f.cursor)) throw moves::Resume{resume};
    }
    void aligned_frame(Word locals) {
        f.push(Entry, g[ebp]);
        g[ebp] = g[esp];
        g[esp] = flags.logic(g[esp] & ~15u, 4);
        if (locals) g[esp] = flags.minus(g[esp], locals, 4);
    }
    Word finish(Word pc, Word bytes) {
        g[esi] = pop(pc);
        g[esp] = g[ebp];
        return leave(pc + 3, bytes, ebp);
    }

};
} // namespace halo2::native_update_common::actions
