#pragma once
// Boundary adapter for AC97 codec semaphore wait, 38ECFF
// (native_tu15_sound_ac97_wait_codec_ready_systems.hpp).
// ABI: cdecl() -> eax=1 ready / 0 timeout, indirect call *(41B7B8), RET 0.
// HALO2_REFERENCE_SOUND_AC97_WAIT_CODEC_READY=1 restores translated body.
// HALO2_VERIFY_SOUND_AC97_WAIT_CODEC_READY=1 verifies against reference.
#include "audio/native_tu15_sound_ac97_wait_codec_ready_systems.hpp"
#include "gameplay/native_tu15_small_queries_common.hpp"

namespace halo2::native_sound_ac97_wait_codec_ready_detail {
using native_object_tick_detail::Trace;
using namespace native_object_tick_detail::boundary;
using native_small_queries_detail::flag;
using native_small_queries_detail::VerifySummary;
using native_small_queries_detail::run_owner;
namespace logic = halo2::native_sound_ac97_wait_codec_ready;
using Access = logic::sound_ac97_wait_codec_ready::Access;
using Outcome = logic::sound_ac97_wait_codec_ready::Outcome;

inline bool reference_mode() { static const bool v = flag("HALO2_REFERENCE_SOUND_AC97_WAIT_CODEC_READY"); return v; }
inline bool verify_mode() { static const bool v = flag("HALO2_VERIFY_SOUND_AC97_WAIT_CODEC_READY"); return v; }
enum Branch : unsigned { ready_immediately, ready_after_poll, timed_out, branch_count };
static_assert(unsigned(Outcome::timed_out) + 1u == Branch::branch_count);
inline std::atomic<std::uint64_t> &coverage() { static std::atomic<std::uint64_t> v{0}; return v; }
inline VerifySummary &summary() { static VerifySummary v{"Sound AC97 wait codec ready"}; return v; }

inline constexpr std::uint32_t sites[]{0x38ed1au, 0x38ed14u};
static_assert(sizeof(sites) / sizeof(sites[0]) == unsigned(Access::stall_fn_r) + 1u);

template<class State, class Route>
struct Adapter : Port<State> {
    Route &route;
    Adapter(State &s, std::uint32_t *c, Trace<State> *t, Route &r) : Port<State>(s, c, t, {}), route(r) {}

    std::uint32_t instruction(Access a, std::uint32_t) const { return sites[unsigned(a)]; }
    void loaded(Access, std::uint32_t, std::uint32_t) {}
    void stored(Access, std::uint32_t, std::uint32_t) {}

    void prolog() {
        this->push(0x38ecffu, this->gp[esi]);
        this->push(0x38ed00u, this->gp[edi]);
        this->gp[edi] = this->flags.logic(this->gp[edi] ^ this->gp[edi], 4);
        this->gp[esi] = logic::kMaxPolls;
        this->gp[edi] = this->flags.increment(this->gp[edi], 4, false);
    }
    bool is_ready(std::uint8_t sem) {
        this->flags.logic(std::uint32_t(sem) & 1u, 1);
        return this->flags.zf;
    }
    bool step_budget() {
        this->gp[eax] = this->gp[esi];
        this->gp[esi] = this->flags.increment(this->gp[esi], 4, true);
        this->flags.logic(this->gp[eax] & this->gp[eax], 4);
        return !this->flags.zf;
    }
    void push_stall_arg() { this->push(0x38ed12u, logic::kStallMicroseconds); }
    void call_stall(std::uint32_t fn) { this->call_routed(route, 0x38ed14u, 0x38ed1au, fn); }
    void mark_timeout() { this->gp[edi] = this->flags.logic(this->gp[edi] ^ this->gp[edi], 4); }
    void finish() {
        this->gp[eax] = this->gp[edi];
        this->gp[edi] = this->pop(0x38ed29u);
        this->gp[esi] = this->pop(0x38ed2au);
        this->ret(0x38ed2bu, 0u);
        this->publish(0x38ed2bu);
    }
    void run() {
        Memory<Adapter> memory{*this};
        this->reached(unsigned(logic::sound_ac97_wait_codec_ready::run(memory, *this)));
    }
};

template<class State, class Reference, class Route>
bool bridge(State &s, Reference reference, Route route) {
    return run_owner(s, 0x38ecffu, 0x38ed2bu, reference_mode(), verify_mode(), coverage(), summary(), reference,
        [&](State &v, std::uint32_t *c, Trace<State> *t) { return Adapter<State, Route>(v, c, t, route); });
}
} // namespace halo2::native_sound_ac97_wait_codec_ready_detail
