#pragma once
// Boundary adapter for geometry cache pending load drain pass, 130720
// (native_tu15_geom_cache_drain_pending_loads_systems.hpp).
// ABI: void -> drains up to 5 pending geometry cache loads, RET 0.
// HALO2_REFERENCE_GEOM_CACHE_DRAIN_PENDING_LOADS=1 restores the translated body.
// HALO2_VERIFY_GEOM_CACHE_DRAIN_PENDING_LOADS=1 records the native run and replays
// the unmodified translated body against it.
#include "rendering/native_tu15_geom_cache_drain_pending_loads_systems.hpp"
#include "gameplay/native_tu15_small_queries_common.hpp"
#include "physics/runtime/native_tu15_frame_slots.hpp"
#include <bit>

namespace halo2::native_geom_cache_drain_pending_loads_detail {
using native_object_tick_detail::Trace;
using namespace native_object_tick_detail::boundary;
using native_small_queries_detail::flag;
using native_small_queries_detail::VerifySummary;
using native_small_queries_detail::run_owner;
namespace logic = halo2::native_geom_cache_drain_pending_loads;
using Access = logic::geom_cache_drain_pending_loads::Access;
using Outcome = logic::geom_cache_drain_pending_loads::Outcome;

inline bool reference_mode() { static const bool v = flag("HALO2_REFERENCE_GEOM_CACHE_DRAIN_PENDING_LOADS"); return v; }
inline bool verify_mode() { static const bool v = flag("HALO2_VERIFY_GEOM_CACHE_DRAIN_PENDING_LOADS"); return v; }
enum Branch : unsigned {
    table_inactive,
    queue_busy,
    drained_empty,
    drained_items,
    batch_limit_reached,
    branch_count,
};
static_assert(unsigned(Outcome::batch_limit_reached) + 1u == Branch::branch_count);
inline std::atomic<std::uint64_t> &coverage() { static std::atomic<std::uint64_t> v{0}; return v; }
inline VerifySummary &summary() { static VerifySummary v{"Geom cache drain pending loads"}; return v; }

inline constexpr std::uint32_t sites[]{
    0x130724u, 0x13072au, 0x130731u, 0x13075fu, 0x130762u,
    0x13076au, 0x130775u, 0x13077bu, 0x130788u, 0x13078bu,
    0x13078eu, 0x13079cu, 0x1307a3u,
};
static_assert(sizeof(sites) / sizeof(sites[0]) == unsigned(Access::saved_index_read) + 1u);

template<class State, class Route, class ActiveCountChild> struct Adapter : Port<State> {
    Route &route;
    ActiveCountChild &active_count_child;
    Adapter(State &s, std::uint32_t *c, Trace<State> *t, Route &r, ActiveCountChild &ac)
        : Port<State>(s, c, t, {}), route(r), active_count_child(ac) {}

    std::uint32_t instruction(Access a, std::uint32_t) const { return sites[unsigned(a)]; }
    std::uint32_t esp_val() const { return this->gp[esp]; }
    std::uint32_t esi_val() const { return this->gp[esi]; }

    void prologue(std::uint32_t frame) {
        this->gp[esp] = this->flags.minus(this->gp[esp], frame, 4);
        this->push(0x130723u, this->gp[ebx]);
    }
    bool is_active(std::uint8_t active) {
        this->flags.logic(active & active, 1);
        return !this->flags.zf;
    }
    bool is_queue_busy(std::uint32_t qcount, std::uint32_t max_q) {
        this->flags.minus(qcount, max_q, 4);
        return !this->flags.zf && (this->flags.sf == this->flags.of);
    }
    void enter_drain_loop() {
        this->push(0x13073au, this->gp[ebp]);
        this->call(0x13073bu, 0x130740u, 0x1306b0u, active_count_child);
        this->push(0x130740u, this->gp[esi]);
        this->gp[ebp] = this->gp[eax];
        this->gp[eax] = this->flags.logic(this->gp[eax] | 0xffffffffu, 4);
        this->push(0x130746u, this->gp[edi]);
    }
    std::uint32_t next_pending_index(std::uint32_t table, std::uint32_t target) {
        this->gp[edx] = this->gp[eax] + 1u;
        this->gp[ecx] = table;
        if (target != 0x16ea60u || !native_frame_slots::next(*this, 0x13075au))
            this->call_routed(route, 0x130755u, 0x13075au, target);
        return this->gp[eax];
    }
    bool is_sentinel_index(std::uint32_t idx, std::uint32_t sentinel) {
        this->flags.minus(idx, sentinel, 4);
        return this->flags.zf;
    }
    std::uint32_t compute_entry_ptr(std::uint32_t stride, std::uint32_t idx, std::uint32_t data) {
        this->gp[esi] = this->flags.product(stride, idx);
        this->gp[esi] = this->flags.plus(this->gp[esi], data, 4);
        return this->gp[esi];
    }
    std::uint32_t compose_handle(std::uint16_t salt, std::uint32_t idx) {
        this->gp[edi] = std::uint32_t(std::int32_t(std::bit_cast<std::int16_t>(salt)));
        this->gp[edi] = this->flags.shift(this->gp[edi], 0x10u, 4);
        this->gp[edi] = this->flags.logic(this->gp[edi] | idx, 4);
        return this->gp[edi];
    }
    bool compare_batch_limit(std::uint32_t limit) {
        this->flags.minus(this->gp[ebp], limit, 4);
        return this->flags.sf == this->flags.of;
    }
    void submit_load(std::uint32_t block, std::uint32_t priority, std::uint32_t target) {
        this->gp[ecx] = block;
        this->gp[eax] = priority;
        this->call_routed(route, 0x130783u, 0x130788u, target);
    }
    std::uint32_t advance_flags_ptr(std::uint32_t block, std::uint32_t off) {
        this->gp[esi] = this->flags.plus(block, off, 4);
        return this->gp[esi];
    }
    std::uint8_t clear_queued_bit(std::uint8_t fl, std::uint8_t mask) {
        const std::uint8_t next = std::uint8_t(this->flags.logic(fl & mask, 1) & 0xffu);
        this->gp[ecx] = (this->gp[ecx] & ~0xffu) | next;
        return next;
    }
    void set_handle_for_delete(std::uint32_t handle) {
        this->gp[eax] = handle;
    }
    void delete_pending_entry(std::uint32_t table, std::uint32_t target) {
        this->gp[edx] = table;
        this->call_routed(route, 0x13079eu, 0x1307a3u, target);
    }
    void advance_loop(std::uint32_t saved_idx) {
        this->gp[eax] = saved_idx;
        this->gp[ebp] = this->flags.increment(this->gp[ebp], 4, false);
    }
    void finish_early(std::uint32_t frame) {
        this->gp[ebx] = this->pop(0x1307adu);
        this->gp[esp] = this->flags.plus(this->gp[esp], frame, 4);
        this->ret(0x1307b1u, 0u);
        this->publish(0x1307b1u);
    }
    void finish_full(std::uint32_t frame) {
        this->gp[edi] = this->pop(0x1307aau);
        this->gp[esi] = this->pop(0x1307abu);
        this->gp[ebp] = this->pop(0x1307acu);
        finish_early(frame);
    }

    void loaded(Access a, std::uint32_t, std::uint32_t v) {
        using enum Access;
        switch (a) {
        case pending_table_ptr_read: this->gp[ebx] = v; break;
        case table_active_read: this->gp[eax] = (this->gp[eax] & ~0xffu) | (v & 0xffu); break;
        case table_stride_read:
        case entry_block_after_submit_read: this->gp[esi] = v; break;
        case table_data_read: this->gp[edi] = v; break;
        case entry_block_for_submit_read: this->gp[ecx] = v; break;
        case block_flags_read: this->gp[ecx] = (this->gp[ecx] & ~0xffu) | (v & 0xffu); break;
        case pending_table_reload_read: this->gp[edx] = v; break;
        case saved_index_read: this->gp[eax] = v; break;
        default: break;
        }
    }
    void stored(Access, std::uint32_t, std::uint32_t) {}

    void run() {
        Memory<Adapter> memory{*this};
        const auto outcome = logic::geom_cache_drain_pending_loads::run(memory, *this);
        this->reached(unsigned(outcome));
    }
};

template<class State, class Reference, class Route, class ActiveCountChild>
bool bridge(State &s, Reference reference, Route route, ActiveCountChild active_count_child) {
    return run_owner(s, 0x130720u, 0x1307b1u, reference_mode(), verify_mode(), coverage(), summary(), reference,
        [&](State &v, std::uint32_t *c, Trace<State> *t) {
            return Adapter<State, Route, ActiveCountChild>(v, c, t, route, active_count_child);
        });
}
} // namespace halo2::native_geom_cache_drain_pending_loads_detail
