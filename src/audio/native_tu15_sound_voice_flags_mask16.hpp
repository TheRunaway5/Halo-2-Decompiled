#pragma once
// Boundary adapter for sound voice 16-bit flag mask helper, 38C5CA
// (native_tu15_sound_voice_flags_mask16_systems.hpp).
// ABI: ECX = word_ptr, DX = mask -> [ECX] &= DX, RET 0.
// HALO2_REFERENCE_SOUND_VOICE_FLAGS_MASK16=1 restores the translated body.
// HALO2_VERIFY_SOUND_VOICE_FLAGS_MASK16=1 records the native run and replays
// the unmodified translated body against it.
#include "audio/native_tu15_sound_voice_flags_mask16_systems.hpp"
#include "gameplay/native_tu15_small_queries_common.hpp"

namespace halo2::native_sound_voice_flags_mask16_detail {
using native_object_tick_detail::Trace;
using namespace native_object_tick_detail::boundary;
using native_small_queries_detail::flag;
using native_small_queries_detail::VerifySummary;
using native_small_queries_detail::run_owner;
namespace logic = halo2::native_sound_voice_flags_mask16;
using Outcome = logic::sound_voice_flags_mask16::Outcome;

inline bool reference_mode() { static const bool v = flag("HALO2_REFERENCE_SOUND_VOICE_FLAGS_MASK16"); return v; }
inline bool verify_mode() { static const bool v = flag("HALO2_VERIFY_SOUND_VOICE_FLAGS_MASK16"); return v; }
enum Branch : unsigned {
    masked,
    branch_count,
};
static_assert(unsigned(Outcome::masked) + 1u == Branch::branch_count);
inline std::atomic<std::uint64_t> &coverage() { static std::atomic<std::uint64_t> v{0}; return v; }
inline VerifySummary &summary() { static VerifySummary v{"Sound voice flags mask16"}; return v; }

template<class State> struct Adapter : Port<State> {
    Adapter(State &s, std::uint32_t *c, Trace<State> *t) : Port<State>(s, c, t, {}) {}

    void rmw_and16(std::uint32_t width) {
        this->at(0x38c5cau);
        const std::uint32_t cur = this->read(0x38c5cau, this->gp[ecx], width);
        const std::uint32_t res = this->flags.logic(cur & (this->gp[edx] & 0xffffu), width);
        this->store(0x38c5cau, this->gp[ecx], width, res);
    }
    void finish() {
        this->ret(0x38c5cdu, 0u);
        this->publish(0x38c5cdu);
    }

    void run() {
        const auto outcome = logic::sound_voice_flags_mask16::run(*this);
        this->reached(unsigned(outcome));
    }
};

template<class State, class Reference>
bool bridge(State &s, Reference reference) {
    return run_owner(s, 0x38c5cau, 0x38c5cdu, reference_mode(), verify_mode(), coverage(), summary(), reference,
        [&](State &v, std::uint32_t *c, Trace<State> *t) { return Adapter<State>(v, c, t); });
}
} // namespace halo2::native_sound_voice_flags_mask16_detail
