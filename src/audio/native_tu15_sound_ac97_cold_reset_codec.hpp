#pragma once
// Boundary adapter for AC97 codec cold reset, 38ED2C
// (native_tu15_sound_ac97_cold_reset_codec_systems.hpp).
// ABI: cdecl() -> eax=1 ready / 0 timeout, indirect call *(41B7B8), RET 0.
// HALO2_REFERENCE_SOUND_AC97_COLD_RESET_CODEC=1 restores translated body.
// HALO2_VERIFY_SOUND_AC97_COLD_RESET_CODEC=1 verifies against reference.
#include "audio/native_tu15_sound_ac97_cold_reset_codec_systems.hpp"
#include "gameplay/native_tu15_small_queries_common.hpp"

namespace halo2::native_sound_ac97_cold_reset_codec_detail {
using native_object_tick_detail::Trace;
using namespace native_object_tick_detail::boundary;
using native_small_queries_detail::flag;
using native_small_queries_detail::VerifySummary;
using native_small_queries_detail::run_owner;
namespace logic = halo2::native_sound_ac97_cold_reset_codec;
using Access = logic::sound_ac97_cold_reset_codec::Access;
using Outcome = logic::sound_ac97_cold_reset_codec::Outcome;

inline bool reference_mode() { static const bool v = flag("HALO2_REFERENCE_SOUND_AC97_COLD_RESET_CODEC"); return v; }
inline bool verify_mode() { static const bool v = flag("HALO2_VERIFY_SOUND_AC97_COLD_RESET_CODEC"); return v; }
enum Branch : unsigned {
    ready_immediate_no_writes, ready_after_set_cold_reset, ready_after_clear_shutdown,
    ready_after_both_writes, ready_after_poll, timed_out, branch_count,
};
static_assert(unsigned(Outcome::timed_out) + 1u == Branch::branch_count);
inline std::atomic<std::uint64_t> &coverage() { static std::atomic<std::uint64_t> v{0}; return v; }
inline VerifySummary &summary() { static VerifySummary v{"Sound AC97 cold reset codec"}; return v; }

inline constexpr std::uint32_t sites[]{0x38ed2cu, 0x38ed43u, 0x38ed4fu, 0x38ed6au, 0x38ed64u};
static_assert(sizeof(sites) / sizeof(sites[0]) == unsigned(Access::stall_fn_r) + 1u);

template<class State, class Route>
struct Adapter : Port<State> {
    Route &route;
    Adapter(State &s, std::uint32_t *c, Trace<State> *t, Route &r) : Port<State>(s, c, t, {}), route(r) {}

    std::uint32_t instruction(Access a, std::uint32_t) const { return sites[unsigned(a)]; }
    void loaded(Access a, std::uint32_t, std::uint32_t v) {
        if (a == Access::ctrl_r) this->gp[eax] = v;
    }
    void stored(Access, std::uint32_t, std::uint32_t) {}

    bool prolog_and_test_cold(std::uint32_t ctrl) {
        this->push(0x38ed31u, this->gp[ebx]);
        this->gp[ebx] = this->flags.logic(this->gp[ebx] ^ this->gp[ebx], 4);
        this->push(0x38ed34u, this->gp[esi]);
        this->gp[ebx] = this->flags.increment(this->gp[ebx], 4, false);
        this->flags.logic((ctrl & 0xffu) & 2u, 1);
        this->push(0x38ed38u, this->gp[edi]);
        this->gp[edi] = logic::kMaxPolls;
        return this->flags.zf;
    }
    std::uint32_t set_cold_bit(std::uint32_t ctrl) {
        this->gp[eax] = this->flags.logic(ctrl | 2u, 4);
        return this->gp[eax];
    }
    bool test_shutdown_bit(std::uint32_t ctrl) {
        this->flags.logic((ctrl & 0xffu) & 8u, 1);
        return !this->flags.zf;
    }
    std::uint32_t clear_shutdown_bits(std::uint32_t ctrl) {
        this->gp[eax] = this->flags.logic(ctrl & 0xfffffff3u, 4);
        return this->gp[eax];
    }
    void init_ready_mask() { this->gp[esi] = logic::kPrimaryCodecReadyBit; }
    bool is_codec_ready(std::uint32_t status) {
        this->flags.logic(status & this->gp[esi], 4);
        return !this->flags.zf;
    }
    bool step_budget() {
        this->gp[eax] = this->gp[edi];
        this->gp[edi] = this->flags.increment(this->gp[edi], 4, true);
        this->flags.logic(this->gp[eax] & this->gp[eax], 4);
        return !this->flags.zf;
    }
    void push_stall_arg() { this->push(0x38ed62u, logic::kStallMicroseconds); }
    void call_stall(std::uint32_t fn) { this->call_routed(route, 0x38ed64u, 0x38ed6au, fn); }
    void mark_timeout() { this->gp[ebx] = this->flags.logic(this->gp[ebx] ^ this->gp[ebx], 4); }
    void finish() {
        this->gp[edi] = this->pop(0x38ed76u);
        this->gp[esi] = this->pop(0x38ed77u);
        this->gp[eax] = this->gp[ebx];
        this->gp[ebx] = this->pop(0x38ed7au);
        this->ret(0x38ed7bu, 0u);
        this->publish(0x38ed7bu);
    }
    void run() {
        Memory<Adapter> memory{*this};
        this->reached(unsigned(logic::sound_ac97_cold_reset_codec::run(memory, *this)));
    }
};

template<class State, class Reference, class Route>
bool bridge(State &s, Reference reference, Route route) {
    return run_owner(s, 0x38ed2cu, 0x38ed7bu, reference_mode(), verify_mode(), coverage(), summary(), reference,
        [&](State &v, std::uint32_t *c, Trace<State> *t) { return Adapter<State, Route>(v, c, t, route); });
}
} // namespace halo2::native_sound_ac97_cold_reset_codec_detail
