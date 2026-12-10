#pragma once
// Boundary adapter for observer target cycler, 247090
// (native_tu15_observer_cycle_target_systems.hpp).
// ABI: ESI = ObserverStateLayout* -> void (RET 0).
// Direct calls: run_246e90, run_246f30.
// HALO2_REFERENCE_OBSERVER_CYCLE_TARGET=1 restores the translated body.
// HALO2_VERIFY_OBSERVER_CYCLE_TARGET=1 records the native run and replays
// the unmodified translated body against it.
#include "gameplay/native_tu15_small_queries_common.hpp"
#include "gameplay/units/native_tu15_observer_cycle_target_systems.hpp"
#include <bit>
#include <xmmintrin.h>

namespace halo2::native_observer_cycle_target_detail {
using native_object_tick_detail::Trace;
using namespace native_object_tick_detail::boundary;
using native_small_queries_detail::flag;
using native_small_queries_detail::VerifySummary;
using native_small_queries_detail::run_owner;
namespace logic = halo2::native_observer_cycle_target;
using Access = logic::observer_cycle_target::Access;
using Outcome = logic::observer_cycle_target::Outcome;

inline bool reference_mode() { static const bool v = flag("HALO2_REFERENCE_OBSERVER_CYCLE_TARGET"); return v; }
inline bool verify_mode() { static const bool v = flag("HALO2_VERIFY_OBSERVER_CYCLE_TARGET"); return v; }
enum Branch : unsigned {
    mp_engine_active_switched,
    mp_no_engine_kept_or_none,
    sp_teammate_switched,
    sp_kept_or_none,
    branch_count,
};
static_assert(unsigned(Outcome::sp_kept_or_none) == Branch::sp_kept_or_none);
inline std::atomic<std::uint64_t> &coverage() { static std::atomic<std::uint64_t> v{0}; return v; }
inline VerifySummary &summary() { static VerifySummary v{"Observer cycle target"}; return v; }

inline __m128 scalar(std::uint32_t bits) { return _mm_set_ss(std::bit_cast<float>(bits)); }
inline std::uint32_t bits(__m128 v) { return std::bit_cast<std::uint32_t>(_mm_cvtss_f32(v)); }

inline constexpr std::uint32_t sites[]{
    0x247092u, 0x247098u, 0x2470a4u, 0x2470aau, 0x2470b0u, 0x2470bdu,
    0x2470c7u, 0x2470d0u, 0x2470d3u, 0x2470d7u, 0x2470dbu, 0x2470e9u,
    0x2470eeu, 0x2470f4u, 0x247102u, 0x247106u, 0x247109u, 0x247118u,
    0x24711du, 0x247120u, 0x247124u, 0x24712cu, 0x247134u,
};
static_assert(sizeof(sites) / sizeof(sites[0]) == unsigned(Access::switch_timer_write) + 1u);

template<class State, class HasMateChild, class NextPlrChild>
struct Adapter : Port<State> {
    HasMateChild &has_mate_child;
    NextPlrChild &next_plr_child;
    Adapter(State &s, std::uint32_t *c, Trace<State> *t, HasMateChild &hm, NextPlrChild &np)
        : Port<State>(s, c, t, {}), has_mate_child(hm), next_plr_child(np) {}

    std::uint32_t instruction(Access a, std::uint32_t) const { return sites[unsigned(a)]; }
    std::uint32_t esp_off(std::uint32_t off) const { return this->gp[esp] + off; }
    std::uint32_t al_val() const { return this->gp[eax] & 0xffu; }
    std::uint32_t xmm0_bits() const { return bits(this->s.xmm[0]); }

    void prologue_push_ecx_ebx() {
        this->push(0x247090u, this->gp[ecx]);
        this->push(0x247091u, this->gp[ebx]);
    }

    bool push_edi_and_is_mp(std::uint32_t mode) {
        auto &gp = this->gp;
        this->push(0x24709bu, gp[edi]);
        gp[edi] = this->flags.logic(gp[edi] | logic::invalid_datum, 4);
        this->flags.minus(mode, logic::game_mode_multiplayer, 4);
        return this->flags.zf;
    }

