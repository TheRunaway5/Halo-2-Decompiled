#pragma once
// Boundary adapter for DirectSound voice format configuration, 386905
// (native_tu15_sound_frontend_dpc_set_format_systems.hpp).
// ABI: thiscall (ECX = voice, [ESP+4] = wave_fmt, [ESP+8] = apply_bins) -> uint32 bins_applied, RET 8.
#include "audio/native_tu15_sound_frontend_dpc_set_format_systems.hpp"
#include "gameplay/native_tu15_small_queries_common.hpp"

namespace halo2::native_sound_frontend_dpc_set_format_detail {
using native_object_tick_detail::Trace;
using namespace native_object_tick_detail::boundary;
using native_small_queries_detail::flag;
using native_small_queries_detail::VerifySummary;
using native_small_queries_detail::run_owner;
namespace logic = halo2::native_sound_frontend_dpc_set_format;
using Access = logic::sound_frontend_dpc_set_format::Access;
using Outcome = logic::sound_frontend_dpc_set_format::Outcome;

inline bool reference_mode() { static const bool v = flag("HALO2_REFERENCE_SOUND_FRONTEND_DPC_SET_FORMAT"); return v; }
inline bool verify_mode() { static const bool v = flag("HALO2_VERIFY_SOUND_FRONTEND_DPC_SET_FORMAT"); return v; }
enum Branch : unsigned { kept_mix_bins, applied_channel_mask_bins, branch_count };
static_assert(unsigned(Outcome::applied_channel_mask_bins) + 1u == Branch::branch_count);
inline std::atomic<std::uint64_t> &coverage() { static std::atomic<std::uint64_t> v{0}; return v; }
inline VerifySummary &summary() { static VerifySummary v{"Sound frontend DPC set format"}; return v; }

inline constexpr std::uint32_t sites[]{
    0x38690eu, 0x386924u, 0x38692du, 0x386935u, 0x386938u, 0x38693bu, 0x38694eu,
    0x386950u, 0x386953u, 0x386957u, 0x386962u, 0x386962u, 0x386977u, 0x386980u,
};
static_assert(sizeof(sites) / sizeof(sites[0]) == unsigned(Access::pitch_w) + 1u);

template<class State, class Route>
struct Adapter : Port<State> {
    Route &route;
    Adapter(State &s, std::uint32_t *c, Trace<State> *t, Route &r)
        : Port<State>(s, c, t, {}), route(r) {}

    std::uint32_t instruction(Access a, std::uint32_t) const { return sites[unsigned(a)]; }
    void loaded(Access a, std::uint32_t, std::uint32_t v) {
        if (a == Access::local_count_cond_r || a == Access::local_count_vol_r) this->gp[eax] = v;
        else if (a == Access::pair_bin_reload_r) this->gp[ecx] = v;
    }
    void stored(Access, std::uint32_t, std::uint32_t) {}

    std::uint32_t prolog_frame() {
        this->push(0x386905u, this->gp[ebp]);
        this->gp[ebp] = this->gp[esp];
        this->gp[esp] = this->flags.minus(this->gp[esp], 0x48u, 4);
        this->push(0x38690bu, this->gp[ebx]);
        this->push(0x38690cu, this->gp[esi]);
        this->push(0x38690du, this->gp[edi]);
        return this->gp[ebp];
    }
    std::uint32_t capture_voice_and_push_unpack(std::uint32_t fmt_arg) {
        this->push(0x38690eu, fmt_arg);
        this->gp[esi] = this->gp[ecx];
        this->gp[eax] = this->gp[esi] + 0xcu;
        this->push(0x386916u, this->gp[eax]);
        this->gp[ebx] = this->flags.logic(this->gp[ebx] ^ this->gp[ebx], 4);
        return this->gp[esi];
    }
    std::uint32_t call_unpack_format() {
        this->call_routed(route, 0x386919u, 0x38691eu, logic::kUnpackWaveFormatTarget);
        this->gp[edi] = this->gp[eax];
        return this->gp[edi];
    }
    bool compare_zero(std::uint32_t v) {
        this->flags.minus(v, this->gp[ebx], 4);
        return this->flags.zf;
    }
    bool test_mask32(std::uint32_t v, std::uint32_t mask) {
        this->flags.logic(v & mask, 4);
        return this->flags.zf;
    }
    std::uint32_t init_entries_base(std::uint32_t ebp_val) {
        this->gp[eax] = ebp_val + 0xffffffb8u;
        return this->gp[eax];
    }
    bool below_eight(std::uint32_t idx) {
        this->flags.minus(idx, logic::kMaxAutoMixBins, 4);
        return this->flags.cf;
    }
    std::uint32_t call_mask_to_bin(std::uint32_t mask, std::uint32_t pair_addr) {
        this->gp[ecx] = mask;
        this->gp[edx] = pair_addr;
        this->call_routed(route, 0x386949u, 0x38694eu, logic::kMaskToSpeakerBinTarget);
        return this->gp[eax];
    }
    std::uint32_t clear_mask_bit(std::uint32_t mask, std::uint32_t bit) {
        this->gp[eax] = this->flags.logic(this->gp[eax] ^ this->gp[eax], 4);
        this->gp[eax] = this->flags.increment(this->gp[eax], 4, false);
        this->gp[eax] = this->flags.shift(this->gp[eax], bit & 0xffu, 4);
        this->gp[eax] = ~this->gp[eax];
        this->gp[edi] = this->flags.logic(mask & this->gp[eax], 4);
        return this->gp[edi];
    }
    std::uint32_t inc_count(std::uint32_t cur) {
        return this->flags.increment(cur, 4, false);
    }
    void call_set_mix_bins(std::uint32_t desc_addr, std::uint32_t voice) {
        this->gp[eax] = desc_addr;
        this->push(0x38696cu, desc_addr);
        this->gp[ecx] = voice;
        this->call_routed(route, 0x38696fu, 0x386974u, logic::kSetMixBinsTarget);
        this->gp[ebx] = this->flags.logic(this->gp[ebx] ^ this->gp[ebx], 4);
        this->gp[ebx] = this->flags.increment(this->gp[ebx], 4, false);
    }
    std::uint32_t call_hz_to_pitch_and_pop_edi(std::uint32_t rate) {
        this->push(0x386977u, rate);
        this->call_routed(route, 0x38697au, 0x38697fu, logic::kHzToPitchTarget);
        this->gp[edi] = this->pop(0x38697fu);
        return this->gp[eax];
    }
    void finish() {
        this->gp[esi] = this->pop(0x386983u);
        this->gp[eax] = this->gp[ebx];
        this->gp[ebx] = this->pop(0x386986u);
        this->gp[esp] = this->gp[ebp];
        this->gp[ebp] = this->pop(0x386987u);
        this->ret(0x386988u, 8u);
        this->publish(0x386988u);
    }

    void run() {
        Memory<Adapter> memory{*this};
        const auto outcome = logic::sound_frontend_dpc_set_format::run(memory, *this);
        this->reached(unsigned(outcome));
    }
};

template<class State, class Reference, class Route>
bool bridge(State &s, Reference reference, Route route) {
    return run_owner(s, 0x386905u, 0x386988u, reference_mode(), verify_mode(), coverage(), summary(), reference,
        [&](State &v, std::uint32_t *c, Trace<State> *t) { return Adapter<State, Route>(v, c, t, route); });
}
} // namespace halo2::native_sound_frontend_dpc_set_format_detail
