#pragma once
// Boundary adapter for geometry cache per-frame advance pass, 130890
// (native_tu15_geom_cache_frame_advance_systems.hpp).
// ABI: void -> advances cache frame age, drains pending loads, tail-calls 130F90, RET 0.
// HALO2_REFERENCE_GEOM_CACHE_FRAME_ADVANCE=1 restores the translated body.
// HALO2_VERIFY_GEOM_CACHE_FRAME_ADVANCE=1 records the native run and replays
// the unmodified translated body against it.
#include "rendering/native_tu15_geom_cache_frame_advance_systems.hpp"
#include "gameplay/native_tu15_small_queries_common.hpp"

namespace halo2::native_geom_cache_frame_advance_detail {
using native_object_tick_detail::Trace;
using namespace native_object_tick_detail::boundary;
using native_small_queries_detail::flag;
using native_small_queries_detail::VerifySummary;
using native_small_queries_detail::run_owner;
namespace logic = halo2::native_geom_cache_frame_advance;
using Access = logic::geom_cache_frame_advance::Access;
using Outcome = logic::geom_cache_frame_advance::Outcome;

inline bool reference_mode() { static const bool v = flag("HALO2_REFERENCE_GEOM_CACHE_FRAME_ADVANCE"); return v; }
inline bool verify_mode() { static const bool v = flag("HALO2_VERIFY_GEOM_CACHE_FRAME_ADVANCE"); return v; }
enum Branch : unsigned {
    cache_uninitialized,
    age_incremented_tail_dispatched,
    age_rebased_tail_dispatched,
    branch_count,
};
static_assert(unsigned(Outcome::age_rebased_tail_dispatched) + 1u == Branch::branch_count);
inline std::atomic<std::uint64_t> &coverage() { static std::atomic<std::uint64_t> v{0}; return v; }
inline VerifySummary &summary() { static VerifySummary v{"Geom cache frame advance"}; return v; }

inline constexpr std::uint32_t sites[]{
    0x130891u, 0x13089bu, 0x1308afu,
    0x1308bau, 0x1308bcu, 0x1308bfu, 0x1308c2u,
    0x1308c5u, 0x1308c8u, 0x1308cbu, 0x1308ceu,
};
static_assert(sizeof(sites) / sizeof(sites[0]) == unsigned(Access::bucket_min_age_7_write) + 1u);

template<class State, class RebaseChild, class DrainChild, class PressureTailChild> struct Adapter : Port<State> {
    RebaseChild &rebase_child;
    DrainChild &drain_child;
    PressureTailChild &pressure_tail_child;
    bool did_tail{false};
    Adapter(State &s, std::uint32_t *c, Trace<State> *t, RebaseChild &rb, DrainChild &dr, PressureTailChild &pt)
        : Port<State>(s, c, t, {}), rebase_child(rb), drain_child(dr), pressure_tail_child(pt) {}

    std::uint32_t instruction(Access a, std::uint32_t) const { return sites[unsigned(a)]; }

    void prologue() {
        this->push(0x130890u, this->gp[esi]);
    }
    bool is_table_present(std::uint32_t table) {
        this->flags.logic(table & table, 4);
        return !this->flags.zf;
    }
    bool is_age_saturated(std::uint32_t age, std::uint32_t sentinel) {
        this->flags.minus(age, sentinel, 4);
        return this->flags.zf;
    }
    void rebase_ages(std::uint32_t table, std::uint32_t target) {
        this->gp[eax] = table;
        this->call(0x1308a7u, 0x1308acu, target, rebase_child);
    }
    std::uint32_t increment_age(std::uint32_t age) {
        this->gp[eax] = this->flags.increment(age, 4, false);
        return this->gp[eax];
    }
    std::uint32_t prepare_bucket_reset(std::uint32_t table, std::uint32_t off, std::uint32_t sentinel) {
        this->gp[eax] = table + off;
        this->gp[ecx] = sentinel;
        return this->gp[eax];
    }
    void drain_pending_loads(std::uint32_t target) {
        this->call(0x1308d1u, 0x1308d6u, target, drain_child);
    }
    void tail_pressure_flush(std::uint32_t target, Outcome out) {
        this->gp[esi] = this->pop(0x1308d6u);
        did_tail = true;
        this->reached(unsigned(out));
        this->at(0x1308d7u);
        this->enter(target, pressure_tail_child);
    }
    void finish_uninitialized() {
        this->gp[esi] = this->pop(0x1308dcu);
        this->ret(0x1308ddu, 0u);
        this->publish(0x1308ddu);
    }

    void loaded(Access a, std::uint32_t, std::uint32_t v) {
        using enum Access;
        switch (a) {
        case cache_table_ptr_read: this->gp[esi] = v; break;
        case age_counter_read: this->gp[eax] = v; break;
        default: break;
        }
    }
    void stored(Access, std::uint32_t, std::uint32_t) {}

    void run() {
        Memory<Adapter> memory{*this};
        const auto outcome = logic::geom_cache_frame_advance::run(memory, *this);
        if (!did_tail) this->reached(unsigned(outcome));
    }
};

template<class State, class Reference, class RebaseChild, class DrainChild, class PressureTailChild>
bool bridge(State &s, Reference reference, RebaseChild rebase_child, DrainChild drain_child,
            PressureTailChild pressure_tail_child) {
    return run_owner(s, 0x130890u, 0x1308ddu, reference_mode(), verify_mode(), coverage(), summary(), reference,
        [&](State &v, std::uint32_t *c, Trace<State> *t) {
            return Adapter<State, RebaseChild, DrainChild, PressureTailChild>(
                v, c, t, rebase_child, drain_child, pressure_tail_child);
        });
}
} // namespace halo2::native_geom_cache_frame_advance_detail
