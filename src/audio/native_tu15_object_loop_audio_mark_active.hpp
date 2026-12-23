#pragma once
// Boundary adapter for object loop audio mark-active (18D3D0).
// ABI: custom(handle=EAX), returns flags byte address in EAX, RET 0.
#include "audio/native_tu15_object_loop_audio_mark_active_systems.hpp"
#include "gameplay/native_tu15_small_queries_common.hpp"
#include <cstdint>

namespace halo2::native_object_loop_audio_mark_active_detail {
using native_object_tick_detail::Trace;
using namespace native_object_tick_detail::boundary;
using native_small_queries_detail::flag;
using native_small_queries_detail::VerifySummary;
using native_small_queries_detail::run_owner;
namespace logic = halo2::native_object_loop_audio_mark_active;
using Outcome = logic::object_loop_audio_mark_active::Outcome;

inline bool reference_mode() {
    static const bool v = flag("HALO2_REFERENCE_OBJECT_LOOP_AUDIO_MARK_ACTIVE");
    return v;
}
inline bool verify_mode() {
    static const bool v = flag("HALO2_VERIFY_OBJECT_LOOP_AUDIO_MARK_ACTIVE");
    return v;
}
enum Branch : unsigned {
    marked_active,
    branch_count,
};
static_assert(unsigned(Outcome::marked_active) + 1u == Branch::branch_count);
inline std::atomic<std::uint64_t> &coverage() { static std::atomic<std::uint64_t> v{0}; return v; }
inline VerifySummary &summary() { static VerifySummary v{"Object loop audio mark active"}; return v; }

template<class State>
struct Adapter : Port<State> {
    Adapter(State &s, std::uint32_t *c, Trace<State> *t)
        : Port<State>(s, c, t, {}) {}

    void mark_entry() {
        auto &gp = this->gp;
        auto &flags = this->flags;
        gp[ecx] = this->read(0x18d3d0u, logic::globals::kLoopingSoundPoolPtr, 4);
        gp[edx] = this->read(0x18d3d6u, gp[ecx] + logic::kPoolDataOff, 4);
        gp[eax] = flags.logic(gp[eax] & 0xffffu, 4);
        gp[eax] = gp[eax] + gp[eax] * 2u;
        const std::uint32_t addr = logic::kEntryFlagsOff + gp[edx] + gp[eax] * 8u;
        const std::uint32_t prev = this->read(0x18d3e1u, addr, 1);
        const std::uint32_t next = flags.logic(prev | logic::kUpdatedThisFrameBit, 1);
        this->store(0x18d3e1u, addr, 1, next);
        gp[eax] = addr;
        this->ret(0x18d3eau, 0u);
        this->publish(0x18d3eau);
    }

    void run() {
        const auto outcome = logic::object_loop_audio_mark_active::run(*this);
        this->reached(unsigned(outcome));
    }
};

template<class State, class Reference>
inline bool bridge(State &s, Reference reference) {
    return run_owner(
        s, 0x18d3d0u, 0x18d3eau, reference_mode(), verify_mode(), coverage(), summary(), reference,
        [&](State &v, std::uint32_t *c, Trace<State> *t) { return Adapter<State>{v, c, t}; });
}
} // namespace halo2::native_object_loop_audio_mark_active_detail
