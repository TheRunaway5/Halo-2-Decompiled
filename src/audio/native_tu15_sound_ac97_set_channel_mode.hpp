#pragma once
// Boundary adapter for AC97 SPDIF channel mode setter, 38EE84
// (native_tu15_sound_ac97_set_channel_mode_systems.hpp).
// ABI: thiscall(ecx=channel, mode) -> void, RET 4.
// HALO2_REFERENCE_SOUND_AC97_SET_CHANNEL_MODE=1 restores translated body.
// HALO2_VERIFY_SOUND_AC97_SET_CHANNEL_MODE=1 verifies against reference.
#include "audio/native_tu15_sound_ac97_set_channel_mode_systems.hpp"
#include "gameplay/native_tu15_small_queries_common.hpp"

namespace halo2::native_sound_ac97_set_channel_mode_detail {
using native_object_tick_detail::Trace;
using namespace native_object_tick_detail::boundary;
using native_small_queries_detail::flag;
using native_small_queries_detail::VerifySummary;
using native_small_queries_detail::run_owner;
namespace logic = halo2::native_sound_ac97_set_channel_mode;
using Access = logic::sound_ac97_set_channel_mode::Access;
using Outcome = logic::sound_ac97_set_channel_mode::Outcome;

inline bool reference_mode() { static const bool v = flag("HALO2_REFERENCE_SOUND_AC97_SET_CHANNEL_MODE"); return v; }
inline bool verify_mode() { static const bool v = flag("HALO2_VERIFY_SOUND_AC97_SET_CHANNEL_MODE"); return v; }
enum Branch : unsigned { channel_not_spdif, channel_spdif_updated, branch_count };
static_assert(unsigned(Outcome::channel_spdif_updated) + 1u == Branch::branch_count);
inline std::atomic<std::uint64_t> &coverage() { static std::atomic<std::uint64_t> v{0}; return v; }
inline VerifySummary &summary() { static VerifySummary v{"Sound AC97 set channel mode"}; return v; }

inline constexpr std::uint32_t sites[]{0x38ee89u, 0x38ee89u, 0x38ee98u, 0x38ee9du, 0x38eea0u, 0x38eea3u};
static_assert(sizeof(sites) / sizeof(sites[0]) == unsigned(Access::mmio_w) + 1u);

template<class State, class Route>
struct Adapter : Port<State> {
    Route &route;
    Adapter(State &s, std::uint32_t *c, Trace<State> *t, Route &r) : Port<State>(s, c, t, {}), route(r) {}

    std::uint32_t instruction(Access a, std::uint32_t) const { return sites[unsigned(a)]; }
    void loaded(Access a, std::uint32_t, std::uint32_t v) {
        if (a == Access::mode_arg_r) this->gp[eax] = v;
    }
    void stored(Access, std::uint32_t, std::uint32_t) {}

    std::uint32_t prolog_frame() {
        this->push(0x38ee84u, this->gp[Register::ebp]);
        this->gp[Register::ebp] = this->gp[esp];
        this->push(0x38ee87u, this->gp[ecx]);
        this->push(0x38ee88u, this->gp[ecx]);
        return this->gp[Register::ebp];
    }
    std::uint32_t zero_with_and(std::uint32_t v) { return this->flags.logic(v & 0u, 4); }
    std::uint32_t prolog_lock() {
        this->push(0x38ee8du, this->gp[esi]);
        this->gp[esi] = this->gp[ecx];
        this->gp[ecx] = this->gp[Register::ebp] - 8u;
        this->call_routed(route, 0x38ee93u, 0x38ee98u, logic::kLockAcquireTarget);
        return this->gp[esi];
    }
    bool is_spdif(std::uint32_t ctype) {
        this->flags.minus(ctype, 1u, 4);
        return this->flags.zf;
    }
    void unlock_and_return() {
        this->gp[ecx] = this->gp[Register::ebp] - 8u;
        this->call_routed(route, 0x38eeabu, 0x38eeb0u, logic::kLockReleaseTarget);
        this->gp[esi] = this->pop(0x38eeb0u);
        this->gp[esp] = this->gp[Register::ebp];
        this->gp[Register::ebp] = this->pop(0x38eeb1u);
        this->ret(0x38eeb2u, 4u);
        this->publish(0x38eeb2u);
    }
    void run() {
        Memory<Adapter> memory{*this};
        this->reached(unsigned(logic::sound_ac97_set_channel_mode::run(memory, *this)));
    }
};

template<class State, class Reference, class Route>
bool bridge(State &s, Reference reference, Route route) {
    return run_owner(s, 0x38ee84u, 0x38eeb2u, reference_mode(), verify_mode(), coverage(), summary(), reference,
        [&](State &v, std::uint32_t *c, Trace<State> *t) { return Adapter<State, Route>(v, c, t, route); });
}
} // namespace halo2::native_sound_ac97_set_channel_mode_detail
