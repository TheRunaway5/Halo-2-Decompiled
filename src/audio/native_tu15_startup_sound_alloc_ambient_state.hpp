#pragma once
// Boundary adapter for startup sound ambient state allocator, 1563A0
// (native_tu15_startup_sound_alloc_ambient_state_systems.hpp).
// ABI: void () -> void, RET 0. Routed child: 166A80.
// HALO2_REFERENCE_STARTUP_SOUND_ALLOC_AMBIENT_STATE=1 restores the translated body.
// HALO2_VERIFY_STARTUP_SOUND_ALLOC_AMBIENT_STATE=1 records and replays against reference.
#include "audio/native_tu15_startup_sound_alloc_ambient_state_systems.hpp"
#include "gameplay/native_tu15_small_queries_common.hpp"

namespace halo2::native_startup_sound_alloc_ambient_state_detail {
using native_object_tick_detail::Trace;
using namespace native_object_tick_detail::boundary;
using native_small_queries_detail::flag;
using native_small_queries_detail::VerifySummary;
using native_small_queries_detail::run_owner;
namespace logic = halo2::native_startup_sound_alloc_ambient_state;
using Access = logic::startup_sound_alloc_ambient_state::Access;
using Outcome = logic::startup_sound_alloc_ambient_state::Outcome;

inline bool reference_mode() { static const bool v = flag("HALO2_REFERENCE_STARTUP_SOUND_ALLOC_AMBIENT_STATE"); return v; }
inline bool verify_mode() { static const bool v = flag("HALO2_VERIFY_STARTUP_SOUND_ALLOC_AMBIENT_STATE"); return v; }
enum Branch : unsigned { allocated, branch_count };
static_assert(unsigned(Outcome::allocated) + 1u == Branch::branch_count);
inline std::atomic<std::uint64_t> &coverage() { static std::atomic<std::uint64_t> v{0}; return v; }
inline VerifySummary &summary() { static VerifySummary v{"Startup sound alloc ambient state"}; return v; }

inline constexpr std::uint32_t sites[]{
    0x1563a1u, 0x1563a6u, 0x1563b6u, 0x1563c9u, 0x1563d7u,
};
static_assert(sizeof(sites) / sizeof(sites[0]) == unsigned(Access::output_ptr_write) + 1u);

template<class State, class Route>
struct Adapter : Port<State> {
    Route &route;

    Adapter(State &s, std::uint32_t *c, Trace<State> *t, Route &rt)
        : Port<State>(s, c, t, {}), route(rt) {}

    std::uint32_t instruction(Access a, std::uint32_t) const { return sites[unsigned(a)]; }

    void push_ecx() { this->push(0x1563a0u, this->gp[ecx]); }
    void push_esi() { this->push(0x1563acu, this->gp[esi]); }
    std::uint32_t compute_ptr_and_advance(std::uint32_t off, std::uint32_t base, std::uint32_t sz) {
        this->gp[esi] = off + base;
        this->gp[eax] = this->flags.plus(off, sz, 4);
        return this->gp[esi];
    }
    void push_edi() { this->push(0x1563b5u, this->gp[edi]); }
    std::uint32_t prepare_account_call(std::uint32_t tag) {
        this->push(0x1563bbu, tag);
        this->gp[edi] = 4u;
        this->gp[eax] = this->gp[esp] + 0xcu;
        return this->gp[eax];
    }
    void call_account(std::uint32_t target) {
        this->call_routed(route, 0x1563d1u, 0x1563d6u, target);
    }
    void pop_edi() { this->gp[edi] = this->pop(0x1563d6u); }
    void finish() {
        this->gp[esi] = this->pop(0x1563ddu);
        this->gp[ecx] = this->pop(0x1563deu);
        this->ret(0x1563dfu, 0u);
        this->publish(0x1563dfu);
    }

    void loaded(Access a, std::uint32_t, std::uint32_t v) {
        using enum Access;
        if (a == arena_offset_read) this->gp[eax] = v;
        else if (a == arena_base_read) this->gp[ecx] = v;
    }
    void stored(Access, std::uint32_t, std::uint32_t) {}

    void run() {
        Memory<Adapter> memory{*this};
        const auto outcome = logic::startup_sound_alloc_ambient_state::run(memory, *this);
        this->reached(unsigned(outcome));
    }
};

template<class State, class Reference, class Route>
bool bridge(State &s, Reference reference, Route route) {
    return run_owner(s, 0x1563a0u, 0x1563dfu, reference_mode(), verify_mode(), coverage(), summary(), reference,
        [&](State &v, std::uint32_t *c, Trace<State> *t) {
            return Adapter<State, Route>(v, c, t, route);
        });
}
} // namespace halo2::native_startup_sound_alloc_ambient_state_detail
