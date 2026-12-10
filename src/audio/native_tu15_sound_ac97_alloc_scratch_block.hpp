#pragma once
// Boundary adapter for AC97 scratch pool allocator, 38A687
// (native_tu15_sound_ac97_alloc_scratch_block_systems.hpp).
// ABI: thiscall(ecx=pool, requested_size) -> block+0x10 or 0, RET 4.
// HALO2_REFERENCE_SOUND_AC97_ALLOC_SCRATCH_BLOCK=1 restores translated body.
// HALO2_VERIFY_SOUND_AC97_ALLOC_SCRATCH_BLOCK=1 verifies against reference.
#include "audio/native_tu15_sound_ac97_alloc_scratch_block_systems.hpp"
#include "gameplay/native_tu15_small_queries_common.hpp"

namespace halo2::native_sound_ac97_alloc_scratch_block_detail {
using native_object_tick_detail::Trace;
using namespace native_object_tick_detail::boundary;
using native_small_queries_detail::flag;
using native_small_queries_detail::VerifySummary;
using native_small_queries_detail::run_owner;
namespace logic = halo2::native_sound_ac97_alloc_scratch_block;
using Access = logic::sound_ac97_alloc_scratch_block::Access;
using Outcome = logic::sound_ac97_alloc_scratch_block::Outcome;

inline bool reference_mode() { static const bool v = flag("HALO2_REFERENCE_SOUND_AC97_ALLOC_SCRATCH_BLOCK"); return v; }
inline bool verify_mode() { static const bool v = flag("HALO2_VERIFY_SOUND_AC97_ALLOC_SCRATCH_BLOCK"); return v; }
enum Branch : unsigned {
    no_free_block, largest_too_small, list_empty, no_matching_free,
    allocated_no_split_keep_largest, allocated_split_keep_largest, allocated_recomputed_largest,
    branch_count,
};
static_assert(unsigned(Outcome::allocated_recomputed_largest) + 1u == Branch::branch_count);
inline std::atomic<std::uint64_t> &coverage() { static std::atomic<std::uint64_t> v{0}; return v; }
inline VerifySummary &summary() { static VerifySummary v{"Sound AC97 alloc scratch block"}; return v; }

inline constexpr std::uint32_t sites[]{
    0x38a696u, 0x38a69eu, 0x38a6a1u, 0x38a6b5u,
    0x38a6c1u, 0x38a6cbu, 0x38a6d1u, 0x38a6dcu, 0x38a6e3u,
    0x38a6edu, 0x38a706u, 0x38a709u, 0x38a710u,
    0x38a715u, 0x38a715u, 0x38a71cu,
    0x38a720u, 0x38a726u, 0x38a72du,
    0x38a730u, 0x38a735u, 0x38a738u,
    0x38a73eu, 0x38a743u, 0x38a746u, 0x38a746u,
    0x38a748u, 0x38a74bu,
};
static_assert(sizeof(sites) / sizeof(sites[0]) == unsigned(Access::addref_fn_r) + 1u);

template<class State, class Route>
struct Adapter : Port<State> {
    Route &route;
    Adapter(State &s, std::uint32_t *c, Trace<State> *t, Route &r) : Port<State>(s, c, t, {}), route(r) {}

    std::uint32_t instruction(Access a, std::uint32_t) const { return sites[unsigned(a)]; }
    std::uint32_t ebp() const { return this->gp[Register::ebp]; }

    std::uint32_t prolog() {
        this->push(0x38a687u, this->gp[Register::ebp]);
        this->gp[Register::ebp] = this->gp[esp];
        this->push(0x38a68au, this->gp[ecx]);
        this->push(0x38a68bu, this->gp[ecx]);
        this->push(0x38a68cu, this->gp[ebx]);
        this->push(0x38a68du, this->gp[esi]);
        this->push(0x38a68eu, this->gp[edi]);
        this->gp[edi] = this->gp[ecx];
        this->gp[ebx] = this->flags.logic(this->gp[ebx] ^ this->gp[ebx], 4);
        this->gp[ecx] = this->gp[Register::ebp] - 8u;
        return this->gp[edi];
    }
    void call_lock_acquire() { this->call_routed(route, 0x38a699u, 0x38a69eu, logic::kLockAcquireTarget); }
    void loaded(Access a, std::uint32_t, std::uint32_t v) {
        switch (a) {
        case Access::req_size_r: this->gp[esi] = v; break;
        case Access::largest_r: this->gp[eax] = v; break;
        case Access::list_first_r: this->gp[eax] = v; break;
        case Access::scan_size_r: this->gp[ecx] = v; break;
        case Access::scan_next_r: this->gp[eax] = v; break;
        case Access::chosen_size_r: this->gp[eax] = v; break;
        case Access::recompute_first_r: this->gp[eax] = v; break;
        case Access::recompute_cur_largest_r: this->gp[edx] = v; break;
        case Access::recompute_size_r: this->gp[esi] = v; break;
        case Access::recompute_next_r: this->gp[eax] = v; break;
        case Access::counter_ptr_r: this->gp[eax] = v; break;
        case Access::final_size_r: this->gp[ecx] = v; break;
        case Access::vtable_r: this->gp[eax] = v; break;
        default: break;
        }
    }
    void stored(Access, std::uint32_t, std::uint32_t) {}

