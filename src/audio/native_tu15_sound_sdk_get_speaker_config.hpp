#pragma once
// Boundary adapter for Xbox audio speaker configuration read, 33C29D
// (native_tu15_sound_sdk_get_speaker_config_systems.hpp).
// ABI: void -> uint32 (dereferences [0x41B784]), RET 0.
#include "audio/native_tu15_sound_sdk_get_speaker_config_systems.hpp"
#include "gameplay/native_tu15_small_queries_common.hpp"

namespace halo2::native_sound_sdk_get_speaker_config_detail {
using native_object_tick_detail::Trace;
using namespace native_object_tick_detail::boundary;
using native_small_queries_detail::flag;
using native_small_queries_detail::VerifySummary;
using native_small_queries_detail::run_owner;
namespace logic = halo2::native_sound_sdk_get_speaker_config;
using Access = logic::sound_sdk_get_speaker_config::Access;
using Outcome = logic::sound_sdk_get_speaker_config::Outcome;

inline bool reference_mode() { static const bool v = flag("HALO2_REFERENCE_SOUND_SDK_GET_SPEAKER_CONFIG"); return v; }
inline bool verify_mode() { static const bool v = flag("HALO2_VERIFY_SOUND_SDK_GET_SPEAKER_CONFIG"); return v; }
enum Branch : unsigned { loaded, branch_count };
static_assert(unsigned(Outcome::loaded) + 1u == Branch::branch_count);
inline std::atomic<std::uint64_t> &coverage() { static std::atomic<std::uint64_t> v{0}; return v; }
inline VerifySummary &summary() { static VerifySummary v{"Sound SDK get speaker config"}; return v; }

inline constexpr std::uint32_t sites[]{0x33c29du, 0x33c2a2u};
static_assert(sizeof(sites) / sizeof(sites[0]) == unsigned(Access::config_val_r) + 1u);

template<class State>
struct ObservedRead : Port<State, true, false> {
    using Base = Port<State, true, false>;

    explicit ObservedRead(State &s) : Base(s, nullptr, nullptr, {}) {}

    std::uint32_t load32(Access access, std::uint32_t address) {
        this->at(sites[unsigned(access)]);
        if (access == Access::config_val_r) address = this->gp[eax];
        const auto value = physics_step_detail::r(this->s.memory, address, 4);
        this->gp[eax] = value;
        return value;
    }

    void finish() { this->ret(0x33c2a4u, 0u); }
};

template<class State>
void read_boot_mode(State &s) {
    ObservedRead<State> port{s};
    (void)logic::sound_sdk_get_speaker_config::run(port, port);
}

template<class State>
struct Adapter : Port<State> {
    Adapter(State &s, std::uint32_t *c, Trace<State> *t)
        : Port<State>(s, c, t, {}) {}

    std::uint32_t instruction(Access a, std::uint32_t) const { return sites[unsigned(a)]; }
    void loaded(Access, std::uint32_t, std::uint32_t v) { this->gp[eax] = v; }
    void stored(Access, std::uint32_t, std::uint32_t) {}

    void finish() {
        this->ret(0x33c2a4u, 0u);
        this->publish(0x33c2a4u);
    }

    void run() {
        Memory<Adapter> memory{*this};
        const auto outcome = logic::sound_sdk_get_speaker_config::run(memory, *this);
        this->reached(unsigned(outcome));
    }
};

template<class State, class Reference>
bool bridge(State &s, Reference reference) {
    return run_owner(s, 0x33c29du, 0x33c2a4u, reference_mode(), verify_mode(), coverage(), summary(), reference,
        [&](State &v, std::uint32_t *c, Trace<State> *t) { return Adapter<State>(v, c, t); });
}
} // namespace halo2::native_sound_sdk_get_speaker_config_detail
