#pragma once
// Boundary adapter for resource cache allocation under pressure, 125FB0
// (native_tu15_resource_cache_pressure_systems.hpp).
// ABI: EBX = extra_arg, [ESP+4] = request_ptr, [ESP+8] = allow_evict (RET 8);
// returns allocation handle or -1 in EAX.
// HALO2_REFERENCE_RESOURCE_CACHE_PRESSURE=1 restores the translated body.
// HALO2_VERIFY_RESOURCE_CACHE_PRESSURE=1 records the native run and replays
// the unmodified translated body against it.
#include "assets/native_tu15_resource_cache_pressure_systems.hpp"
#include "gameplay/native_tu15_small_queries_common.hpp"

namespace halo2::native_resource_cache_pressure_detail {
using native_object_tick_detail::Trace;
using namespace native_object_tick_detail::boundary;
using native_small_queries_detail::flag;
using native_small_queries_detail::VerifySummary;
using native_small_queries_detail::run_owner;
namespace logic = halo2::native_resource_cache_pressure;
using Access = logic::resource_cache_pressure::Access;
using Outcome = logic::resource_cache_pressure::Outcome;
using Kept = logic::resource_cache_pressure::Kept;

inline bool reference_mode() { static const bool v = flag("HALO2_REFERENCE_RESOURCE_CACHE_PRESSURE"); return v; }
inline bool verify_mode() { static const bool v = flag("HALO2_VERIFY_RESOURCE_CACHE_PRESSURE"); return v; }
enum Branch : unsigned {
    allocated_immediately,
    failed_no_evict,
    allocated_after_evict,
    exhausted_retries,
    age_overflow_reset,
    age_incremented,
    branch_count
};
static_assert(unsigned(Outcome::exhausted_retries) == Branch::exhausted_retries);
inline std::atomic<std::uint64_t> &coverage() { static std::atomic<std::uint64_t> v{0}; return v; }
inline VerifySummary &summary() { static VerifySummary v{"Resource cache pressure"}; return v; }

inline constexpr std::uint32_t sites[]{
    0x125fb0u, 0x125fb7u, 0x125fbbu, 0x125fcfu, 0x125fd8u,
    0x125fdfu, 0x125fe6u, 0x125ff6u, 0x12600au, 0x126012u,
    0x126015u, 0x126018u, 0x12601bu, 0x12601eu, 0x126021u,
    0x126024u, 0x126027u, 0x12602au, 0x126035u, 0x126042u,
    0x126049u,
};
static_assert(sizeof(sites) / sizeof(sites[0]) == unsigned(Access::filter_cb_restore) + 1u);

template<class State, class Dispatch> struct Adapter : Port<State> {
    Dispatch &dispatch;
    Adapter(State &s, std::uint32_t *c, Trace<State> *t, Dispatch &d)
        : Port<State>(s, c, t, {}), dispatch(d) {}

    std::uint32_t instruction(Access a, std::uint32_t) { return sites[unsigned(a)]; }

    void mark_age_overflow_reset() { this->reached(Branch::age_overflow_reset); }
    void mark_age_incremented() { this->reached(Branch::age_incremented); }

    void push_ebp() { this->push(0x125fb6u, this->gp[ebp]); }
    std::uint32_t request_arg_addr() const { return this->gp[esp] + 0x8u; }
    std::uint32_t allow_evict_arg_addr() const { return this->gp[esp] + 0xcu; }

    std::uint32_t call_initial_alloc(std::uint32_t size, std::uint32_t cache_ptr, Kept &kept) {
        this->push(0x125fbeu, kept.extra_arg);
        this->push(0x125fbfu, size);
        this->push(0x125fc0u, cache_ptr);
        auto child = [&](State &v) { dispatch(v, logic::cache_alloc_target, 0x125fc1u, false); };
        this->call(0x125fc1u, 0x125fc6u, logic::cache_alloc_target, child);
        kept.extra_arg = this->gp[ebx];
        kept.request_ptr = this->gp[ebp];
        return this->gp[eax];
    }

    bool is_invalid_alloc(std::uint32_t v) {
        this->flags.minus(v, logic::invalid_alloc, 4);
        return this->flags.zf != 0;
    }

    bool test_byte_nonzero(std::uint32_t b) {
        this->flags.logic((b & 0xffu) & (b & 0xffu), 1);
        return !this->flags.zf;
    }

    void push_esi() { this->push(0x125fd7u, this->gp[esi]); }
    void push_edi() { this->push(0x125fdeu, this->gp[edi]); }

    std::uint32_t init_retries() {
        this->gp[edi] = logic::max_retry_rounds;
        return this->gp[edi];
    }

    bool test_positive(std::uint32_t v) {
        this->flags.logic(v & v, 4);
        return !this->flags.zf && (this->flags.sf == this->flags.of);
    }

    bool is_max_age(std::uint32_t age) {
        this->flags.minus(age, logic::max_age_limit, 4);
        return this->flags.zf != 0;
    }

    void call_age_reset(Kept &kept) {
        this->gp[eax] = kept.cache_ptr;
        auto child = [&](State &v) { dispatch(v, logic::cache_age_reset_target, 0x126002u, false); };
        this->call(0x126002u, 0x126007u, logic::cache_age_reset_target, child);
        kept = {this->gp[ebx], this->gp[ebp], this->gp[esi], this->gp[edi]};
    }

    std::uint32_t inc_age(std::uint32_t age) {
        this->gp[eax] = this->flags.increment(age, 4, false);
        return this->gp[eax];
    }

    std::uint32_t set_edx_max_age() {
        this->gp[edx] = logic::max_age_limit;
        return this->gp[edx];
    }

    std::uint32_t call_retry_alloc(std::uint32_t size, Kept &kept) {
        this->push(0x12602du, kept.extra_arg);
        this->push(0x12602eu, size);
        this->push(0x12602fu, kept.cache_ptr);
        auto child = [&](State &v) { dispatch(v, logic::cache_alloc_target, 0x126030u, false); };
        this->call(0x126030u, 0x126035u, logic::cache_alloc_target, child);
        kept = {this->gp[ebx], this->gp[ebp], this->gp[esi], this->gp[edi]};
        return this->gp[eax];
    }

    std::uint32_t dec_retries(std::uint32_t r) {
        this->gp[edi] = this->flags.increment(r, 4, true);
        return this->gp[edi];
    }

    void pop_edi() { this->gp[edi] = this->pop(0x126041u); }
    void pop_esi() { this->gp[esi] = this->pop(0x126050u); }

    void close_fast() {
        this->gp[ebp] = this->pop(0x126051u);
        this->ret(0x126052u, 8u);
        this->publish(0x126052u);
    }

    void loaded(Access a, std::uint32_t, std::uint32_t v) {
        auto &gp = this->gp;
        using enum Access;
        switch (a) {
        case cache_ptr_initial:
            gp[ecx] = v;
            break;
        case request_ptr_arg:
            gp[ebp] = v;
            break;
        case request_size_initial:
        case cache_age_read:
        case request_size_retry:
            gp[eax] = v;
            break;
        case allow_evict_arg:
            set_low_byte(gp[ecx], v);
            break;
        case cache_ptr_evict_start:
        case cache_ptr_retry_reload:
            gp[esi] = v;
            break;
        default:
            break;
        }
    }

    void stored(Access, std::uint32_t, std::uint32_t) {}

    void run() {
        Memory<Adapter> memory{*this};
        const auto outcome = logic::resource_cache_pressure::allocate(memory, *this, this->gp[ebx]);
        this->reached(unsigned(outcome));
    }
};

template<class State, class Reference, class Dispatch>
bool bridge(State &s, Reference reference, Dispatch dispatch) {
    return run_owner(s, 0x125fb0u, 0x126052u, reference_mode(), verify_mode(), coverage(), summary(), reference,
        [&](State &v, std::uint32_t *c, Trace<State> *t) { return Adapter<State, Dispatch>(v, c, t, dispatch); });
}
} // namespace halo2::native_resource_cache_pressure_detail