    bool zero_al_and_test_engine(std::uint32_t entry) {
        const std::uint32_t al = this->flags.logic((this->gp[eax] & 0xffu) ^ (this->gp[eax] & 0xffu), 1);
        set_low_byte(this->gp[eax], al);
        this->flags.logic(entry & entry, 4);
        return !this->flags.zf;
    }

    void mask_team_flag_bit0(std::uint32_t raw) {
        const std::uint32_t al = this->flags.logic((raw & 0xffu) & 1u, 1);
        set_low_byte(this->gp[eax], al);
    }

    void call_has_teammate(std::uint32_t owner_p) {
        this->push(0x2470cau, owner_p);
        this->call(0x2470cbu, 0x2470d0u, logic::has_teammate_target, has_mate_child);
    }

    std::uint32_t call_next_player(std::uint32_t flag_dw, std::uint32_t cur_spec, std::uint32_t owner_p) {
        this->push(0x2470deu, flag_dw);
        this->push(0x2470dfu, cur_spec);
        this->push(0x2470e0u, owner_p);
        this->call(0x2470e1u, 0x2470e6u, logic::next_player_target, next_plr_child);
        return this->gp[eax];
    }

    bool is_valid_datum(std::uint32_t d) {
        this->flags.minus(d, logic::invalid_datum, 4);
        return !this->flags.zf;
    }

    std::uint32_t scale_player_datum(std::uint32_t p) {
        auto &gp = this->gp;
        gp[eax] = this->flags.logic(p & 0xffffu, 4);
        gp[eax] = this->flags.product(gp[eax], logic::player_record_stride);
        return gp[eax];
    }

    bool cmp_unit_same(std::uint32_t new_unit, std::uint32_t old_unit) {
        this->flags.minus(new_unit, old_unit, 4);
        return this->flags.zf;
    }

    bool cmp_mp_and_pop_edi_ebx(std::uint32_t tail_mode) {
        this->flags.minus(tail_mode, logic::game_mode_multiplayer, 4);
        this->gp[edi] = this->pop(0x247128u);
        this->gp[ebx] = this->pop(0x247129u);
        return this->flags.zf;
    }

    void finish() {
        this->gp[ecx] = this->pop(0x247139u);
        this->ret(0x24713au, 0u);
        this->publish(0x24713au);
    }

    void loaded(Access a, std::uint32_t, std::uint32_t v) {
        using enum Access;
        if (a == game_options_ptr_read) this->gp[ebx] = v;
        else if (a == game_mode_init_read || a == sp_owner_player_read || a == owner_player_call_read) this->gp[eax] = v;
        else if (a == engine_globals_read || a == engine_entry_read || a == local_team_flag_read || a == players_array_read) this->gp[ecx] = v;
        else if (a == engine_index_read || a == spectate_player_read || a == players_data_read) this->gp[edx] = v;
        else if (a == mp_team_flags_read) set_low_byte(this->gp[eax], v);
        else if (a == new_player_unit_read) this->gp[edi] = v;
        else if (a == sp_timer_read || a == mp_timer_read) this->s.xmm[0] = scalar(v);
    }

    void stored(Access, std::uint32_t, std::uint32_t) {}

    void run() {
        Memory<Adapter> memory{*this};
        const auto outcome = logic::observer_cycle_target::run(memory, *this, this->gp[esi]);
        this->reached(unsigned(outcome));
    }
};

template<class State, class Reference, class HasMateChild, class NextPlrChild>
bool bridge(State &s, Reference reference, HasMateChild has_mate_child, NextPlrChild next_plr_child) {
    return run_owner(s, 0x247090u, 0x24713au, reference_mode(), verify_mode(), coverage(), summary(), reference,
        [&](State &v, std::uint32_t *c, Trace<State> *t) {
            return Adapter<State, HasMateChild, NextPlrChild>(v, c, t, has_mate_child, next_plr_child);
        });
}
} // namespace halo2::native_observer_cycle_target_detail
