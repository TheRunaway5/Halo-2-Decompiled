#pragma once
// Boundary adapter for DirectSound AC97 global instance pointer bind, 38ECF7
// (native_tu15_sound_sdk_bind_ac97_global_systems.hpp).
// ABI: thiscall (ECX = ac97) -> ac97* (writes [0x391200] = ac97), RET 0.
#include "audio/native_tu15_sound_sdk_bind_ac97_global_systems.hpp"
#include "gameplay/native_tu15_small_queries_common.hpp"

namespace halo2::native_sound_sdk_bind_ac97_global_detail {
using native_object_tick_detail::Trace;
using namespace native_object_tick_detail::boundary;
using native_small_queries_detail::flag;
using native_small_queries_detail::VerifySummary;
using native_small_queries_detail::run_owner;
namespace logic = halo2::native_sound_sdk_bind_ac97_global;
using Access = logic::sound_sdk_bind_ac97_global::Access;
using Outcome = logic::sound_sdk_bind_ac97_global::Outcome;

inline bool reference_mode() { static const bool v = flag("HALO2_REFERENCE_SOUND_SDK_BIND_AC97_GLOBAL"); return v; }
inline bool verify_mode() { static const bool v = flag("HALO2_VERIFY_SOUND_SDK_BIND_AC97_GLOBAL"); return v; }
enum Branch : unsigned { bound, branch_count };
static_assert(unsigned(Outcome::bound) + 1u == Branch::branch_count);
inline std::atomic<std::uint64_t> &coverage() { static std::atomic<std::uint64_t> v{0}; return v; }
inline VerifySummary &summary() { static VerifySummary v{"Sound SDK bind AC97 global"}; return v; }

inline constexpr std::uint32_t sites[]{0x38ecf9u};
static_assert(sizeof(sites) / sizeof(sites[0]) == unsigned(Access::global_ptr_w) + 1u);

template<class State>
struct Adapter : Port<State> {
    Adapter(State &s, std::uint32_t *c, Trace<State> *t)
        : Port<State>(s, c, t, {}) {}

    std::uint32_t instruction(Access a, std::uint32_t) const { return sites[unsigned(a)]; }
    void loaded(Access, std::uint32_t, std::uint32_t) {}
    void stored(Access, std::uint32_t, std::uint32_t) {}

    std::uint32_t capture_this() { this->gp[eax] = this->gp[ecx]; return this->gp[eax]; }
    void finish() {
        this->ret(0x38ecfeu, 0u);
        this->publish(0x38ecfeu);
    }

    void run() {
        Memory<Adapter> memory{*this};
        const auto outcome = logic::sound_sdk_bind_ac97_global::run(memory, *this);
        this->reached(unsigned(outcome));
    }
};

template<class State, class Reference>
bool bridge(State &s, Reference reference) {
    return run_owner(s, 0x38ecf7u, 0x38ecfeu, reference_mode(), verify_mode(), coverage(), summary(), reference,
        [&](State &v, std::uint32_t *c, Trace<State> *t) { return Adapter<State>(v, c, t); });
}
} // namespace halo2::native_sound_sdk_bind_ac97_global_detail
