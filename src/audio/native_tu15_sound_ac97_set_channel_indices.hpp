#pragma once
// Boundary adapter for AC97 channel descriptor index programmer, 38EDF4
// (native_tu15_sound_ac97_set_channel_indices_systems.hpp).
// ABI: thiscall(ecx=channel, start, count, write_civ, write_lvi) -> void, RET 16.
// HALO2_REFERENCE_SOUND_AC97_SET_CHANNEL_INDICES=1 restores translated body.
// HALO2_VERIFY_SOUND_AC97_SET_CHANNEL_INDICES=1 verifies against reference.
#include "audio/native_tu15_sound_ac97_set_channel_indices_systems.hpp"
#include "gameplay/native_tu15_small_queries_common.hpp"

namespace halo2::native_sound_ac97_set_channel_indices_detail {
using native_object_tick_detail::Trace;
using namespace native_object_tick_detail::boundary;
using native_small_queries_detail::flag;
using native_small_queries_detail::VerifySummary;
using native_small_queries_detail::run_owner;
namespace logic = halo2::native_sound_ac97_set_channel_indices;
using Access = logic::sound_ac97_set_channel_indices::Access;
using Outcome = logic::sound_ac97_set_channel_indices::Outcome;

inline bool reference_mode() { static const bool v = flag("HALO2_REFERENCE_SOUND_AC97_SET_CHANNEL_INDICES"); return v; }
inline bool verify_mode() { static const bool v = flag("HALO2_VERIFY_SOUND_AC97_SET_CHANNEL_INDICES"); return v; }
enum Branch : unsigned {
    zero_count_no_mmio, masked_ring_both_mmio, modulo_ring_civ_only, modulo_ring_lvi_only, branch_count,
};
static_assert(unsigned(Outcome::modulo_ring_lvi_only) + 1u == Branch::branch_count);
inline std::atomic<std::uint64_t> &coverage() { static std::atomic<std::uint64_t> v{0}; return v; }
inline VerifySummary &summary() { static VerifySummary v{"Sound AC97 set channel indices"}; return v; }

inline constexpr std::uint32_t sites[]{
    0x38edf9u, 0x38edf9u,
    0x38ee09u, 0x38ee0fu, 0x38ee14u, 0x38ee19u, 0x38ee2bu,
    0x38ee43u, 0x38ee49u, 0x38ee4bu, 0x38ee52u,
    0x38ee58u, 0x38ee5eu, 0x38ee60u, 0x38ee67u,
    0x38ee6du, 0x38ee73u, 0x38ee76u,
};
static_assert(sizeof(sites) / sizeof(sites[0]) == unsigned(Access::cache_count_w) + 1u);

template<class State, class Route>
struct Adapter : Port<State> {
    Route &route;
    Adapter(State &s, std::uint32_t *c, Trace<State> *t, Route &r) : Port<State>(s, c, t, {}), route(r) {}

    std::uint32_t instruction(Access a, std::uint32_t) const { return sites[unsigned(a)]; }
    void loaded(Access a, std::uint32_t, std::uint32_t v) {
        switch (a) {
        case Access::start_r: set_low_byte(this->gp[ebx], v); break;
        case Access::count_div_r: this->gp[edi] = v & 0xffu; break;
        case Access::civ_type_r: case Access::civ_off_r:
        case Access::lvi_type_r: case Access::lvi_off_r:
            this->gp[eax] = v; break;
        case Access::count_final_r: set_low_byte(this->gp[eax], v); break;
        default: break;
        }
    }
    void stored(Access, std::uint32_t, std::uint32_t) {}

