#pragma once
// Boundary adapter for DirectSound APU scratch size query, 38F53E
// (native_tu15_sound_apu_scratch_size_systems.hpp).
// ABI: EAX = 0xF458 (RET 0).
// HALO2_REFERENCE_SOUND_APU_SCRATCH_SIZE=1 restores the translated body.
// HALO2_VERIFY_SOUND_APU_SCRATCH_SIZE=1 records the native run and replays
// the unmodified translated body against it.
#include "audio/native_tu15_sound_apu_scratch_size_systems.hpp"
#include "gameplay/native_tu15_small_queries_common.hpp"

namespace halo2::native_sound_apu_scratch_size_detail {
using native_object_tick_detail::Trace;
using namespace native_object_tick_detail::boundary;
using native_small_queries_detail::flag;
using native_small_queries_detail::VerifySummary;
using native_small_queries_detail::run_owner;
namespace logic = halo2::native_sound_apu_scratch_size;
using Access = logic::sound_apu_scratch_size::Access;
using Outcome = logic::sound_apu_scratch_size::Outcome;

inline bool reference_mode() { static const bool v = flag("HALO2_REFERENCE_SOUND_APU_SCRATCH_SIZE"); return v; }
inline bool verify_mode() { static const bool v = flag("HALO2_VERIFY_SOUND_APU_SCRATCH_SIZE"); return v; }
enum Branch : unsigned { returned_size, branch_count };
static_assert(unsigned(Outcome::returned_size) == Branch::returned_size);
inline std::atomic<std::uint64_t> &coverage() { static std::atomic<std::uint64_t> v{0}; return v; }
inline VerifySummary &summary() { static VerifySummary v{"Sound APU scratch size"}; return v; }

template<class State> struct Adapter : Port<State> {
    Adapter(State &s, std::uint32_t *c, Trace<State> *t) : Port<State>(s, c, t, {}) {}

    std::uint32_t instruction(Access, std::uint32_t) const { return 0x38f53eu; }

    void finish(std::uint32_t size) {
        this->gp[eax] = size;
        this->ret(0x38f543u, 0u);
        this->publish(0x38f543u);
    }

    void loaded(Access, std::uint32_t, std::uint32_t) {}
    void stored(Access, std::uint32_t, std::uint32_t) {}

    void run() {
        Memory<Adapter> memory{*this};
        const auto outcome = logic::sound_apu_scratch_size::run(memory, *this);
        this->reached(unsigned(outcome));
    }
};

template<class State, class Reference>
bool bridge(State &s, Reference reference) {
    return run_owner(s, 0x38f53eu, 0x38f543u, reference_mode(), verify_mode(), coverage(), summary(), reference,
        [](State &v, std::uint32_t *c, Trace<State> *t) { return Adapter<State>(v, c, t); });
}
} // namespace halo2::native_sound_apu_scratch_size_detail
