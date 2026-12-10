#pragma once
// Boundary adapter for DirectSound root API object constructor, 384212
// (native_tu15_sound_sdk_construct_directsound_systems.hpp).
// ABI: thiscall (ECX = obj) -> obj*, RET 0.
#include "audio/native_tu15_sound_sdk_construct_directsound_systems.hpp"
#include "gameplay/native_tu15_small_queries_common.hpp"

namespace halo2::native_sound_sdk_construct_directsound_detail {
using native_object_tick_detail::Trace;
using namespace native_object_tick_detail::boundary;
using native_small_queries_detail::flag;
using native_small_queries_detail::VerifySummary;
using native_small_queries_detail::run_owner;
namespace logic = halo2::native_sound_sdk_construct_directsound;
using Access = logic::sound_sdk_construct_directsound::Access;
using Outcome = logic::sound_sdk_construct_directsound::Outcome;

inline bool reference_mode() { static const bool v = flag("HALO2_REFERENCE_SOUND_SDK_CONSTRUCT_DIRECTSOUND"); return v; }
inline bool verify_mode() { static const bool v = flag("HALO2_VERIFY_SOUND_SDK_CONSTRUCT_DIRECTSOUND"); return v; }
enum Branch : unsigned { constructed, branch_count };
static_assert(unsigned(Outcome::constructed) + 1u == Branch::branch_count);
inline std::atomic<std::uint64_t> &coverage() { static std::atomic<std::uint64_t> v{0}; return v; }
inline VerifySummary &summary() { static VerifySummary v{"Sound SDK construct DirectSound"}; return v; }

inline constexpr std::uint32_t sites[]{0x384217u, 0x38421eu, 0x384224u, 0x384229u, 0x38422cu};
static_assert(sizeof(sites) / sizeof(sites[0]) == unsigned(Access::list_flink_w) + 1u);

template<class State>
struct Adapter : Port<State> {
    Adapter(State &s, std::uint32_t *c, Trace<State> *t)
        : Port<State>(s, c, t, {}) {}

    std::uint32_t instruction(Access a, std::uint32_t) const { return sites[unsigned(a)]; }
    void loaded(Access, std::uint32_t, std::uint32_t) {}
    void stored(Access, std::uint32_t, std::uint32_t) {}

    std::uint32_t capture_this() {
        this->gp[eax] = this->gp[ecx];
        this->gp[ecx] = this->gp[eax] + 0x10u;
        return this->gp[eax];
    }
    void finish() {
        this->ret(0x38422eu, 0u);
        this->publish(0x38422eu);
    }

    void run() {
        Memory<Adapter> memory{*this};
        const auto outcome = logic::sound_sdk_construct_directsound::run(memory, *this);
        this->reached(unsigned(outcome));
    }
};

template<class State, class Reference>
bool bridge(State &s, Reference reference) {
    return run_owner(s, 0x384212u, 0x38422eu, reference_mode(), verify_mode(), coverage(), summary(), reference,
        [&](State &v, std::uint32_t *c, Trace<State> *t) { return Adapter<State>(v, c, t); });
}
} // namespace halo2::native_sound_sdk_construct_directsound_detail