    std::uint32_t align_size(std::uint32_t req) {
        std::uint32_t v = this->flags.plus(req, 0x17u, 4);
        v = this->flags.right(v, 3u, 4, false);
        v = this->flags.shift(v, 3u, 4);
        this->gp[esi] = v;
        return v;
    }
    bool test_largest_nonnull(std::uint32_t largest) {
        this->flags.logic(largest & largest, 4);
        return !this->flags.zf;
    }
    bool check_largest_fits(std::uint32_t largest_size, std::uint32_t aligned) {
        this->flags.minus(largest_size, aligned, 4);
        return !this->flags.cf;
    }
    std::uint32_t set_list_head_edx(std::uint32_t head) { this->gp[edx] = head; return head; }
    bool cmp_list_end(std::uint32_t cur, std::uint32_t head) {
        this->flags.minus(cur, head, 4);
        return this->flags.zf;
    }
    bool check_tag_zero(std::uint32_t tag) {
        this->flags.minus(tag, 0u, 4);
        return this->flags.zf;
    }
    bool check_block_fits(std::uint32_t sz, std::uint32_t aligned) {
        this->flags.minus(sz, aligned, 4);
        return !this->flags.cf;
    }
    bool test_best_null(std::uint32_t best) {
        this->flags.logic(best & best, 4);
        return this->flags.zf;
    }
    bool check_smaller_than_best(std::uint32_t sz, std::uint32_t best_sz) {
        this->flags.minus(sz, best_sz, 4);
        return this->flags.cf;
    }
    void set_best(std::uint32_t best) { this->gp[ebx] = best; }
    bool check_should_split(std::uint32_t aligned, std::uint32_t chosen_size) {
        this->gp[ecx] = aligned + 0x50u;
        this->flags.minus(this->gp[ecx], chosen_size, 4);
        return this->flags.cf;
    }
    void split_block(std::uint32_t pool, std::uint32_t best, std::uint32_t aligned, std::uint32_t chosen_size) {
        this->push(0x38a6f7u, best);
        this->gp[eax] = this->flags.minus(chosen_size, aligned, 4);
        this->push(0x38a6fau, this->gp[eax]);
        this->gp[eax] = best + aligned;
        this->push(0x38a6feu, this->gp[eax]);
        this->gp[ecx] = pool;
        this->call_routed(route, 0x38a701u, 0x38a706u, logic::kSplitBlockTarget);
    }
    bool check_was_largest(std::uint32_t best, std::uint32_t cur_largest) {
        this->flags.minus(best, cur_largest, 4);
        return this->flags.zf;
    }
    std::uint32_t zero_with_and(std::uint32_t prev) { return this->flags.logic(prev & 0u, 4); }
    std::uint32_t set_list_head_ecx(std::uint32_t head) { this->gp[ecx] = head; return head; }
    bool cmp_recompute_end(std::uint32_t node, std::uint32_t head) {
        this->flags.minus(node, head, 4);
        return this->flags.zf;
    }
    bool test_recompute_largest_null(std::uint32_t lg) {
        this->flags.logic(lg & lg, 4);
        return this->flags.zf;
    }
    bool check_greater_than_largest(std::uint32_t nsz, std::uint32_t lsz) {
        this->flags.minus(nsz, lsz, 4);
        return !this->flags.cf && !this->flags.zf;
    }
    std::uint32_t add_counter(std::uint32_t old_total, std::uint32_t delta) {
        return this->flags.plus(old_total, delta, 4);
    }
    void push_pool_for_addref(std::uint32_t pool) { this->push(0x38a74au, pool); }
    void call_addref(std::uint32_t target) { this->call_routed(route, 0x38a74bu, 0x38a74eu, target); }
    void unlock_and_return() {
        this->gp[ecx] = this->gp[Register::ebp] - 8u;
        this->call_routed(route, 0x38a751u, 0x38a756u, logic::kLockReleaseTarget);
        this->gp[eax] = this->gp[ebx];
        this->gp[ebx] = this->flags.plus(this->gp[ebx], 0x10u, 4);
        this->gp[eax] = this->flags.minus(0u, this->gp[eax], 4);
        this->gp[edi] = this->pop(0x38a75du);
        this->gp[eax] = this->flags.borrow(this->gp[eax], this->gp[eax], 4);
        this->gp[esi] = this->pop(0x38a760u);
        this->gp[eax] = this->flags.logic(this->gp[eax] & this->gp[ebx], 4);
        this->gp[ebx] = this->pop(0x38a763u);
        this->gp[esp] = this->gp[Register::ebp];
        this->gp[Register::ebp] = this->pop(0x38a764u);
        this->ret(0x38a765u, 4u);
        this->publish(0x38a765u);
    }
    void run() {
        Memory<Adapter> memory{*this};
        this->reached(unsigned(logic::sound_ac97_alloc_scratch_block::run(memory, *this)));
    }
};

template<class State, class Reference, class Route>
bool bridge(State &s, Reference reference, Route route) {
    return run_owner(s, 0x38a687u, 0x38a765u, reference_mode(), verify_mode(), coverage(), summary(), reference,
        [&](State &v, std::uint32_t *c, Trace<State> *t) { return Adapter<State, Route>(v, c, t, route); });
}
} // namespace halo2::native_sound_ac97_alloc_scratch_block_detail
