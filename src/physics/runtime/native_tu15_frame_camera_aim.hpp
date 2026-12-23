#pragma once
#include "gameplay/units/native_tu15_unit_camera_position.hpp"
#include "physics/runtime/native_tu15_unit_aim_correction.hpp"
#include "physics/runtime/physics_world_runtime_internal.hpp"
#include "physics/runtime/native_tu15_frame_live_state.hpp"

namespace halo2::native_frame_camera_aim {
using Word = std::uint32_t;
using State = physics_world_runtime_detail::WorldState;
using namespace native_object_tick_detail::boundary;
namespace child = native_unit_aim_correction_detail;
namespace camera = native_unit_camera_position_detail;
struct Arguments {
    Word output, aim, up;
};
struct Counts {
    unsigned long long calls{}, direct{}, declined{}, faults{}, reads{};
    ~Counts() {
        if (calls) std::fprintf(stderr,
            "Native camera aim: calls=%llu direct=%llu declined=%llu faults=%llu inputs=%llu reads=%llu returns=%llu stores=%llu\n",
            calls, direct, declined, faults, 3 * (direct + faults), reads, direct, 4 * (direct + faults));
    }
};

// Only the World can admit the actual CD4A0 stack and its observers. Other
// owners of the generated live support unit retain the ordinary dispatch.
struct Provider {
    inline static thread_local const Provider *current{};
    const void *context;
    bool (*prepare)(const void *, State &, Word *, Word, const Arguments &);
    Counts *counts;
    using Forward = void (*)(State &, Word *, const Arguments &, Counts *);
    Forward forward{};
    bool (*perpendicular)(const void *, State &, Word *, std::array<Word, 8> &, Port<State>::Flags &){};
};

template<class Base>
struct Prepared : Base {
    using Base::Base;
    struct Fields : Memory<Prepared> {
        const Arguments &args;
        Counts *counts;
        Word load32(child::Access access, Word address) {
            // E18EF and E1903 precede the first child. Its callbacks and
            // the curve route can change the stack. All later argument
            // loads and all vector components still come from live memory.
            using enum child::Access;
            if (access != arg_aim_vec && access != arg_context_enter)
                return Memory<Prepared>::load32(access, address);
            auto &port = this->b;
            port.at(port.instruction(access, address));
            const auto value = access == arg_aim_vec ? args.aim : args.up;
            port.loaded(access, address, value);
            if (counts) ++counts->reads;
            return value;
        }
    };
    void run(const Arguments &args, Counts *counts) {
        this->load();
        Fields memory{{*this}, args, counts};
        child::logic::apply_aim_correction(memory, *this, this->gp[eax]);
        child::coverage().fetch_or(this->hit, std::memory_order_relaxed);
    }
    void exit_b1720_and_finish(child::Kept &) {
        this->restore_after_b1720();
        auto &stack = this->gp[esp];
        // RET 12 discards the saved PC. Recheck readability on the actual
        // returning stack after B1720. A changed mapping keeps its fault.
        if (this->s.memory.direct_page(stack, 4)) stack += 16;
        else this->ret(0xe1b35u, 12u);
        this->publish(0xe1b35u);
    }
};

template<class Camera, class Apply>
bool apply(Camera &port, Word unit, Apply correction) {
    const auto *provider = Provider::current;
    if (!provider) return false;
    auto *counts = provider->counts;
    if (counts) ++counts->calls;
    auto &gp = port.gp;
    const auto top = gp[esp];
    const Arguments args{port.local(camera::logic::local::moved), gp[ecx], gp[edx]};
    Word *cursor{};
    if (port.trace || port.depth || camera::reference_mode() || camera::verify_mode() ||
        child::reference_mode() || child::verify_mode() ||
        !native_object_tick_detail::admitted(port.s, 0xe18d0u, 0xe1b35u, cursor, false) ||
        cursor != port.cursor || !provider->prepare(provider->context, port.s, cursor, top, args)) {
        if (counts) ++counts->declined;
        return false;
    }
    gp[eax] = unit;
    gp[ecx] = args.output;
    gp[esp] = top - 16;
    // State::required publishes the current x87 TOP and exceptions on
    // entry and on both exits, including a stop with a live acos input.
    port.s.fp.status = port.s.fp.word();
    try {
        port.enter(0xe18d0u, [&](auto &s) {
            correction(s, cursor, args, counts);
        });
    } catch (...) {
        port.s.fp.status = port.s.fp.word();
        if (counts) ++counts->faults;
        throw;
    }
    port.s.fp.status = port.s.fp.word();
    if (counts) ++counts->direct;
    return true;
}

template<class Live, class Vector, class Acos, class Curve, class Basis>
void correct(Live &s, Word *cursor, const Arguments &args, Counts *counts,
             Vector vector, Acos acos, Curve curve, Basis basis) {
    auto spill = [](long double value, std::uint16_t &) {
        return physics_step_detail::u(physics_step_detail::spill(value));
    };
    using Base = child::Adapter<Live, Vector, Acos, Curve, Basis, decltype(spill)>;
    Prepared<Base> correction{s, cursor, nullptr, vector, acos, curve, basis, spill, false};
    correction.run(args, counts);
}

// Bind the four existing live support children of E18D0. Their own routes,
// controls, FP arithmetic and interrupted exits are unchanged.
template<class Dispatch, class Vector, class Acos, class Curve, class Basis>
struct Route {
    Dispatch dispatch;
    Vector vector;
    Acos acos;
    Curve curve;
    Basis basis;
    template<class S>
    void operator()(S &s, Word target, Word pc) { dispatch(s, target, pc); }

    template<class Camera>
    bool aim(Camera &port, Word unit) {
        return apply(port, unit, [&](auto &s, Word *cursor, const Arguments &args, Counts *counts) {
            correct(s, cursor, args, counts, vector, acos, curve, basis);
        });
    }
};

// The active multiplayer calls at 244FA5 and 2450F8 select the Sandbox
// version of CD4A0. Only the selected World can bind CD5A9 and CD5B9.
// The rest of the site-dependent child selection remains on this route.
template<class Dispatch>
struct Forwarded {
    Dispatch dispatch;
    template<class S>
    void operator()(S &s, Word target, Word pc) { dispatch(s, target, pc); }

    template<class Camera>
    bool perpendicular(Camera &port) {
        const auto *provider = Provider::current;
        return provider && provider->perpendicular && !port.trace && !port.depth &&
               !camera::reference_mode() && !camera::verify_mode() &&
               provider->perpendicular(provider->context, port.s, port.cursor, port.gp, port.flags);
    }
    template<class Camera>
    bool aim(Camera &port, Word unit) {
        const auto *provider = Provider::current;
        if (!provider || !provider->forward) return false;
        return apply(port, unit, provider->forward);
    }
};

template<class Live, class Vector, class Acos, class Curve, class Basis>
void deliver(State &parent, Word *cursor, const Arguments &args, Counts *counts,
             Vector vector, Acos acos, Curve curve, Basis basis) {
    Live live{parent.memory, parent.observe, parent.services, parent.image};
    native_frame_tick::copy_live_state(live, parent);
    try {
        correct(live, cursor, args, counts, vector, acos, curve, basis);
    } catch (...) {
        native_frame_tick::copy_live_state(parent, live);
        throw;
    }
    native_frame_tick::copy_live_state(parent, live);
}

void enter(State &, Word *, const Arguments &, Counts *);
} // namespace halo2::native_frame_camera_aim
