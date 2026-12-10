#pragma once
// Boundary adapter for early sound pool allocator, 1F15B0
// (native_tu15_early_sound_pool_allocate_systems.hpp).
// ABI: void () -> RET 0.
// HALO2_REFERENCE_EARLY_SOUND_POOL_ALLOCATE=1 restores the translated body.
// HALO2_VERIFY_EARLY_SOUND_POOL_ALLOCATE=1 records the native run and replays
// the unmodified translated body against it.
#include "physics/native_tu15_early_sound_pool_allocate_systems.hpp"
#include "gameplay/native_tu15_small_queries_common.hpp"
#include <cstddef>
#include <cstdint>

namespace halo2::native_early_sound_pool_allocate_detail {
using native_object_tick_detail::Trace;
using namespace native_object_tick_detail::boundary;
using native_small_queries_detail::flag;
using native_small_queries_detail::VerifySummary;
using native_small_queries_detail::run_owner;
namespace logic = halo2::native_early_sound_pool_allocate;
using Access = logic::early_sound_pool_allocate::Access;
using Outcome = logic::early_sound_pool_allocate::Outcome;

inline bool reference_mode() { static const bool v = flag("HALO2_REFERENCE_EARLY_SOUND_POOL_ALLOCATE"); return v; }
inline bool verify_mode() { static const bool v = flag("HALO2_VERIFY_EARLY_SOUND_POOL_ALLOCATE"); return v; }
enum Branch : unsigned { already_allocated, allocated, branch_count };
static_assert(unsigned(Outcome::allocated) + 1u == Branch::branch_count);
inline std::atomic<std::uint64_t> &coverage() { static std::atomic<std::uint64_t> v{0}; return v; }
inline VerifySummary &summary() { static VerifySummary v{"Early sound pool allocate"}; return v; }

inline constexpr std::uint32_t sites[]{
    0x1f15b1u, // pool_ptr_read
    0x1f15bau, // arena_cursor_read
    0x1f15bfu, // arena_base_read
    0x1f15cfu, // arena_cursor_write
    0x1f15e2u, // local_size_write
    0x1f15f0u, // pool_ptr_write
};

template<class State, class Route> struct Adapter : Port<State> {
    Route &route;
    Adapter(State &s, std::uint32_t *c, Trace<State> *t, Route &r)
        : Port<State>(s, c, t, {}), route(r) {}

    std::uint32_t instruction(Access a, std::uint32_t) const { return sites[unsigned(a)]; }

    void push_ecx() { this->push(0x1f15b0u, this->gp[ecx]); }

    bool is_nonzero_ptr(std::uint32_t ptr) {
        this->flags.logic(ptr & ptr, 4);
        return !this->flags.zf;
    }

    std::uint32_t compute_pool_and_next_cursor(std::uint32_t cursor, std::uint32_t base) {
        this->push(0x1f15c5u, this->gp[esi]);
        this->gp[esi] = cursor + base;
        this->gp[eax] = this->flags.plus(cursor, logic::pool_size_bytes, 4);
        this->push(0x1f15ceu, this->gp[edi]);
        return this->gp[eax];
    }

    std::uint32_t prepare_register_call() {
        this->push(0x1f15d4u, logic::arena_tag_global);
        this->gp[edi] = logic::pool_alignment;
        this->gp[eax] = this->gp[esp] + 0xcu;
        return this->gp[eax];
    }

    void call_register_alloc(std::uint32_t target) {
        this->call_routed(route, 0x1f15eau, 0x1f5edfu, target);
    }

    std::uint32_t pop_edi_and_get_pool_ptr() {
        this->gp[edi] = this->pop(0x1f15efu);
        return this->gp[esi];
    }

    void finish_early() {
        this->gp[ecx] = this->pop(0x1f15f7u);
        this->ret(0x1f15f8u, 0u);
        this->publish(0x1f15f8u);
    }

    void finish_allocated() {
        this->gp[esi] = this->pop(0x1f15f6u);
        this->gp[ecx] = this->pop(0x1f15f7u);
        this->ret(0x1f15f8u, 0u);
        this->publish(0x1f15f8u);
    }

    void loaded(Access a, std::uint32_t, std::uint32_t value) {
        using enum Access;
        if (a == pool_ptr_read || a == arena_cursor_read) this->gp[eax] = value;
        else if (a == arena_base_read) this->gp[ecx] = value;
    }

    void stored(Access, std::uint32_t, std::uint32_t) {}

    void run() {
        Memory<Adapter> memory{*this};
        const auto outcome = logic::early_sound_pool_allocate::run(memory, *this);
        this->reached(unsigned(outcome));
    }
};

template<class State, class Reference, class Route>
bool bridge(State &s, Reference reference, Route route) {
    return run_owner(s, 0x1f15b0u, 0x1f15f8u, reference_mode(), verify_mode(), coverage(), summary(), reference,
        [&](State &v, std::uint32_t *c, Trace<State> *t) { return Adapter<State, Route>(v, c, t, route); });
}
} // namespace halo2::native_early_sound_pool_allocate_detail
