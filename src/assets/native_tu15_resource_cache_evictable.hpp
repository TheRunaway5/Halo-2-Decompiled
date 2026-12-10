#pragma once
// Boundary adapter for resource cache entry evictability check, 1263C0
// (native_tu15_resource_cache_evictable_systems.hpp).
// ABI: [ESP+4] = datum (RET 4); returns bool in AL.
// HALO2_REFERENCE_RESOURCE_CACHE_EVICTABLE=1 restores the translated body.
// HALO2_VERIFY_RESOURCE_CACHE_EVICTABLE=1 records the native run and replays
// the unmodified translated body against it.
#include "assets/native_tu15_resource_cache_evictable_systems.hpp"
#include "gameplay/native_tu15_small_queries_common.hpp"

namespace halo2::native_resource_cache_evictable_detail {
using native_object_tick_detail::Trace;
using namespace native_object_tick_detail::boundary;
using native_small_queries_detail::flag;
using native_small_queries_detail::VerifySummary;
using native_small_queries_detail::run_owner;
namespace logic = halo2::native_resource_cache_evictable;
using Access = logic::resource_cache_evictable::Access;
using Outcome = logic::resource_cache_evictable::Outcome;

inline bool reference_mode() { static const bool v = flag("HALO2_REFERENCE_RESOURCE_CACHE_EVICTABLE"); return v; }
inline bool verify_mode() { static const bool v = flag("HALO2_VERIFY_RESOURCE_CACHE_EVICTABLE"); return v; }
enum Branch : unsigned { slot_unallocated, slot_busy, evictable, branch_count };
static_assert(unsigned(Outcome::evictable) == Branch::evictable);
inline std::atomic<std::uint64_t> &coverage() { static std::atomic<std::uint64_t> v{0}; return v; }
inline VerifySummary &summary() { static VerifySummary v{"Resource cache evictable"}; return v; }

inline constexpr std::uint32_t sites[]{
    0x1263c0u, 0x1263c4u, 0x1263d1u, 0x1263d7u, 0x1263e5u,
};
static_assert(sizeof(sites) / sizeof(sites[0]) == unsigned(Access::entry_busy_byte) + 1u);

template<class State> struct Adapter : Port<State> {
    Adapter(State &s, std::uint32_t *c, Trace<State> *t) : Port<State>(s, c, t, {}) {}

    std::uint32_t instruction(Access a, std::uint32_t) { return sites[unsigned(a)]; }

    std::uint32_t datum_arg_addr() const { return this->gp[esp] + 4u; }

    std::uint32_t mask_slot_and_save_esi(std::uint32_t datum) {
        this->gp[ecx] = this->flags.logic(datum & 0xffffu, 4);
        this->push(0x1263d0u, this->gp[esi]);
        return this->gp[ecx];
    }

    std::uint32_t shift_slot_offset(std::uint32_t slot_idx) {
        this->gp[ecx] = this->flags.shift(slot_idx, logic::entry_stride_shift, 4);
        return this->gp[ecx];
    }

    std::uint32_t add_entry_base(std::uint32_t slot_off, std::uint32_t data_base) {
        this->gp[ecx] = this->flags.plus(slot_off, data_base, 4);
        return this->gp[ecx];
    }

    bool clear_al_and_is_unallocated(std::uint32_t state) {
        set_low_byte(this->gp[eax], this->flags.logic(0u, 1));
        this->flags.minus(state, logic::invalid_state, 4);
        this->gp[esi] = this->pop(0x1263e2u);
        return this->flags.zf != 0;
    }

    bool test_busy_nonzero(std::uint32_t busy) {
        this->flags.logic((busy & 0xffu) & (busy & 0xffu), 1);
        return !this->flags.zf;
    }

    void set_al_one() { set_low_byte(this->gp[eax], 1u); }

    void return_result() {
        this->ret(0x1263eeu, 4u);
        this->publish(0x1263eeu);
    }

    void loaded(Access a, std::uint32_t, std::uint32_t v) {
        auto &gp = this->gp;
        using enum Access;
        switch (a) {
        case datum_arg:
            gp[ecx] = v;
            break;
        case cache_array_ptr:
        case entry_state_word:
            gp[edx] = v;
            break;
        case cache_data_ptr:
            gp[esi] = v;
            break;
        case entry_busy_byte:
            set_low_byte(gp[edx], v);
            break;
        }
    }

    void stored(Access, std::uint32_t, std::uint32_t) {}

    void run() {
        Memory<Adapter> memory{*this};
        const auto outcome = logic::resource_cache_evictable::check(memory, *this);
        this->reached(unsigned(outcome));
    }
};

template<class State, class Reference> bool bridge(State &s, Reference reference) {
    return run_owner(s, 0x1263c0u, 0x1263eeu, reference_mode(), verify_mode(), coverage(), summary(), reference,
        [&](State &v, std::uint32_t *c, Trace<State> *t) { return Adapter<State>(v, c, t); });
}
} // namespace halo2::native_resource_cache_evictable_detail
