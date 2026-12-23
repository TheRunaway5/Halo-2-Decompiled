#pragma once

#include "physics/runtime/native_tu15_object_tick.hpp"
#include "physics/runtime/physics_contact_runtime_internal.hpp"
#include <bit>

namespace halo2::native_object_motion_tail {
using namespace native_object_tick_detail::boundary;
using Word = std::uint32_t;

// Local registers stay native between calls. At each call boundary Port
// publishes the complete ABI and the original return address for the child.
template <class State, class Route> struct MotionCall : Port<State> {
    using Port<State>::load;
    using Port<State>::s;
    using Port<State>::gp;
    using Port<State>::flags;
    using Port<State>::reached;
    using Port<State>::read;
    using Port<State>::store;
    using Port<State>::push;
    using Port<State>::pop;
    Route route;
    MotionCall(State &state, Word *pc, native_object_tick_detail::Trace<State> *trace, Route child)
        : Port<State>(state, pc, trace, {}), route(child) {}

    void child(Word site, Word after, Word target) { this->call_routed(route, site, after, target); }
    static Word signed_byte(Word x) { return (x ^ 0x80u) - 0x80u; }
    static Word signed_short(Word x) { return (x ^ 0x8000u) - 0x8000u; }
    bool less() const { return flags.sf != flags.of; }
    Word load(Word pc, Word address) { return read(pc, address, 4); }
    Word slot(Word pc, Word offset) { return load(pc, gp[esp] + offset); }
    void save(Word pc, Word offset, Word value) { store(pc, gp[esp] + offset, 4, value); }
    __m128 scalar(Word pc, Word at) { return _mm_set_ss(std::bit_cast<float>(load(pc, at))); }
    void spill(Word pc, Word offset, __m128 value) {
        save(pc, offset, std::bit_cast<Word>(_mm_cvtss_f32(value)));
    }
    void extend(Word pc, Word at) { s.fp.push(physics_step_detail::ext(std::bit_cast<float>(load(pc, at)))); }
    void round_time(Word read_pc, Word in, Word write_pc, Word out) {
        extend(read_pc, gp[esp] + in);
        this->at(write_pc);
        save(write_pc, out, physics_contact_runtime_detail::integer_spill(s.fp.st(0), s.fp.status));
        s.fp.pop();
    }
    void finish(Word site, Word bytes = 0) {
        this->ret(site, bytes);
        this->publish(site);
    }
    void write_scalar(Word pc, Word address, __m128 value) {
        store(pc, address, 4, std::bit_cast<Word>(_mm_cvtss_f32(value)));
    }
};
} // namespace halo2::native_object_motion_tail
