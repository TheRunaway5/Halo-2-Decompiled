#pragma once
// Boundary adapter for object loop audio update-gain (18D390).
// ABI: custom(owner=EAX, gain=XMM0), returns looping sound handle or -1 in EAX, RET 0.
#include "audio/native_tu15_object_loop_audio_update_gain_systems.hpp"
#include "gameplay/native_tu15_small_queries_common.hpp"
#include <bit>
#include <cstdint>
#include <xmmintrin.h>

namespace halo2::native_object_loop_audio_update_gain_detail {
using native_object_tick_detail::Trace;
using namespace native_object_tick_detail::boundary;
using native_small_queries_detail::flag;
using native_small_queries_detail::VerifySummary;
using native_small_queries_detail::run_owner;
namespace logic = halo2::native_object_loop_audio_update_gain;
using Outcome = logic::object_loop_audio_update_gain::Outcome;

inline bool reference_mode() {
    static const bool v = flag("HALO2_REFERENCE_OBJECT_LOOP_AUDIO_UPDATE_GAIN");
    return v;
}
inline bool verify_mode() {
    static const bool v = flag("HALO2_VERIFY_OBJECT_LOOP_AUDIO_UPDATE_GAIN");
    return v;
}
enum Branch : unsigned {
    null_owner,
    loop_not_found,
    gain_updated,
    branch_count,
};
static_assert(unsigned(Outcome::gain_updated) + 1u == Branch::branch_count);
inline std::atomic<std::uint64_t> &coverage() { static std::atomic<std::uint64_t> v{0}; return v; }
inline VerifySummary &summary() { static VerifySummary v{"Object loop audio update gain"}; return v; }

template<class State, class Route>
struct Adapter : Port<State> {
    Route &route;
    Adapter(State &s, std::uint32_t *c, Trace<State> *t, Route &r)
        : Port<State>(s, c, t, {}), route(r) {}

    bool begin_and_check_owner() {
        auto &gp = this->gp;
        auto &flags = this->flags;
        this->push(0x18d390u, gp[esi]);
        gp[esi] = gp[eax];
        gp[eax] = flags.logic(gp[eax] | 0xffffffffu, 4);
        flags.minus(gp[esi], 0xffffffffu, 4);
        return !flags.zf;
    }

    bool find_loop() {
        auto &gp = this->gp;
        auto &flags = this->flags;
        this->push(0x18d39bu, 0u);
        this->push(0x18d39du, 0xffffffffu);
        this->call_routed(route, 0x18d39fu, 0x18d3a4u, logic::kFindLoopTarget);
        flags.minus(gp[eax], 0xffffffffu, 4);
        return !flags.zf;
    }

    void store_gain_and_mark() {
        auto &gp = this->gp;
        auto &flags = this->flags;
        gp[edx] = this->read(0x18d3a9u, logic::globals::kLoopingSoundPoolPtr, 4);
        gp[edx] = this->read(0x18d3afu, gp[edx] + logic::kPoolDataOff, 4);
        gp[ecx] = gp[eax];
        gp[ecx] = flags.logic(gp[ecx] & 0xffffu, 4);
        gp[ecx] = gp[ecx] + gp[ecx] * 2u;
        const std::uint32_t flags_addr = logic::kEntryFlagsOff + gp[edx] + gp[ecx] * 8u;
        const std::uint32_t prev = this->read(0x18d3bdu, flags_addr, 1);
        const std::uint32_t next = flags.logic(prev | logic::kDirtyGainBit, 1);
        this->store(0x18d3bdu, flags_addr, 1, next);
        gp[ecx] = gp[edx] + gp[ecx] * 8u;
        this->store(0x18d3c5u, gp[ecx] + logic::kEntryGainOff, 4,
                    std::bit_cast<std::uint32_t>(_mm_cvtss_f32(this->s.xmm[0])));
    }

    void finish() {
        this->gp[esi] = this->pop(0x18d3cau);
        this->ret(0x18d3cbu, 0u);
        this->publish(0x18d3cbu);
    }

    void run() {
        const auto outcome = logic::object_loop_audio_update_gain::run(*this);
        this->reached(unsigned(outcome));
    }
};

template<class State, class Reference, class Route>
inline bool bridge(State &s, Reference reference, Route route) {
    return run_owner(
        s, 0x18d390u, 0x18d3cbu, reference_mode(), verify_mode(), coverage(), summary(), reference,
        [&](State &v, std::uint32_t *c, Trace<State> *t) { return Adapter<State, Route>{v, c, t, route}; });
}
} // namespace halo2::native_object_loop_audio_update_gain_detail
