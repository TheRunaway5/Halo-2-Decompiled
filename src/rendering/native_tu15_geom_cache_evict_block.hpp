#pragma once
// Boundary adapter for geometry cache block eviction routine, 130DA0
// (native_tu15_geom_cache_evict_block_systems.hpp).
// ABI: stdcall (stack arg [esp+4] = block datum handle) -> evicts block, RET 4.
// HALO2_REFERENCE_GEOM_CACHE_EVICT_BLOCK=1 restores the translated body.
// HALO2_VERIFY_GEOM_CACHE_EVICT_BLOCK=1 records the native run and replays
// the unmodified translated body against it.
#include "rendering/native_tu15_geom_cache_evict_block_systems.hpp"
#include "gameplay/native_tu15_small_queries_common.hpp"
#include <bit>

namespace halo2::native_geom_cache_evict_block_detail {
using native_object_tick_detail::Trace;
using namespace native_object_tick_detail::boundary;
using native_small_queries_detail::flag;
using native_small_queries_detail::VerifySummary;
using native_small_queries_detail::run_owner;
namespace logic = halo2::native_geom_cache_evict_block;
using Access = logic::geom_cache_evict_block::Access;
using Outcome = logic::geom_cache_evict_block::Outcome;

inline bool reference_mode() { static const bool v = flag("HALO2_REFERENCE_GEOM_CACHE_EVICT_BLOCK"); return v; }
inline bool verify_mode() { static const bool v = flag("HALO2_VERIFY_GEOM_CACHE_EVICT_BLOCK"); return v; }
enum Branch : unsigned {
    no_resource_header,
    evicted_idle_no_vb,
    evicted_idle_cleared_vb,
    evicted_waited_with_vb_release,
    evicted_waited_no_vb,
    branch_count,
};
static_assert(unsigned(Outcome::evicted_waited_no_vb) + 1u == Branch::branch_count);
inline std::atomic<std::uint64_t> &coverage() { static std::atomic<std::uint64_t> v{0}; return v; }
inline VerifySummary &summary() { static VerifySummary v{"Geom cache evict block"}; return v; }

inline constexpr std::uint32_t sites[]{
    0x130da0u, 0x130da6u, 0x130daau, 0x130dbcu, 0x130dc7u,
    0x130dd1u, 0x130dd4u, 0x130dd7u, 0x130de1u, 0x130de6u,
    0x130df2u, 0x130e01u, 0x130e10u, 0x130e18u, 0x130e24u,
    0x130e2au, 0x130e2du, 0x130e34u, 0x130e3au, 0x130e3du,
    0x130e42u, 0x130e45u, 0x130e4bu, 0x130e56u, 0x130e64u,
    0x130e68u, 0x130e6bu, 0x130e73u, 0x130e79u, 0x130e7fu,
    0x130e86u, 0x130e89u, 0x130e8du, 0x130e90u, 0x130e97u,
};
static_assert(sizeof(sites) / sizeof(sites[0]) == unsigned(Access::delete_block_table_read) + 1u);

template<class State, class Route, class BusyChild, class ReleaseVbChild> struct Adapter : Port<State> {
    Route &route;
    BusyChild &busy_child;
    ReleaseVbChild &release_vb_child;
    Adapter(State &s, std::uint32_t *c, Trace<State> *t, Route &r, BusyChild &bc, ReleaseVbChild &rvb)
        : Port<State>(s, c, t, {}), route(r), busy_child(bc), release_vb_child(rvb) {}

    std::uint32_t instruction(Access a, std::uint32_t) const { return sites[unsigned(a)]; }
    std::uint32_t esp_val() const { return this->gp[esp]; }
    std::uint32_t esi_val() const { return this->gp[esi]; }
    std::uint32_t ebp_val() const { return this->gp[ebp]; }

    void push_esi() {
        this->push(0x130da9u, this->gp[esi]);
    }
    std::uint32_t compute_block_entry(std::uint32_t handle, std::uint32_t mask, std::uint32_t bdata) {
        this->gp[eax] = handle;
        this->gp[eax] = this->flags.logic(this->gp[eax] & mask, 4);
        this->gp[ecx] = this->gp[eax] + this->gp[eax] * 2u;
        this->push(0x130db8u, this->gp[edi]);
        this->gp[edi] = bdata + this->gp[ecx] * 4u;
        return this->gp[edi];
    }
    bool is_nonzero32(std::uint32_t v) {
        this->flags.logic(v & v, 4);
        return !this->flags.zf;
    }
    bool is_nonzero8(std::uint8_t v) {
        this->flags.logic(v & v, 1);
        return !this->flags.zf;
    }
    void push_ebp_and_mul3() {
        this->push(0x130dcdu, this->gp[ebp]);
        this->gp[ebp] = this->gp[eax] + this->gp[eax] * 2u;
    }
    std::uint32_t compute_cache_age_addr(std::uint32_t cedata, std::uint32_t shift, std::uint32_t age_off) {
        this->gp[ebp] = this->flags.shift(this->gp[ebp], shift, 4);
        this->gp[eax] = cedata + this->gp[ebp] + age_off;
        return this->gp[eax];
    }
    bool is_equal32(std::uint32_t a, std::uint32_t b) {
        this->flags.minus(a, b, 4);
        return this->flags.zf;
    }
    std::uint32_t decrement_age(std::uint32_t age) {
        this->gp[ecx] = this->flags.increment(age, 4, true);
        return this->gp[ecx];
    }
    bool check_block_busy_initial(std::uint32_t handle, std::uint32_t target) {
        this->push(0x130de8u, handle);
        this->call(0x130de9u, 0x130deeu, target, busy_child);
        const std::uint8_t al = std::uint8_t(this->gp[eax] & 0xffu);
        this->flags.logic(al & al, 1);
        return !this->flags.zf;
    }
    void lock_async_mutex(std::uint32_t mtx, std::uint32_t timeout, std::uint32_t target) {
        this->push(0x130df7u, timeout);
        this->push(0x130df9u, mtx);
        this->gp[esi] = this->flags.logic(this->gp[esi] ^ this->gp[esi], 4);
        this->call_routed(route, 0x130dfcu, 0x130e01u, target);
    }
    bool inc_count_and_continue(std::uint32_t next_node) {
        this->gp[esi] = this->flags.increment(this->gp[esi], 4, false);
        this->flags.logic(next_node & next_node, 4);
        return !this->flags.zf;
    }
    void unlock_async_mutex(std::uint32_t mtx, std::uint32_t target) {
        this->push(0x130e1eu, mtx);
        this->call_routed(route, 0x130e1fu, 0x130e24u, target);
    }
    void set_esi(std::uint32_t v) { this->gp[esi] = v; }
    std::uint32_t shift_page_offset(std::uint32_t pidx, std::uint32_t pshift) {
        this->gp[eax] = this->flags.shift(pidx, pshift & 0xffu, 4);
        return this->gp[eax];
    }
    void add_cache_base_and_release_vb(std::uint32_t shifted, std::uint32_t base, std::uint32_t target) {
        this->gp[eax] = this->flags.plus(shifted, base, 4);
        this->call(0x130e51u, 0x130e56u, target, release_vb_child);
    }
    bool check_block_busy_loop(std::uint32_t handle, std::uint32_t target) {
        this->push(0x130e5au, handle);
        this->call(0x130e5bu, 0x130e60u, target, busy_child);
        const std::uint8_t al = std::uint8_t(this->gp[eax] & 0xffu);
        this->flags.logic(al & al, 1);
        return !this->flags.zf;
    }
    bool test_final_vb_and_pop_ebp(std::uint8_t has_vb) {
        this->flags.logic(has_vb & has_vb, 1);
        this->gp[ebp] = this->pop(0x130e70u);
        return !this->flags.zf;
    }
    std::uint32_t compute_backptr_addr(std::uint16_t bp_off, std::uint32_t hdr) {
        this->gp[eax] = std::uint32_t(std::int32_t(std::bit_cast<std::int16_t>(bp_off)));
        this->gp[eax] = this->flags.plus(this->gp[eax], hdr, 4);
        return this->gp[eax];
    }
    void delete_block_and_finish(std::uint32_t btable, std::uint32_t target) {
        this->gp[edx] = btable;
        this->gp[eax] = this->gp[esi];
        this->call_routed(route, 0x130e9fu, 0x130ea4u, target);
        this->gp[edi] = this->pop(0x130ea4u);
        this->gp[esi] = this->pop(0x130ea5u);
        this->ret(0x130ea6u, 4u);
        this->publish(0x130ea6u);
    }

    void loaded(Access a, std::uint32_t, std::uint32_t v) {
        using enum Access;
        switch (a) {
        case block_table_ptr_read:
        case block_table_data_read:
        case cache_entry_data_read:
        case loop_header_read:
        case loop_cache_entry_data_read:
        case clear_vb_header_read:
        case delete_block_table_read: this->gp[edx] = v; break;
        case arg_handle_read:
        case post_loop_arg_handle_read: this->gp[esi] = v; break;
        case entry_header_init_read:
        case cache_table_ptr_read:
        case cache_current_age_read:
        case async_mutex_unlock_read:
        case loop_cache_table_read:
        case loop_page_shift_read:
        case final_header_read: this->gp[ecx] = v; break;
        case cache_entry_table_read:
        case async_mutex_lock_read:
        case async_queue_head_read:
        case async_queue_next_read:
        case loop_cache_entry_table_read:
        case loop_page_index_read:
        case loop_arg_handle_read:
        case invalidate_header_read: this->gp[eax] = v; break;
        case loop_has_vb_read:
        case final_has_vb_read: this->gp[eax] = (this->gp[eax] & ~0xffu) | (v & 0xffu); break;
        default: break;
        }
    }
    void stored(Access, std::uint32_t, std::uint32_t) {}

    void run() {
        Memory<Adapter> memory{*this};
        const auto outcome = logic::geom_cache_evict_block::run(memory, *this);
        this->reached(unsigned(outcome));
    }
};

template<class State, class Reference, class Route, class BusyChild, class ReleaseVbChild>
bool bridge(State &s, Reference reference, Route route, BusyChild busy_child, ReleaseVbChild release_vb_child) {
    return run_owner(s, 0x130da0u, 0x130ea6u, reference_mode(), verify_mode(), coverage(), summary(), reference,
        [&](State &v, std::uint32_t *c, Trace<State> *t) {
            return Adapter<State, Route, BusyChild, ReleaseVbChild>(v, c, t, route, busy_child, release_vb_child);
        });
}
} // namespace halo2::native_geom_cache_evict_block_detail
