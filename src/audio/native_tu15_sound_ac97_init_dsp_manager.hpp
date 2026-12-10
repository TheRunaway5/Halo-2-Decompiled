#pragma once
// Boundary adapter for AC97 DSP manager constructor, 38F5E2
// (native_tu15_sound_ac97_init_dsp_manager_systems.hpp).
// ABI: thiscall(ecx=mgr) -> eax=mgr, RET 0.
// HALO2_REFERENCE_SOUND_AC97_INIT_DSP_MANAGER=1 restores translated body.
// HALO2_VERIFY_SOUND_AC97_INIT_DSP_MANAGER=1 verifies against reference.
#include "audio/native_tu15_sound_ac97_init_dsp_manager_systems.hpp"
#include "gameplay/native_tu15_small_queries_common.hpp"

namespace halo2::native_sound_ac97_init_dsp_manager_detail {
using native_object_tick_detail::Trace;
using namespace native_object_tick_detail::boundary;
using native_small_queries_detail::flag;
using native_small_queries_detail::VerifySummary;
using native_small_queries_detail::run_owner;
namespace logic = halo2::native_sound_ac97_init_dsp_manager;
using Access = logic::sound_ac97_init_dsp_manager::Access;
using Outcome = logic::sound_ac97_init_dsp_manager::Outcome;

inline bool reference_mode() { static const bool v = flag("HALO2_REFERENCE_SOUND_AC97_INIT_DSP_MANAGER"); return v; }
inline bool verify_mode() { static const bool v = flag("HALO2_VERIFY_SOUND_AC97_INIT_DSP_MANAGER"); return v; }
enum Branch : unsigned { initialized, branch_count };
static_assert(unsigned(Outcome::initialized) + 1u == Branch::branch_count);
inline std::atomic<std::uint64_t> &coverage() { static std::atomic<std::uint64_t> v{0}; return v; }
inline VerifySummary &summary() { static VerifySummary v{"Sound AC97 init DSP manager"}; return v; }

inline constexpr std::uint32_t sites[]{0x38f5e6u, 0x38f5e9u, 0x38f5ebu};
static_assert(sizeof(sites) / sizeof(sites[0]) == unsigned(Access::state_w) + 1u);

template<class State>
struct Adapter : Port<State> {
    Adapter(State &s, std::uint32_t *c, Trace<State> *t) : Port<State>(s, c, t, {}) {}
    std::uint32_t instruction(Access a, std::uint32_t) const { return sites[unsigned(a)]; }
    void loaded(Access, std::uint32_t, std::uint32_t) {}
    void stored(Access, std::uint32_t, std::uint32_t) {}
    std::uint32_t prolog() {
        this->gp[eax] = this->gp[ecx];
        this->gp[ecx] = this->flags.logic(this->gp[ecx] ^ this->gp[ecx], 4);
        return this->gp[eax];
    }
    void finish() { this->ret(0x38f5eeu, 0u); this->publish(0x38f5eeu); }
    void run() {
        Memory<Adapter> memory{*this};
        this->reached(unsigned(logic::sound_ac97_init_dsp_manager::run(memory, *this)));
    }
};

template<class State, class Reference>
bool bridge(State &s, Reference reference) {
    return run_owner(s, 0x38f5e2u, 0x38f5eeu, reference_mode(), verify_mode(), coverage(), summary(), reference,
        [&](State &v, std::uint32_t *c, Trace<State> *t) { return Adapter<State>(v, c, t); });
}
} // namespace halo2::native_sound_ac97_init_dsp_manager_detail
