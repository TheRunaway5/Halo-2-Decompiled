#pragma once
// Boundary adapter for startup sound looping table allocator, 220AD0
// (native_tu15_startup_sound_alloc_looping_table_systems.hpp).
// ABI: void () -> al (bool), RET 0. Direct child: 11F5E0. Routed child: 16E600.
// HALO2_REFERENCE_STARTUP_SOUND_ALLOC_LOOPING_TABLE=1 restores the translated body.
// HALO2_VERIFY_STARTUP_SOUND_ALLOC_LOOPING_TABLE=1 records and replays against reference.
#include "audio/native_tu15_startup_sound_alloc_looping_table_systems.hpp"
#include "gameplay/native_tu15_small_queries_common.hpp"

namespace halo2::native_startup_sound_alloc_looping_table_detail {
using native_object_tick_detail::Trace;
using namespace native_object_tick_detail::boundary;
using native_small_queries_detail::flag;
using native_small_queries_detail::VerifySummary;
using native_small_queries_detail::run_owner;
namespace logic = halo2::native_startup_sound_alloc_looping_table;
using Access = logic::startup_sound_alloc_looping_table::Access;
using Outcome = logic::startup_sound_alloc_looping_table::Outcome;

inline bool reference_mode() { static const bool v = flag("HALO2_REFERENCE_STARTUP_SOUND_ALLOC_LOOPING_TABLE"); return v; }
inline bool verify_mode() { static const bool v = flag("HALO2_VERIFY_STARTUP_SOUND_ALLOC_LOOPING_TABLE"); return v; }
enum Branch : unsigned { alloc_failed, allocated_and_reset, branch_count };
static_assert(unsigned(Outcome::allocated_and_reset) + 1u == Branch::branch_count);
inline std::atomic<std::uint64_t> &coverage() { static std::atomic<std::uint64_t> v{0}; return v; }
inline VerifySummary &summary() { static VerifySummary v{"Startup sound alloc looping table"}; return v; }

inline constexpr std::uint32_t sites[]{
    0x220ae6u, 0x220af0u, 0x220af9u,
};
static_assert(sizeof(sites) / sizeof(sites[0]) == unsigned(Access::table_ptr_reload) + 1u);

template<class State, class AllocChild, class Route>
struct Adapter : Port<State> {
    AllocChild &alloc_child;
    Route &route;

    Adapter(State &s, std::uint32_t *c, Trace<State> *t, AllocChild &ac, Route &rt)
        : Port<State>(s, c, t, {}), alloc_child(ac), route(rt) {}

    std::uint32_t instruction(Access a, std::uint32_t) const { return sites[unsigned(a)]; }

    std::uint32_t call_alloc_table(std::uint32_t count, std::uint32_t name, std::uint32_t stride, std::uint32_t target) {
        this->push(0x220ad0u, stride);
        this->push(0x220ad5u, name);
        this->gp[eax] = count;
        this->call(0x220adfu, 0x220ae4u, target, alloc_child);
        return this->gp[eax];
    }
    bool is_nonzero32(std::uint32_t v) {
        this->flags.logic(v & v, 4);
        return !this->flags.zf;
    }
    void push_esi_and_set(std::uint32_t table) {
        this->push(0x220aedu, this->gp[esi]);
        this->gp[esi] = table;
    }
    void call_reset_table(std::uint32_t target) {
        this->call_routed(route, 0x220af4u, 0x220af9u, target);
    }
    void pop_esi() { this->gp[esi] = this->pop(0x220afeu); }
    void finish(std::uint32_t table) {
        this->gp[ecx] = this->flags.logic(this->gp[ecx] ^ this->gp[ecx], 4);
        this->flags.logic(table & table, 4);
        const std::uint32_t bit = this->flags.zf ? 0u : 1u;
        this->gp[ecx] = (this->gp[ecx] & ~0xffu) | bit;
        this->gp[eax] = (this->gp[eax] & ~0xffu) | bit;
        this->ret(0x220b08u, 0u);
        this->publish(0x220b08u);
    }

    void loaded(Access a, std::uint32_t, std::uint32_t v) {
        if (a == Access::table_ptr_reload) this->gp[eax] = v;
    }
    void stored(Access, std::uint32_t, std::uint32_t) {}

    void run() {
        Memory<Adapter> memory{*this};
        const auto outcome = logic::startup_sound_alloc_looping_table::run(memory, *this);
        this->reached(unsigned(outcome));
    }
};

template<class State, class Reference, class AllocChild, class Route>
bool bridge(State &s, Reference reference, AllocChild alloc_child, Route route) {
    return run_owner(s, 0x220ad0u, 0x220b08u, reference_mode(), verify_mode(), coverage(), summary(), reference,
        [&](State &v, std::uint32_t *c, Trace<State> *t) {
            return Adapter<State, AllocChild, Route>(v, c, t, alloc_child, route);
        });
}
} // namespace halo2::native_startup_sound_alloc_looping_table_detail
