#pragma once
// Boundary adapter for geometry cache pressure flush pass, 130F90
// (native_tu15_geom_cache_pressure_flush_systems.hpp).
// ABI: void -> checks campaign cache pressure, optionally notifies HUD, flushes cache, RET 0.
// HALO2_REFERENCE_GEOM_CACHE_PRESSURE_FLUSH=1 restores the translated body.
// HALO2_VERIFY_GEOM_CACHE_PRESSURE_FLUSH=1 records the native run and replays
// the unmodified translated body against it.
#include "rendering/native_tu15_geom_cache_pressure_flush_systems.hpp"
#include "gameplay/native_tu15_small_queries_common.hpp"
#include <bit>
#include <xmmintrin.h>

namespace halo2::native_geom_cache_pressure_flush_detail {
using native_object_tick_detail::Trace;
using namespace native_object_tick_detail::boundary;
using native_small_queries_detail::flag;
using native_small_queries_detail::VerifySummary;
using native_small_queries_detail::run_owner;
namespace logic = halo2::native_geom_cache_pressure_flush;
using Access = logic::geom_cache_pressure_flush::Access;
using Outcome = logic::geom_cache_pressure_flush::Outcome;

inline bool reference_mode() { static const bool v = flag("HALO2_REFERENCE_GEOM_CACHE_PRESSURE_FLUSH"); return v; }
inline bool verify_mode() { static const bool v = flag("HALO2_VERIFY_GEOM_CACHE_PRESSURE_FLUSH"); return v; }
enum Branch : unsigned {
    feature_disabled,
    no_pressure_flag,
    cooldown_active,
    cinematic_active,
    game_option_inactive,
    not_campaign_mode,
    difficulty_blocked,
    interval_too_short,
    reclaimable_sufficient,
    flushed_without_notice,
    flushed_with_notice_no_string,
    flushed_with_notice_and_string,
    branch_count,
};
static_assert(unsigned(Outcome::flushed_with_notice_and_string) + 1u == Branch::branch_count);
inline std::atomic<std::uint64_t> &coverage() { static std::atomic<std::uint64_t> v{0}; return v; }
inline VerifySummary &summary() { static VerifySummary v{"Geom cache pressure flush"}; return v; }

inline constexpr std::uint32_t sites[]{
    0x130f90u, 0x130fa3u, 0x130fb0u, 0x130fbdu, 0x130fc6u,
    0x130fdeu, 0x130fe3u, 0x131009u, 0x131022u, 0x131028u,
    0x13103fu, 0x131050u, 0x131056u, 0x131060u, 0x131070u,
    0x131082u, 0x131089u, 0x131092u, 0x1310bdu, 0x1310c7u,
    0x1310d1u, 0x1310dau,
};
static_assert(sizeof(sites) / sizeof(sites[0]) == unsigned(Access::clear_pressure_pending_write) + 1u);

template<class State, class Route, class OptChild, class DiffChild, class ReclaimChild, class FlushChild>
struct Adapter : Port<State> {
    Route &route;
    OptChild &opt_child;
    DiffChild &diff_child;
    ReclaimChild &reclaim_child;
    FlushChild &flush_child;
    Adapter(State &s, std::uint32_t *c, Trace<State> *t, Route &r,
            OptChild &oc, DiffChild &dc, ReclaimChild &rc, FlushChild &fc)
        : Port<State>(s, c, t, {}), route(r), opt_child(oc), diff_child(dc), reclaim_child(rc), flush_child(fc) {}

    std::uint32_t instruction(Access a, std::uint32_t) const { return sites[unsigned(a)]; }
    std::uint32_t esp_val() const { return this->gp[esp]; }

