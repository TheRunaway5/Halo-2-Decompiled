#pragma once
// Boundary adapter for sound AC97 channel DMA stop helper, 38EDC5
// (native_tu15_sound_ac97_channel_dma_stop_systems.hpp).
// ABI: ECX = Ac97Channel* -> void (RET 0).
// HALO2_REFERENCE_SOUND_AC97_CHANNEL_DMA_STOP=1 restores the translated body.
// HALO2_VERIFY_SOUND_AC97_CHANNEL_DMA_STOP=1 records the native run and replays
// the unmodified translated body against it.
#include "audio/native_tu15_sound_ac97_channel_dma_stop_systems.hpp"
#include "gameplay/native_tu15_small_queries_common.hpp"

namespace halo2::native_sound_ac97_channel_dma_stop_detail {
using native_object_tick_detail::Trace;
using namespace native_object_tick_detail::boundary;
using native_small_queries_detail::flag;
using native_small_queries_detail::VerifySummary;
using native_small_queries_detail::run_owner;
namespace logic = halo2::native_sound_ac97_channel_dma_stop;
using Access = logic::sound_ac97_channel_dma_stop::Access;
using Outcome = logic::sound_ac97_channel_dma_stop::Outcome;

inline bool reference_mode() { static const bool v = flag("HALO2_REFERENCE_SOUND_AC97_CHANNEL_DMA_STOP"); return v; }
inline bool verify_mode() { static const bool v = flag("HALO2_VERIFY_SOUND_AC97_CHANNEL_DMA_STOP"); return v; }
enum Branch : unsigned { stopped, branch_count };
static_assert(unsigned(Outcome::stopped) == Branch::stopped);
inline std::atomic<std::uint64_t> &coverage() { static std::atomic<std::uint64_t> v{0}; return v; }
inline VerifySummary &summary() { static VerifySummary v{"Sound AC97 channel DMA stop"}; return v; }

template<class State, class Route, class StopAction> struct Adapter : Port<State> {
    Route route;
    StopAction stop_action;
    Adapter(State &s, std::uint32_t *c, Trace<State> *t, Route r, StopAction sa)
        : Port<State>(s, c, t, {}), route(r), stop_action(sa) {}

    std::uint32_t ebp_off(std::int32_t off) const { return this->gp[ebp] + static_cast<std::uint32_t>(off); }

    std::uint32_t instruction(Access a, std::uint32_t) const {
        switch (a) {
        case Access::irql_guard_clear_read: return 0x38edcau;
        case Access::irql_guard_clear_write: return 0x38edcau;
        case Access::channel_index_read: return 0x38edd9u;
        case Access::dma_offset_read: return 0x38eddbu;
        }
        return 0x38edc5u;
    }

    void prologue_frame() {
        this->push(0x38edc5u, this->gp[ebp]);
        this->gp[ebp] = this->gp[esp];
        this->push(0x38edc8u, this->gp[ecx]);
        this->push(0x38edc9u, this->gp[ecx]);
    }

    std::uint32_t clear_guard(std::uint32_t val) {
        return this->flags.logic(val & 0u, 4);
    }

    void save_self_and_raise(std::uint32_t channel, std::uint32_t target) {
        this->push(0x38edceu, this->gp[esi]);
        this->gp[esi] = channel;
        this->gp[ecx] = ebp_off(-8);
        this->call_routed(route, 0x38edd4u, 0x38edd9u, target);
    }

    void stop_dma_and_lower(std::uint32_t mmio_addr, std::uint32_t lower_target) {
        this->gp[ecx] = ebp_off(-8);
        this->at(0x38ede5u);
        stop_action(this->s, 0x38ede5u, mmio_addr, 1u, 0u);
        if (this->trace) this->trace->events.push_back({1, 0x38ede5u, mmio_addr, 1u, 0u});
        this->call_routed(route, 0x38edecu, 0x38edf1u, lower_target);
    }

    void loaded(Access a, std::uint32_t, std::uint32_t value) {
        if (a == Access::channel_index_read || a == Access::dma_offset_read) {
            this->gp[eax] = value;
        }
    }

    void stored(Access, std::uint32_t, std::uint32_t) {}

    void finish() {
        this->gp[esi] = this->pop(0x38edf1u);
        this->gp[esp] = this->gp[ebp];
        this->gp[ebp] = this->pop(0x38edf2u);
        this->ret(0x38edf3u, 0u);
        this->publish(0x38edf3u);
    }

    void run() {
        Memory<Adapter> memory{*this};
        const auto outcome = logic::sound_ac97_channel_dma_stop::run(memory, *this, this->gp[ecx]);
        this->reached(unsigned(outcome));
    }
};

template<class State, class Reference, class Route, class StopAction>
bool bridge(State &s, Reference reference, Route route, StopAction stop_action) {
    return run_owner(s, 0x38edc5u, 0x38edf3u, reference_mode(), verify_mode(), coverage(), summary(), reference,
        [&](State &v, std::uint32_t *c, Trace<State> *t) {
            return Adapter<State, Route, StopAction>(v, c, t, route, stop_action);
        });
}
} // namespace halo2::native_sound_ac97_channel_dma_stop_detail
