#pragma once
// Boundary adapter for AC97 DSP manager state pointer getter, 38F5EF
// (native_tu15_sound_ac97_get_dsp_state_systems.hpp).
// ABI: thiscall(ecx=mgr) -> eax=state_ptr, RET 0.
// HALO2_REFERENCE_SOUND_AC97_GET_DSP_STATE=1 restores translated body.
// HALO2_VERIFY_SOUND_AC97_GET_DSP_STATE=1 verifies against reference.
#include "audio/native_tu15_sound_ac97_get_dsp_state_systems.hpp"
#include "gameplay/native_tu15_small_queries_common.hpp"

namespace halo2::native_sound_ac97_get_dsp_state_detail {
using native_object_tick_detail::Trace;
using namespace native_object_tick_detail::boundary;
using native_small_queries_detail::flag;
using native_small_queries_detail::VerifySummary;
using native_small_queries_detail::run_owner;
namespace logic = halo2::native_sound_ac97_get_dsp_state;
using Access = logic::sound_ac97_get_dsp_state::Access;
using Outcome = logic::sound_ac97_get_dsp_state::Outcome;

inline bool reference_mode() { static const bool v = flag("HALO2_REFERENCE_SOUND_AC97_GET_DSP_STATE"); return v; }
inline bool verify_mode() { static const bool v = flag("HALO2_VERIFY_SOUND_AC97_GET_DSP_STATE"); return v; }
enum Branch : unsigned { loaded, branch_count };
static_assert(unsigned(Outcome::loaded) + 1u == Branch::branch_count);
inline std::atomic<std::uint64_t> &coverage() { static std::atomic<std::uint64_t> v{0}; return v; }
inline VerifySummary &summary() { static VerifySummary v{"Sound AC97 get DSP state"}; return v; }

template<class State>
struct Adapter : Port<State> {
    Adapter(State &s, std::uint32_t *c, Trace<State> *t) : Port<State>(s, c, t, {}) {}
    std::uint32_t instruction(Access, std::uint32_t) const { return 0x38f5efu; }
    std::uint32_t entry_mgr() const { return this->gp[ecx]; }
    void loaded(Access, std::uint32_t, std::uint32_t v) { this->gp[eax] = v; }
    void stored(Access, std::uint32_t, std::uint32_t) {}
    void finish() { this->ret(0x38f5f2u, 0u); this->publish(0x38f5f2u); }
    void run() {
        Memory<Adapter> memory{*this};
        this->reached(unsigned(logic::sound_ac97_get_dsp_state::run(memory, *this)));
    }
};

template<class State, class Reference>
bool bridge(State &s, Reference reference) {
    return run_owner(s, 0x38f5efu, 0x38f5f2u, reference_mode(), verify_mode(), coverage(), summary(), reference,
        [&](State &v, std::uint32_t *c, Trace<State> *t) { return Adapter<State>(v, c, t); });
}
} // namespace halo2::native_sound_ac97_get_dsp_state_detail
