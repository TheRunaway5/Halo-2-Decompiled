#pragma once
// Boundary adapter for early subsystem pools initializer, 1C5F00
// (native_tu15_early_subsystem_pools_initialize_systems.hpp).
// ABI: void () -> RET 0.
// HALO2_REFERENCE_EARLY_SUBSYSTEM_POOLS_INITIALIZE=1 restores the translated body.
// HALO2_VERIFY_EARLY_SUBSYSTEM_POOLS_INITIALIZE=1 records the native run and replays
// the unmodified translated body against it.
#include "physics/native_tu15_early_subsystem_pools_initialize_systems.hpp"
#include "gameplay/native_tu15_small_queries_common.hpp"
#include <cstddef>
#include <cstdint>

namespace halo2::native_early_subsystem_pools_initialize_detail {
using native_object_tick_detail::Trace;
using namespace native_object_tick_detail::boundary;
using native_small_queries_detail::flag;
using native_small_queries_detail::VerifySummary;
using native_small_queries_detail::run_owner;
namespace logic = halo2::native_early_subsystem_pools_initialize;
using Access = logic::early_subsystem_pools_initialize::Access;
using Outcome = logic::early_subsystem_pools_initialize::Outcome;

inline bool reference_mode() { static const bool v = flag("HALO2_REFERENCE_EARLY_SUBSYSTEM_POOLS_INITIALIZE"); return v; }
inline bool verify_mode() { static const bool v = flag("HALO2_VERIFY_EARLY_SUBSYSTEM_POOLS_INITIALIZE"); return v; }
enum Branch : unsigned { initialized, branch_count };
static_assert(unsigned(Outcome::initialized) + 1u == Branch::branch_count);
inline std::atomic<std::uint64_t> &coverage() { static std::atomic<std::uint64_t> v{0}; return v; }
inline VerifySummary &summary() { static VerifySummary v{"Early subsystem pools initialize"}; return v; }

inline constexpr std::uint32_t sites[]{
    0x1c5f01u, // arena_cursor_read
    0x1c5f06u, // arena_base_read
    0x1c5f18u, // arena_cursor_write
    0x1c5f26u, // local_size_write
    0x1c5f2fu, // early_pool_ptr_write
    0x1c5f35u, // early_pool_zero_write
};

template<class State, class Route, class SoundPoolInit> struct Adapter : Port<State> {
    Route &route;
    SoundPoolInit &sound_pool_init;
    Adapter(State &s, std::uint32_t *c, Trace<State> *t, Route &r, SoundPoolInit &sp)
        : Port<State>(s, c, t, {}), route(r), sound_pool_init(sp) {}

    std::uint32_t instruction(Access a, std::uint32_t) const { return sites[unsigned(a)]; }

    void push_ecx() { this->push(0x1c5f00u, this->gp[ecx]); }

    std::uint32_t compute_slot_and_next_cursor(std::uint32_t cursor, std::uint32_t base) {
        this->push(0x1c5f0cu, this->gp[esi]);
        this->push(0x1c5f0du, this->gp[edi]);
        this->gp[edi] = logic::root_slot_bytes;
        this->gp[esi] = cursor + base;
        this->gp[eax] = this->flags.plus(cursor, this->gp[edi], 4);
        return this->gp[eax];
    }

    std::uint32_t prepare_register_call() {
        this->push(0x1c5f1du, logic::arena_tag_global);
        this->gp[eax] = this->gp[esp] + 0xcu;
        return this->gp[eax];
    }

    void call_register_alloc(std::uint32_t target) {
        this->call_routed(route, 0x1c5f2au, 0x1cb15fu, target);
    }

    std::uint32_t slot_ptr() const { return this->gp[esi]; }

    void call_early_sound_pool() {
        this->call(0x1c5f3bu, 0x1cb170u, 0x1f15b0u, sound_pool_init);
    }

    void call_startup_initializers(std::uint32_t a, std::uint32_t b, std::uint32_t c, std::uint32_t d) {
        this->call_routed(route, 0x1c5f40u, 0x1cb175u, a);
        this->call_routed(route, 0x1c5f45u, 0x1cb17au, b);
        this->call_routed(route, 0x1c5f4au, 0x1cb17fu, c);
        this->call_routed(route, 0x1c5f4fu, 0x1cb184u, d);
    }

    void finish() {
        this->gp[edi] = this->pop(0x1c5f54u);
        this->gp[esi] = this->pop(0x1c5f55u);
        this->gp[ecx] = this->pop(0x1c5f56u);
        this->ret(0x1c5f57u, 0u);
        this->publish(0x1c5f57u);
    }

    void loaded(Access a, std::uint32_t, std::uint32_t value) {
        using enum Access;
        if (a == arena_cursor_read) this->gp[eax] = value;
        else if (a == arena_base_read) this->gp[ecx] = value;
    }

    void stored(Access, std::uint32_t, std::uint32_t) {}

    void run() {
        Memory<Adapter> memory{*this};
        const auto outcome = logic::early_subsystem_pools_initialize::run(memory, *this);
        this->reached(unsigned(outcome));
    }
};

template<class State, class Reference, class Route, class SoundPoolInit>
bool bridge(State &s, Reference reference, Route route, SoundPoolInit sound_pool_init) {
    return run_owner(s, 0x1c5f00u, 0x1c5f57u, reference_mode(), verify_mode(), coverage(), summary(), reference,
        [&](State &v, std::uint32_t *c, Trace<State> *t) {
            return Adapter<State, Route, SoundPoolInit>(v, c, t, route, sound_pool_init);
        });
}
} // namespace halo2::native_early_subsystem_pools_initialize_detail
