#pragma once
// Boundary adapter for sound channels datum pools disposer, 228540
// (native_tu15_sound_channels_pools_dispose_systems.hpp).
// ABI: void () -> RET 0.
// HALO2_REFERENCE_SOUND_CHANNELS_POOLS_DISPOSE=1 restores the translated body.
// HALO2_VERIFY_SOUND_CHANNELS_POOLS_DISPOSE=1 records the native run and replays
// the unmodified translated body against it.
#include "physics/native_tu15_sound_channels_pools_dispose_systems.hpp"
#include "physics/native_tu15_pool_startup_port.hpp"
#include <cstddef>
#include <cstdint>

namespace halo2::native_sound_channels_pools_dispose_detail {
using native_object_tick_detail::Trace;
using namespace native_object_tick_detail::boundary;
using native_small_queries_detail::flag;
using native_small_queries_detail::VerifySummary;
using native_small_queries_detail::run_owner;
namespace logic = halo2::native_sound_channels_pools_dispose;
using Access = logic::sound_channels_pools_dispose::Access;
using Outcome = logic::sound_channels_pools_dispose::Outcome;

inline bool reference_mode() { static const bool v = flag("HALO2_REFERENCE_SOUND_CHANNELS_POOLS_DISPOSE"); return v; }
inline bool verify_mode() { static const bool v = flag("HALO2_VERIFY_SOUND_CHANNELS_POOLS_DISPOSE"); return v; }
enum Branch : unsigned { neither_freed, first_freed_only, second_freed_only, both_freed, branch_count };
static_assert(unsigned(Outcome::both_freed) + 1u == Branch::branch_count);
inline std::atomic<std::uint64_t> &coverage() { static std::atomic<std::uint64_t> v{0}; return v; }
inline VerifySummary &summary() { static VerifySummary v{"Sound channels pools dispose"}; return v; }

inline constexpr std::uint32_t sites[]{
    0x228542u, // pool_a_ptr_read
    0x228548u, // pool_a_allocator_read
    0x228559u, // pool_a_clear_write
    0x22855du, // pool_a_vtable_read
    0x228562u, // pool_a_free_slot_read
    0x228565u, // pool_b_ptr_read
    0x22856bu, // pool_b_allocator_read
    0x228579u, // pool_b_clear_write
    0x22857du, // pool_b_vtable_read
    0x228582u, // pool_b_free_slot_read
    0x228587u, // pool_a_clear_global_write
    0x22858du, // pool_b_clear_global_write
};

template<class State, class Route> struct Adapter : halo2::native_pool_startup_detail::PoolStartupPort<State, 0x4900u> {
    Route &route;
    Adapter(State &s, std::uint32_t *c, Trace<State> *t, Route &r)
        : halo2::native_pool_startup_detail::PoolStartupPort<State, 0x4900u>(s, c, t, {}), route(r) {}

    std::uint32_t instruction(Access a, std::uint32_t) const { return sites[unsigned(a)]; }

    void push_ebx_esi() {
        this->push(0x228540u, this->gp[ebx]);
        this->push(0x228541u, this->gp[esi]);
    }

    bool prepare_clear_a(std::uint32_t pool, std::uint32_t alloc, std::uint32_t count) {
        this->push(0x22854bu, this->gp[edi]);
        this->gp[eax] = this->flags.logic(this->gp[eax] ^ this->gp[eax], 4);
        this->gp[ebx] = this->flags.logic(this->gp[ebx] ^ this->gp[ebx], 4);
        this->flags.minus(alloc, this->gp[ebx], 4);
        this->gp[ecx] = count;
        this->gp[edi] = pool;
        return !this->flags.zf;
    }

    bool has_remaining_dwords() const { return this->gp[ecx] != 0u; }
    std::uint32_t cursor_ptr() const { return this->gp[edi]; }

    void step_clear_cursor() {
        const std::uint32_t delta = (this->s.other_flags & 1024u) ? 0xfffffffcu : 4u;
        this->gp[edi] += delta;
        --this->gp[ecx];
    }

    void push_and_set_this_a(std::uint32_t pool, std::uint32_t alloc) {
        this->push(0x22855fu, pool);
        this->gp[ecx] = alloc;
    }

    void call_free_a(std::uint32_t target) {
        this->call_routed(route, 0x228562u, 0x22ce65u, target);
    }

    bool prepare_clear_b(std::uint32_t pool, std::uint32_t alloc, std::uint32_t count) {
        this->gp[eax] = this->flags.logic(this->gp[eax] ^ this->gp[eax], 4);
        this->flags.minus(alloc, this->gp[ebx], 4);
        this->gp[ecx] = count;
        this->gp[edi] = pool;
        return !this->flags.zf;
    }

    void push_and_set_this_b(std::uint32_t pool, std::uint32_t alloc) {
        this->push(0x22857fu, pool);
        this->gp[ecx] = alloc;
    }

    void call_free_b(std::uint32_t target) {
        this->call_routed(route, 0x228582u, 0x22ce85u, target);
    }

    void pop_edi_esi() {
        this->gp[edi] = this->pop(0x228585u);
        this->gp[esi] = this->pop(0x228586u);
    }

    void finish() {
        this->gp[ebx] = this->pop(0x228593u);
        this->ret(0x228594u, 0u);
        this->publish(0x228594u);
    }

    void loaded(Access a, std::uint32_t, std::uint32_t value) {
        using enum Access;
        if (a == pool_a_ptr_read || a == pool_b_ptr_read) this->gp[esi] = value;
        else if (a == pool_a_allocator_read || a == pool_b_allocator_read) this->gp[edx] = value;
        else if (a == pool_a_vtable_read || a == pool_b_vtable_read) this->gp[eax] = value;
    }

    void stored(Access, std::uint32_t, std::uint32_t) {}

    void run() {
        Memory<Adapter> memory{*this};
        const auto outcome = logic::sound_channels_pools_dispose::run(memory, *this);
        this->reached(unsigned(outcome));
    }
};

template<class State, class Reference, class Route>
bool bridge(State &s, Reference reference, Route route) {
    return run_owner(s, 0x22ce40u, 0x22ce94u, reference_mode(), verify_mode(), coverage(), summary(), reference,
        [&](State &v, std::uint32_t *c, Trace<State> *t) { return Adapter<State, Route>(v, c, t, route); });
}
} // namespace halo2::native_sound_channels_pools_dispose_detail