    void alloc_stack_frame(std::uint32_t sz) {
        this->gp[esp] = this->flags.minus(this->gp[esp], sz, 4);
    }
    bool is_nonzero8(std::uint8_t v) {
        this->flags.logic(v & v, 1);
        return !this->flags.zf;
    }
    bool is_nonzero32(std::uint32_t v) {
        this->flags.logic(v & v, 4);
        return !this->flags.zf;
    }
    bool is_positive32(std::uint32_t v) {
        this->flags.logic(v & v, 4);
        return !this->flags.zf && (this->flags.sf == this->flags.of);
    }
    bool is_equal32(std::uint32_t a, std::uint32_t b) {
        this->flags.minus(a, b, 4);
        return this->flags.zf;
    }
    bool query_game_option(std::uint32_t target) {
        this->call(0x130fd1u, 0x130fd6u, target, opt_child);
        const std::uint8_t al = std::uint8_t(this->gp[eax] & 0xffu);
        this->flags.logic(al & al, 1);
        return !this->flags.zf;
    }
    bool push_edi_and_is_campaign(std::uint32_t mode, std::uint32_t want) {
        this->push(0x130fe6u, this->gp[edi]);
        this->gp[edi] = want;
        this->flags.minus(mode, this->gp[edi], 4);
        return this->flags.zf;
    }
    bool query_difficulty_blocked(std::uint32_t target) {
        this->call(0x130ff4u, 0x130ff9u, target, diff_child);
        const std::uint8_t al = std::uint8_t(this->gp[eax] & 0xffu);
        this->flags.logic(al & al, 1);
        return !this->flags.zf;
    }
    std::uint32_t push_ebp_and_query_ms(std::uint32_t target) {
        this->push(0x131001u, this->gp[ebp]);
        this->call_routed(route, 0x131002u, 0x131007u, target);
        this->gp[ebp] = this->gp[eax];
        return this->gp[ebp];
    }
    bool is_interval_short(std::uint32_t now_ms, std::uint32_t last_ms, std::uint32_t min_interval) {
        this->gp[ecx] = now_ms;
        this->gp[ecx] = this->flags.minus(this->gp[ecx], last_ms, 4);
        this->flags.minus(this->gp[ecx], min_interval, 4);
        return this->flags.cf;
    }
    void push_esi() {
        this->push(0x131027u, this->gp[esi]);
    }
    std::uint32_t query_reclaimable_bytes(std::uint32_t ctable, std::uint32_t age_window, std::uint32_t target) {
        this->push(0x13102bu, age_window);
        this->push(0x13102du, ctable);
        this->call(0x13102eu, 0x131033u, target, reclaim_child);
        return this->gp[eax];
    }
    void compute_reclaim_ratio(std::uint32_t total_bytes, std::uint32_t reclaim_bytes) {
        this->s.xmm[1] = _mm_cvtsi32_ss(this->s.xmm[1], std::bit_cast<std::int32_t>(total_bytes));
        this->s.xmm[0] = _mm_cvtsi32_ss(this->s.xmm[0], std::bit_cast<std::int32_t>(reclaim_bytes));
        this->s.xmm[0] = _mm_div_ss(this->s.xmm[0], this->s.xmm[1]);
    }
    bool is_reclaimable_sufficient(std::uint32_t thresh_bits) {
        this->s.xmm[1] = _mm_set_ss(std::bit_cast<float>(thresh_bits));
        this->flags.scalar_compare(this->s.xmm[1], this->s.xmm[0], false);
        return this->flags.cf || this->flags.zf;
    }
    bool is_mode_equal_edi(std::uint32_t mode) {
        this->flags.minus(mode, this->gp[edi], 4);
        return this->flags.zf;
    }
    void call_pre_notice_hook(std::uint32_t target) {
        this->call_routed(route, 0x13105bu, 0x131060u, target);
    }
    std::uint32_t init_local_player_scan(std::uint32_t pmap, std::uint32_t off) {
        this->gp[esi] = this->flags.logic(this->gp[esi] | 0xffffffffu, 4);
        this->gp[eax] = this->flags.logic(this->gp[eax] ^ this->gp[eax], 4);
        this->gp[ecx] = this->flags.plus(pmap, off, 4);
        return this->gp[ecx];
    }
    void select_current_local_player() {
        this->gp[esi] = this->gp[eax];
    }
    bool advance_local_player_scan(std::uint32_t max_players, std::uint32_t &slot_ptr) {
        this->gp[eax] = this->flags.increment(this->gp[eax], 4, false);
        this->gp[ecx] = this->flags.plus(this->gp[ecx], 4u, 4);
        slot_ptr = this->gp[ecx];
        this->flags.minus(this->gp[eax], max_players, 4);
        return this->flags.sf != this->flags.of;
    }
    void resolve_notice_string(std::uint32_t buf_off, std::uint32_t string_id, std::uint32_t target) {
        this->gp[ecx] = this->gp[esp] + buf_off;
        this->push(0x1310a1u, this->gp[ecx]);
        this->gp[edi] = string_id;
        this->call_routed(route, 0x1310a7u, 0x1310acu, target);
    }
    void post_hud_notice(std::uint32_t buf_off, std::uint32_t target) {
        this->gp[edx] = this->gp[esp] + buf_off;
        this->push(0x1310b0u, this->gp[edx]);
        this->gp[eax] = this->gp[esi];
        this->call_routed(route, 0x1310b3u, 0x1310b8u, target);
    }
    void flush_cache(std::uint32_t target) {
        this->call(0x1310b8u, 0x1310bdu, target, flush_child);
    }
    void pop_edi() {
        this->gp[edi] = this->pop(0x1310d9u);
    }
    void pop_ebp_edi() {
        this->gp[ebp] = this->pop(0x1310d8u);
        this->gp[edi] = this->pop(0x1310d9u);
    }
    void pop_esi_ebp_edi() {
        this->gp[esi] = this->pop(0x1310d7u);
        this->gp[ebp] = this->pop(0x1310d8u);
        this->gp[edi] = this->pop(0x1310d9u);
    }
    void finish_no_clear(std::uint32_t sz) {
        this->gp[esp] = this->flags.plus(this->gp[esp], sz, 4);
        this->ret(0x1310e7u, 0u);
        this->publish(0x1310e7u);
    }

