#pragma once
// Boundary adapter for DirectSound static voice counter pointer init, 38A993
// (native_tu15_sound_sdk_init_voice_counter_systems.hpp).
// ABI: void -> void (stores 0x390bccu to [0x39134cu]), RET 0.
#include "audio/native_tu15_sound_sdk_init_voice_counter_systems.hpp"
#include "gameplay/native_tu15_small_queries_common.hpp"

namespace halo2::native_sound_sdk_init_voice_counter_detail {
using native_object_tick_detail::Trace;
using namespace native_object_tick_detail::boundary;
using native_small_queries_detail::flag;
using native_small_queries_detail::VerifySummary;
using native_small_queries_detail::run_owner;
namespace logic = halo2::native_sound_sdk_init_voice_counter;
using Access = logic::sound_sdk_init_voice_counter::Access;
using Outcome = logic::sound_sdk_init_voice_counter::Outcome;

inline bool reference_mode() { static const bool v = flag("HALO2_REFERENCE_SOUND_SDK_INIT_VOICE_COUNTER"); return v; }
inline bool verify_mode() { static const bool v = flag("HALO2_VERIFY_SOUND_SDK_INIT_VOICE_COUNTER"); return v; }
enum Branch : unsigned { initialized, branch_count };
static_assert(unsigned(Outcome::initialized) + 1u == Branch::branch_count);
inline std::atomic<std::uint64_t> &coverage() { static std::atomic<std::uint64_t> v{0}; return v; }
inline VerifySummary &summary() { static VerifySummary v{"Sound SDK voice counter pointer"}; return v; }

inline constexpr std::uint32_t sites[]{0x38a993u};
static_assert(sizeof(sites) / sizeof(sites[0]) == unsigned(Access::counter_ptr_w) + 1u);

template<class State>
struct Adapter : Port<State> {
    Adapter(State &s, std::uint32_t *c, Trace<State> *t)
        : Port<State>(s, c, t, {}) {}

    std::uint32_t instruction(Access a, std::uint32_t) const { return sites[unsigned(a)]; }
    void loaded(Access, std::uint32_t, std::uint32_t) {}
    void stored(Access, std::uint32_t, std::uint32_t) {}

    void finish() {
        this->ret(0x38a99du, 0u);
        this->publish(0x38a99du);
    }

    void run() {
        Memory<Adapter> memory{*this};
        const auto outcome = logic::sound_sdk_init_voice_counter::run(memory, *this);
        this->reached(unsigned(outcome));
    }
};

template<class State, class Reference>
bool bridge(State &s, Reference reference) {
    return run_owner(s, 0x38a993u, 0x38a99du, reference_mode(), verify_mode(), coverage(), summary(), reference,
        [&](State &v, std::uint32_t *c, Trace<State> *t) { return Adapter<State>(v, c, t); });
}
} // namespace halo2::native_sound_sdk_init_voice_counter_detail
