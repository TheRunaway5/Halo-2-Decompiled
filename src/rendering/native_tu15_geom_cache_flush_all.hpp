#pragma once
// Boundary adapter for geometry cache full flush pass, 130BD0
// (native_tu15_geom_cache_flush_all_systems.hpp).
// ABI: void -> syncs GPU, purges geometry cache, clears pending loads, RET 0.
// HALO2_REFERENCE_GEOM_CACHE_FLUSH_ALL=1 restores the translated body.
// HALO2_VERIFY_GEOM_CACHE_FLUSH_ALL=1 records the native run and replays
// the unmodified translated body against it.
#include "rendering/native_tu15_geom_cache_flush_all_systems.hpp"
#include "gameplay/native_tu15_small_queries_common.hpp"
#include <bit>

namespace halo2::native_geom_cache_flush_all_detail {
using native_object_tick_detail::Trace;
using namespace native_object_tick_detail::boundary;
using native_small_queries_detail::flag;
using native_small_queries_detail::VerifySummary;
using native_small_queries_detail::run_owner;
namespace logic = halo2::native_geom_cache_flush_all;
using Access = logic::geom_cache_flush_all::Access;
using Outcome = logic::geom_cache_flush_all::Outcome;

inline bool reference_mode() { static const bool v = flag("HALO2_REFERENCE_GEOM_CACHE_FLUSH_ALL"); return v; }
inline bool verify_mode() { static const bool v = flag("HALO2_VERIFY_GEOM_CACHE_FLUSH_ALL"); return v; }
enum Branch : unsigned {
    cache_uninitialized,
    flushed_pending_inactive,
    flushed_pending_empty_fence_busy,
    flushed_pending_empty_fence_idle,
    flushed_pending_cleared,
    branch_count,
};
static_assert(unsigned(Outcome::flushed_pending_cleared) + 1u == Branch::branch_count);
inline std::atomic<std::uint64_t> &coverage() { static std::atomic<std::uint64_t> v{0}; return v; }
inline VerifySummary &summary() { static VerifySummary v{"Geom cache flush all"}; return v; }

inline constexpr std::uint32_t sites[]{
    0x130bd1u, 0x130bdbu, 0x130be6u, 0x130becu, 0x130bf2u, 0x130bfau,
    0x130c07u, 0x130c0du, 0x130c31u, 0x130c34u, 0x130c3cu, 0x130c3fu,
};
static_assert(sizeof(sites) / sizeof(sites[0]) == unsigned(Access::entry_block_read) + 1u);

template<class State, class Route> struct Adapter : Port<State> {
    Route &route;
    Adapter(State &s, std::uint32_t *c, Trace<State> *t, Route &r) : Port<State>(s, c, t, {}), route(r) {}

    std::uint32_t instruction(Access a, std::uint32_t) const { return sites[unsigned(a)]; }
    std::uint32_t edx_val() const { return this->gp[edx]; }

    void prologue() {
        this->push(0x130bd0u, this->gp[esi]);
    }
    bool is_nonzero(std::uint32_t ptr) {
        this->flags.logic(ptr & ptr, 4);
        return !this->flags.zf;
    }
    void sync_gpu(std::uint32_t target) {
        this->call_routed(route, 0x130be1u, 0x130be6u, target);
    }
    bool is_fence_idle(std::uint32_t put, std::uint32_t get) {
        this->flags.minus(put, get, 4);
        return this->flags.zf;
    }
    void purge_cache_table(std::uint32_t table, std::uint32_t target) {
        this->gp[eax] = table;
        this->call_routed(route, 0x130c02u, 0x130c07u, target);
    }
    bool is_pending_active(std::uint8_t active) {
        this->flags.logic(active & active, 1);
        return !this->flags.zf;
    }
    void begin_pending_clear() {
        this->push(0x130c14u, this->gp[edi]);
        this->gp[edi] = this->flags.logic(this->gp[edi] | 0xffffffffu, 4);
    }
    std::uint32_t next_pending_index(std::uint32_t pending, std::uint32_t target) {
        this->gp[edx] = this->gp[edi] + 1u;
        this->gp[ecx] = pending;
        this->call_routed(route, 0x130c25u, 0x130c2au, target);
        this->gp[edx] = this->gp[eax];
        return this->gp[edx];
    }
    bool is_sentinel(std::uint32_t idx, std::uint32_t sentinel) {
        this->flags.minus(idx, sentinel, 4);
        return this->flags.zf;
    }
    std::uint32_t compute_entry_ptr(std::uint32_t stride, std::uint32_t idx, std::uint32_t data) {
        this->gp[ecx] = this->flags.product(stride, idx);
        this->gp[ecx] = this->flags.plus(this->gp[ecx], data, 4);
        return this->gp[ecx];
    }
    std::uint32_t prepare_clear_entry(std::uint16_t salt, std::uint32_t idx, std::uint32_t block, std::uint32_t off) {
        this->gp[eax] = std::uint32_t(std::int32_t(std::bit_cast<std::int16_t>(salt)));
        this->gp[eax] = this->flags.shift(this->gp[eax], 0x10u, 4);
        this->gp[eax] = this->flags.logic(this->gp[eax] | idx, 4);
        this->gp[ecx] = this->flags.plus(block, off, 4);
        this->gp[edi] = idx;
        return this->gp[ecx];
    }
    void clear_queued_bit_rmw(std::uint32_t addr, std::uint8_t mask) {
        this->at(0x130c4cu);
        const std::uint32_t oldv = this->read(0x130c4cu, addr, 1);
        const std::uint32_t newv = this->flags.logic((oldv & 0xffu) & mask, 1);
        this->store(0x130c4cu, addr, 1, newv);
    }
    void delete_pending_entry(std::uint32_t pending, std::uint32_t target) {
        this->gp[edx] = pending;
        this->call_routed(route, 0x130c51u, 0x130c56u, target);
    }
    void finish_no_edi() {
        this->gp[esi] = this->pop(0x130c59u);
        this->ret(0x130c5au, 0u);
        this->publish(0x130c5au);
    }
    void finish_with_edi() {
        this->gp[edi] = this->pop(0x130c58u);
        finish_no_edi();
    }

    void loaded(Access a, std::uint32_t, std::uint32_t v) {
        using enum Access;
        switch (a) {
        case cache_table_ptr_read:
        case pending_table_ptr_read: this->gp[esi] = v; break;
        case d3d_device_ptr_read: this->gp[edx] = v; break;
        case pushbuffer_state_ptr_read:
        case pushbuffer_idle_poke_read:
        case pending_data_read: this->gp[eax] = v; break;
        case pushbuffer_put_read:
        case pending_stride_read:
        case entry_block_read: this->gp[ecx] = v; break;
        case pending_active_read: this->gp[eax] = (this->gp[eax] & ~0xffu) | (v & 0xffu); break;
        default: break;
        }
    }
    void stored(Access, std::uint32_t, std::uint32_t) {}

    void run() {
        Memory<Adapter> memory{*this};
        const auto outcome = logic::geom_cache_flush_all::run(memory, *this);
        this->reached(unsigned(outcome));
    }
};

template<class State, class Reference, class Route>
bool bridge(State &s, Reference reference, Route route) {
    return run_owner(s, 0x130bd0u, 0x130c5au, reference_mode(), verify_mode(), coverage(), summary(), reference,
        [&](State &v, std::uint32_t *c, Trace<State> *t) { return Adapter<State, Route>(v, c, t, route); });
}
} // namespace halo2::native_geom_cache_flush_all_detail