    void loaded(Access a, std::uint32_t, std::uint32_t v) {
        using enum Access;
        switch (a) {
        case feature_enabled_read:
        case pressure_pending_read: this->gp[eax] = (this->gp[eax] & ~0xffu) | (v & 0xffu); break;
        case cooldown_frames_read:
        case cinematic_ptr_read:
        case game_mode_ptr_read:
        case last_flush_ms_read:
        case cache_table_ptr_read:
        case hud_globals_ptr_read:
        case hud_string_table_read: this->gp[eax] = v; break;
        case cinematic_active_read: this->gp[ecx] = (this->gp[ecx] & ~0xffu) | (v & 0xffu); break;
        case game_mode_read:
        case player_mapping_ptr_read: this->gp[ecx] = v; break;
        case cache_total_bytes_read: this->gp[esi] = v; break;
        case notice_mode_ptr_read: this->gp[edx] = v; break;
        default: break;
        }
    }
    void stored(Access, std::uint32_t, std::uint32_t) {}

    void run() {
        Memory<Adapter> memory{*this};
        const auto outcome = logic::geom_cache_pressure_flush::run(memory, *this);
        this->reached(unsigned(outcome));
    }
};

template<class State, class Reference, class Route, class OptChild, class DiffChild, class ReclaimChild, class FlushChild>
bool bridge(State &s, Reference reference, Route route, OptChild opt_child, DiffChild diff_child,
            ReclaimChild reclaim_child, FlushChild flush_child) {
    return run_owner(s, 0x130f90u, 0x1310e7u, reference_mode(), verify_mode(), coverage(), summary(), reference,
        [&](State &v, std::uint32_t *c, Trace<State> *t) {
            return Adapter<State, Route, OptChild, DiffChild, ReclaimChild, FlushChild>(
                v, c, t, route, opt_child, diff_child, reclaim_child, flush_child);
        });
}
} // namespace halo2::native_geom_cache_pressure_flush_detail
