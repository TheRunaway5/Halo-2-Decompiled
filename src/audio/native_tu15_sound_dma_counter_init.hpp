#pragma once
// Boundary adapter for sound DMA allocation counter reset, 387BB5
// (native_tu15_sound_dma_counter_init_systems.hpp).
// ABI: void () (RET 0).
// HALO2_REFERENCE_SOUND_DMA_COUNTER_INIT=1 restores the translated body.
// HALO2_VERIFY_SOUND_DMA_COUNTER_INIT=1 records the native run and replays
// the unmodified translated body against it.
#include "audio/native_tu15_sound_dma_counter_init_systems.hpp"
#include "gameplay/native_tu15_small_queries_common.hpp"

namespace halo2::native_sound_dma_counter_init_detail {
using native_object_tick_detail::Trace;
using namespace native_object_tick_detail::boundary;
using native_small_queries_detail::flag;
using native_small_queries_detail::VerifySummary;
using native_small_queries_detail::run_owner;
namespace logic = halo2::native_sound_dma_counter_init;
using Access = logic::sound_dma_counter_init::Access;
using Outcome = logic::sound_dma_counter_init::Outcome;

inline bool reference_mode() { static const bool v = flag("HALO2_REFERENCE_SOUND_DMA_COUNTER_INIT"); return v; }
inline bool verify_mode() { static const bool v = flag("HALO2_VERIFY_SOUND_DMA_COUNTER_INIT"); return v; }
enum Branch : unsigned { initialized, branch_count };
static_assert(unsigned(Outcome::initialized) == Branch::initialized);
inline std::atomic<std::uint64_t> &coverage() { static std::atomic<std::uint64_t> v{0}; return v; }
inline VerifySummary &summary() { static VerifySummary v{"Sound DMA counter init"}; return v; }

template<class State> struct Adapter : Port<State> {
    Adapter(State &s, std::uint32_t *c, Trace<State> *t) : Port<State>(s, c, t, {}) {}

    std::uint32_t instruction(Access, std::uint32_t) { return 0x387bb5u; }

    void return_done() {
        this->ret(0x387bbfu, 0u);
        this->publish(0x387bbfu);
    }

    void loaded(Access, std::uint32_t, std::uint32_t) {}
    void stored(Access, std::uint32_t, std::uint32_t) {}

    void run() {
        Memory<Adapter> memory{*this};
        const auto outcome = logic::sound_dma_counter_init::run(memory, *this);
        this->reached(unsigned(outcome));
    }
};

template<class State, class Reference>
bool bridge(State &s, Reference reference) {
    return run_owner(s, 0x387bb5u, 0x387bbfu, reference_mode(), verify_mode(), coverage(), summary(), reference,
        [&](State &v, std::uint32_t *c, Trace<State> *t) { return Adapter<State>(v, c, t); });
}
} // namespace halo2::native_sound_dma_counter_init_detail
