#pragma once
// Boundary adapter for sound channels datum pools allocator, 2284C0
// (native_tu15_sound_channels_pools_allocate_systems.hpp).
// ABI: void () -> RET 0.
// HALO2_REFERENCE_SOUND_CHANNELS_POOLS_ALLOCATE=1 restores the translated body.
// HALO2_VERIFY_SOUND_CHANNELS_POOLS_ALLOCATE=1 records the native run and replays
// the unmodified translated body against it.
#include "physics/native_tu15_sound_channels_pools_allocate_systems.hpp"
#include "physics/native_tu15_pool_startup_port.hpp"
#include <cstddef>
#include <cstdint>

namespace halo2::native_sound_channels_pools_allocate_detail {
using native_object_tick_detail::Trace;
using namespace native_object_tick_detail::boundary;
using native_small_queries_detail::flag;
using native_small_queries_detail::VerifySummary;
using native_small_queries_detail::run_owner;
namespace logic = halo2::native_sound_channels_pools_allocate;
using Access = logic::sound_channels_pools_allocate::Access;
using Outcome = logic::sound_channels_pools_allocate::Outcome;

inline bool reference_mode() { static const bool v = flag("HALO2_REFERENCE_SOUND_CHANNELS_POOLS_ALLOCATE"); return v; }
inline bool verify_mode() { static const bool v = flag("HALO2_VERIFY_SOUND_CHANNELS_POOLS_ALLOCATE"); return v; }
enum Branch : unsigned { both_null, first_only, second_only, both_allocated, branch_count };
static_assert(unsigned(Outcome::both_allocated) + 1u == Branch::branch_count);
inline std::atomic<std::uint64_t> &coverage() { static std::atomic<std::uint64_t> v{0}; return v; }
inline VerifySummary &summary() { static VerifySummary v{"Sound channels pools allocate"}; return v; }

inline constexpr std::uint32_t sites[]{
    0x2284c0u, // alloc_a_ptr_read
    0x2284c6u, // alloc_a_vtable_read
    0x2284d2u, // alloc_a_slot_read
    0x2284f2u, // pool_a_flags_read
    0x2284f2u, // pool_a_flags_write
    0x2284f6u, // alloc_b_ptr_read
    0x2284fcu, // alloc_b_vtable_read
    0x228503u, // pool_a_global_write
    0x22850bu, // alloc_b_slot_read
    0x22852bu, // pool_b_flags_read
    0x22852bu, // pool_b_flags_write
    0x228530u, // pool_b_global_write
};

template<class State, class Route, class InitArray> struct Adapter : halo2::native_pool_startup_detail::PoolStartupPort<State, 0x4900u> {
    Route &route;
    InitArray &init_array;
    Adapter(State &s, std::uint32_t *c, Trace<State> *t, Route &r, InitArray &ia)
        : halo2::native_pool_startup_detail::PoolStartupPort<State, 0x4900u>(s, c, t, {}), route(r), init_array(ia) {}

    std::uint32_t instruction(Access a, std::uint32_t) const { return sites[unsigned(a)]; }

    void prologue_and_push_a(std::uint32_t allocator, std::uint32_t bytes) {
        this->push(0x2284c8u, this->gp[ebx]);
        this->push(0x2284c9u, this->gp[esi]);
        this->push(0x2284cau, this->gp[edi]);
        this->push(0x2284cbu, bytes);
        this->gp[edi] = allocator;
    }

    std::uint32_t call_alloc_a(std::uint32_t target) {
        this->call_routed(route, 0x2284d2u, 0x22cdd4u, target);
        this->gp[esi] = this->gp[eax];
        return this->gp[esi];
    }

    bool is_nonzero_ptr(std::uint32_t ptr) {
        this->flags.logic(ptr & ptr, 4);
        return !this->flags.zf;
    }

    void init_pool_a(std::uint32_t allocator, std::uint32_t name_ptr, std::uint32_t pool,
                     std::uint32_t stride, std::uint32_t count) {
        this->push(0x2284dau, allocator);
        this->push(0x2284dbu, name_ptr);
        this->push(0x2284e0u, pool);
        this->gp[ecx] = this->flags.logic(this->gp[ecx] ^ this->gp[ecx], 4);
        this->gp[edx] = stride;
        this->gp[ebx] = count;
        this->call(0x2284edu, 0x22cdf2u, 0x16d070u, init_array);
    }

    std::uint8_t or_flag_bit(std::uint8_t old_val, std::uint8_t bit) {
        return std::uint8_t(this->flags.logic(std::uint32_t(old_val) | std::uint32_t(bit), 1));
    }

    void push_b_size(std::uint32_t bytes) { this->push(0x2284feu, bytes); }
    void set_edi_allocator(std::uint32_t allocator) { this->gp[edi] = allocator; }

    std::uint32_t call_alloc_b(std::uint32_t target) {
        this->call_routed(route, 0x22850bu, 0x22ce0du, target);
        this->gp[esi] = this->gp[eax];
        return this->gp[esi];
    }

    void init_pool_b(std::uint32_t allocator, std::uint32_t name_ptr, std::uint32_t pool,
                     std::uint32_t stride, std::uint32_t count) {
        this->push(0x228513u, allocator);
        this->push(0x228514u, name_ptr);
        this->push(0x228519u, pool);
        this->gp[ecx] = this->flags.logic(this->gp[ecx] ^ this->gp[ecx], 4);
        this->gp[edx] = stride;
        this->gp[ebx] = count;
        this->call(0x228526u, 0x22ce2bu, 0x16d070u, init_array);
    }

    void pop_edi() { this->gp[edi] = this->pop(0x22852fu); }

    void finish() {
        this->gp[esi] = this->pop(0x228536u);
        this->gp[ebx] = this->pop(0x228537u);
        this->ret(0x228538u, 0u);
        this->publish(0x228538u);
    }

    void loaded(Access a, std::uint32_t, std::uint32_t value) {
        using enum Access;
        if (a == alloc_a_ptr_read || a == alloc_b_ptr_read) this->gp[ecx] = value;
        else if (a == alloc_a_vtable_read) this->gp[eax] = value;
        else if (a == alloc_b_vtable_read) this->gp[edx] = value;
    }

    void stored(Access, std::uint32_t, std::uint32_t) {}

    void run() {
        Memory<Adapter> memory{*this};
        const auto outcome = logic::sound_channels_pools_allocate::run(memory, *this);
        this->reached(unsigned(outcome));
    }
};

template<class State, class Reference, class Route, class InitArray>
bool bridge(State &s, Reference reference, Route route, InitArray init_array) {
    return run_owner(s, 0x22cdc0u, 0x22ce38u, reference_mode(), verify_mode(), coverage(), summary(), reference,
        [&](State &v, std::uint32_t *c, Trace<State> *t) {
            return Adapter<State, Route, InitArray>(v, c, t, route, init_array);
        });
}
} // namespace halo2::native_sound_channels_pools_allocate_detail