    std::uint32_t prolog_frame() {
        this->push(0x38edf4u, this->gp[Register::ebp]);
        this->gp[Register::ebp] = this->gp[esp];
        this->push(0x38edf7u, this->gp[ecx]);
        this->push(0x38edf8u, this->gp[ecx]);
        return this->gp[Register::ebp];
    }
    std::uint32_t zero_with_and(std::uint32_t v) { return this->flags.logic(v & 0u, 4); }
    std::uint32_t prolog_lock() {
        this->push(0x38edfdu, this->gp[ebx]);
        this->push(0x38edfeu, this->gp[esi]);
        this->gp[esi] = this->gp[ecx];
        this->gp[ecx] = this->gp[Register::ebp] - 8u;
        this->call_routed(route, 0x38ee04u, 0x38ee09u, logic::kLockAcquireTarget);
        return this->gp[esi];
    }
    bool check_count_zero(std::uint8_t cnt) {
        this->flags.minus(cnt, 0u, 1);
        return this->flags.zf;
    }
    void zero_civ_lvi() {
        set_low_byte(this->gp[ebx], this->flags.logic(low_byte(this->gp[ebx]) ^ low_byte(this->gp[ebx]), 1));
        set_low_byte(this->gp[ecx], this->flags.logic(low_byte(this->gp[ecx]) ^ low_byte(this->gp[ecx]), 1));
    }
    std::uint8_t compute_raw_lvi(std::uint8_t civ, std::uint8_t cnt) {
        set_low_byte(this->gp[ecx], civ);
        std::uint32_t cl = this->flags.plus(civ, cnt, 1);
        cl = this->flags.increment(cl, 1, true);
        set_low_byte(this->gp[ecx], cl);
        return std::uint8_t(cl);
    }
    bool check_power_of_two_ring(std::uint8_t fl) {
        this->flags.logic(std::uint32_t(fl) & 1u, 1);
        return !this->flags.zf;
    }
    void mask_civ_lvi(std::uint8_t &civ, std::uint8_t &lvi) {
        civ = std::uint8_t(this->flags.logic(civ & 0x1fu, 1));
        set_low_byte(this->gp[ebx], civ);
        lvi = std::uint8_t(this->flags.logic(lvi & 0x1fu, 1));
        set_low_byte(this->gp[ecx], lvi);
    }
    void prep_modulo(std::uint8_t civ) {
        this->gp[eax] = civ;
        this->push(0x38ee2au, this->gp[edi]);
    }
    void modulo_civ_lvi(std::uint8_t &civ, std::uint8_t &lvi, std::uint8_t divisor) {
        const std::uint32_t d = divisor;
        const std::uint32_t rem1 = std::uint32_t(civ) % d;
        this->gp[eax] = lvi;
        set_low_byte(this->gp[ebx], rem1);
        civ = std::uint8_t(rem1);
        const std::uint32_t q2 = std::uint32_t(lvi) / d;
        const std::uint32_t rem2 = std::uint32_t(lvi) % d;
        this->gp[eax] = q2;
        this->gp[edx] = rem2;
        this->gp[edi] = this->pop(0x38ee3au);
        set_low_byte(this->gp[ecx], rem2);
        lvi = std::uint8_t(rem2);
    }
    bool check_nonzero32(std::uint32_t v) {
        this->flags.minus(v, 0u, 4);
        return !this->flags.zf;
    }
    void prep_unlock() { this->gp[ecx] = this->gp[Register::ebp] - 8u; }
    void unlock_and_return() {
        this->call_routed(route, 0x38ee79u, 0x38ee7eu, logic::kLockReleaseTarget);
        this->gp[esi] = this->pop(0x38ee7eu);
        this->gp[ebx] = this->pop(0x38ee7fu);
        this->gp[esp] = this->gp[Register::ebp];
        this->gp[Register::ebp] = this->pop(0x38ee80u);
        this->ret(0x38ee81u, 16u);
        this->publish(0x38ee81u);
    }
    void run() {
        Memory<Adapter> memory{*this};
        this->reached(unsigned(logic::sound_ac97_set_channel_indices::run(memory, *this)));
    }
};

template<class State, class Reference, class Route>
bool bridge(State &s, Reference reference, Route route) {
    return run_owner(s, 0x38edf4u, 0x38ee81u, reference_mode(), verify_mode(), coverage(), summary(), reference,
        [&](State &v, std::uint32_t *c, Trace<State> *t) { return Adapter<State, Route>(v, c, t, route); });
}
} // namespace halo2::native_sound_ac97_set_channel_indices_detail
