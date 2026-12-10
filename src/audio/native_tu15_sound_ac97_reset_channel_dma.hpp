#pragma once
// Boundary adapter for AC97 channel DMA reset, 38EFEA
// (native_tu15_sound_ac97_reset_channel_dma_systems.hpp).
// ABI: thiscall(ecx=channel) -> void, direct child 38EDF4, RET 0.
// HALO2_REFERENCE_SOUND_AC97_RESET_CHANNEL_DMA=1 restores translated body.
// HALO2_VERIFY_SOUND_AC97_RESET_CHANNEL_DMA=1 verifies against reference.
#include "audio/native_tu15_sound_ac97_reset_channel_dma_systems.hpp"
#include "gameplay/native_tu15_small_queries_common.hpp"

namespace halo2::native_sound_ac97_reset_channel_dma_detail {
using native_object_tick_detail::Trace;
using namespace native_object_tick_detail::boundary;
using native_small_queries_detail::flag;
using native_small_queries_detail::VerifySummary;
using native_small_queries_detail::run_owner;
namespace logic = halo2::native_sound_ac97_reset_channel_dma;
using Access = logic::sound_ac97_reset_channel_dma::Access;
using Outcome = logic::sound_ac97_reset_channel_dma::Outcome;

inline bool reference_mode() { static const bool v = flag("HALO2_REFERENCE_SOUND_AC97_RESET_CHANNEL_DMA"); return v; }
inline bool verify_mode() { static const bool v = flag("HALO2_VERIFY_SOUND_AC97_RESET_CHANNEL_DMA"); return v; }
enum Branch : unsigned { reset_analog_channel, reset_spdif_channel, branch_count };
static_assert(unsigned(Outcome::reset_spdif_channel) + 1u == Branch::branch_count);
inline std::atomic<std::uint64_t> &coverage() { static std::atomic<std::uint64_t> v{0}; return v; }
inline VerifySummary &summary() { static VerifySummary v{"Sound AC97 reset channel DMA"}; return v; }

inline constexpr std::uint32_t sites[]{
    0x38efefu, 0x38efefu,
    0x38effeu, 0x38f000u, 0x38f007u,
    0x38f00eu, 0x38f010u, 0x38f017u,
    0x38f024u, 0x38f027u,
    0x38f02du, 0x38f032u, 0x38f035u,
    0x38f03cu, 0x38f048u,
};
static_assert(sizeof(sites) / sizeof(sites[0]) == unsigned(Access::civ_r) + 1u);

template<class State, class Route, class CSetIndices>
struct Adapter : Port<State> {
    Route &route;
    CSetIndices &c_set_indices;
    Adapter(State &s, std::uint32_t *c, Trace<State> *t, Route &r, CSetIndices &csi)
        : Port<State>(s, c, t, {}), route(r), c_set_indices(csi) {}

    std::uint32_t instruction(Access a, std::uint32_t) const { return sites[unsigned(a)]; }
    void loaded(Access a, std::uint32_t, std::uint32_t v) {
        switch (a) {
        case Access::type1_r: case Access::off1_r: case Access::type2_r:
        case Access::off2_r: case Access::spdif_mode_r:
            this->gp[eax] = v; break;
        case Access::mmio_cr_r: set_low_byte(this->gp[ecx], v); break;
        case Access::prd_phys_r: this->gp[ecx] = v; break;
        case Access::count_r: case Access::civ_r: set_low_byte(this->gp[eax], v); break;
        default: break;
        }
    }
    void stored(Access, std::uint32_t, std::uint32_t) {}

    std::uint32_t prolog_frame() {
        this->push(0x38efeau, this->gp[Register::ebp]);
        this->gp[Register::ebp] = this->gp[esp];
        this->push(0x38efedu, this->gp[ecx]);
        this->push(0x38efeeu, this->gp[ecx]);
        return this->gp[Register::ebp];
    }
    std::uint32_t zero_with_and(std::uint32_t v) { return this->flags.logic(v & 0u, 4); }
    std::uint32_t prolog_lock() {
        this->push(0x38eff3u, this->gp[esi]);
        this->gp[esi] = this->gp[ecx];
        this->gp[ecx] = this->gp[Register::ebp] - 8u;
        this->call_routed(route, 0x38eff9u, 0x38effeu, logic::kLockAcquireTarget);
        return this->gp[esi];
    }
    void wait_reset_clear(std::uint8_t cr) {
        const std::uint32_t cl = this->flags.logic(std::uint32_t(cr) & 2u, 1);
        set_low_byte(this->gp[ecx], cl);
        do {
            this->flags.logic(low_byte(this->gp[ecx]) & low_byte(this->gp[ecx]), 1);
        } while (!this->flags.zf);
    }
    bool is_spdif(std::uint32_t ctype) {
        this->flags.minus(ctype, 1u, 4);
        return this->flags.zf;
    }
    void zero_eax() { this->gp[eax] = this->flags.logic(this->gp[eax] ^ this->gp[eax], 4); }
    void push_set_indices_args1(std::uint32_t ch) {
        this->push(0x38f03fu, 1u);
        this->push(0x38f041u, 1u);
        this->gp[ecx] = ch;
        this->push(0x38f045u, this->gp[eax]);
        this->gp[eax] = this->flags.logic(this->gp[eax] ^ this->gp[eax], 4);
    }
    void call_set_indices() {
        this->push(0x38f04bu, this->gp[eax]);
        this->call(0x38f04cu, 0x38f051u, logic::kSetIndicesTarget, c_set_indices);
    }
    void unlock_and_return() {
        this->gp[ecx] = this->gp[Register::ebp] - 8u;
        this->call_routed(route, 0x38f054u, 0x38f059u, logic::kLockReleaseTarget);
        this->gp[esi] = this->pop(0x38f059u);
        this->gp[esp] = this->gp[Register::ebp];
        this->gp[Register::ebp] = this->pop(0x38f05au);
        this->ret(0x38f05bu, 0u);
        this->publish(0x38f05bu);
    }
    void run() {
        Memory<Adapter> memory{*this};
        this->reached(unsigned(logic::sound_ac97_reset_channel_dma::run(memory, *this)));
    }
};

template<class State, class Reference, class Route, class CSetIndices>
bool bridge(State &s, Reference reference, Route route, CSetIndices c_set_indices) {
    return run_owner(s, 0x38efeau, 0x38f05bu, reference_mode(), verify_mode(), coverage(), summary(), reference,
        [&](State &v, std::uint32_t *c, Trace<State> *t) {
            return Adapter<State, Route, CSetIndices>(v, c, t, route, c_set_indices);
        });
}
} // namespace halo2::native_sound_ac97_reset_channel_dma_detail
