#pragma once
// Boundary adapter for sound voices datum pool allocator, 1D2620
// (native_tu15_sound_voices_pool_allocate_systems.hpp).
// ABI: void () -> RET 0.
// HALO2_REFERENCE_SOUND_VOICES_POOL_ALLOCATE=1 restores the translated body.
// HALO2_VERIFY_SOUND_VOICES_POOL_ALLOCATE=1 records the native run and replays
// the unmodified translated body against it.
#include "physics/native_tu15_sound_voices_pool_allocate_systems.hpp"
#include "physics/native_tu15_pool_startup_port.hpp"
#include <cstddef>
#include <cstdint>

namespace halo2::native_sound_voices_pool_allocate_detail {
using native_object_tick_detail::Trace;
using namespace native_object_tick_detail::boundary;
using native_small_queries_detail::flag;
using native_small_queries_detail::VerifySummary;
using native_small_queries_detail::run_owner;
namespace logic = halo2::native_sound_voices_pool_allocate;
using Access = logic::sound_voices_pool_allocate::Access;
using Outcome = logic::sound_voices_pool_allocate::Outcome;

inline bool reference_mode() { static const bool v = flag("HALO2_REFERENCE_SOUND_VOICES_POOL_ALLOCATE"); return v; }
inline bool verify_mode() { static const bool v = flag("HALO2_VERIFY_SOUND_VOICES_POOL_ALLOCATE"); return v; }
enum Branch : unsigned { alloc_null, allocated_and_initialized, branch_count };
static_assert(unsigned(Outcome::allocated_and_initialized) + 1u == Branch::branch_count);
inline std::atomic<std::uint64_t> &coverage() { static std::atomic<std::uint64_t> v{0}; return v; }
inline VerifySummary &summary() { static VerifySummary v{"Sound voices pool allocate"}; return v; }

inline constexpr std::uint32_t sites[]{
    0x1d2620u, // allocator_ptr_read
    0x1d2626u, // vtable_ptr_read
    0x1d2631u, // vtable_alloc_slot_read
    0x1d2655u, // pool_flags_read
    0x1d2655u, // pool_flags_write
    0x1d265bu, // voices_pool_write
};

template<class State, class Route, class InitArray> struct Adapter : halo2::native_pool_startup_detail::PoolStartupPort<State, 0x48c0u> {
    Route &route;
    InitArray &init_array;
    Adapter(State &s, std::uint32_t *c, Trace<State> *t, Route &r, InitArray &ia)
        : halo2::native_pool_startup_detail::PoolStartupPort<State, 0x48c0u>(s, c, t, {}), route(r), init_array(ia) {}

    std::uint32_t instruction(Access a, std::uint32_t) const { return sites[unsigned(a)]; }

    void push_regs_and_alloc_size(std::uint32_t allocator, std::uint32_t bytes) {
        this->push(0x1d2628u, this->gp[esi]);
        this->push(0x1d2629u, this->gp[edi]);
        this->push(0x1d262au, bytes);
        this->gp[edi] = allocator;
    }

    std::uint32_t call_alloc(std::uint32_t target) {
        this->call_routed(route, 0x1d2631u, 0x1d6ef3u, target);
        this->gp[esi] = this->gp[eax];
        return this->gp[esi];
    }

    bool is_nonzero_ptr(std::uint32_t ptr) {
        this->flags.logic(ptr & ptr, 4);
        return !this->flags.zf;
    }

    void init_datum_array(std::uint32_t allocator, std::uint32_t name_ptr, std::uint32_t pool,
                          std::uint32_t align, std::uint32_t stride, std::uint32_t count) {
        this->push(0x1d2639u, this->gp[ebx]);
        this->push(0x1d263au, allocator);
        this->push(0x1d263bu, name_ptr);
        this->push(0x1d2640u, pool);
        this->gp[ecx] = align;
        this->gp[edx] = stride;
        this->gp[ebx] = count;
        this->call(0x1d2650u, 0x1d6f15u, 0x16d070u, init_array);
    }

    std::uint8_t or_flag_bit(std::uint8_t old_val, std::uint8_t bit) {
        return std::uint8_t(this->flags.logic(std::uint32_t(old_val) | std::uint32_t(bit), 1));
    }

    void pop_ebx() { this->gp[ebx] = this->pop(0x1d2659u); }
    void pop_edi() { this->gp[edi] = this->pop(0x1d265au); }

    void finish() {
        this->gp[esi] = this->pop(0x1d2661u);
        this->ret(0x1d2662u, 0u);
        this->publish(0x1d2662u);
    }

    void loaded(Access a, std::uint32_t, std::uint32_t value) {
        using enum Access;
        if (a == allocator_ptr_read) this->gp[ecx] = value;
        else if (a == vtable_ptr_read) this->gp[eax] = value;
    }

    void stored(Access, std::uint32_t, std::uint32_t) {}

    void run() {
        Memory<Adapter> memory{*this};
        const auto outcome = logic::sound_voices_pool_allocate::run(memory, *this);
        this->reached(unsigned(outcome));
    }
};

template<class State, class Reference, class Route, class InitArray>
bool bridge(State &s, Reference reference, Route route, InitArray init_array) {
    return run_owner(s, 0x1d6ee0u, 0x1d6f22u, reference_mode(), verify_mode(), coverage(), summary(), reference,
        [&](State &v, std::uint32_t *c, Trace<State> *t) {
            return Adapter<State, Route, InitArray>(v, c, t, route, init_array);
        });
}
} // namespace halo2::native_sound_voices_pool_allocate_detail
