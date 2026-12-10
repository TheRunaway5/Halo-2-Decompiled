#pragma once
// Boundary adapter for startup sound streaming buffers allocator, 2131B0
// (native_tu15_startup_sound_alloc_streaming_buffers_systems.hpp).
// ABI: void () -> void, RET 0. Direct child: 33B3AC. Routed: 166A80, 2DBC2E.
// HALO2_REFERENCE_STARTUP_SOUND_ALLOC_STREAMING_BUFFERS=1 restores the translated body.
// HALO2_VERIFY_STARTUP_SOUND_ALLOC_STREAMING_BUFFERS=1 records and replays against reference.
#include "audio/native_tu15_startup_sound_alloc_streaming_buffers_systems.hpp"
#include "gameplay/native_tu15_small_queries_common.hpp"

namespace halo2::native_startup_sound_alloc_streaming_buffers_detail {
using native_object_tick_detail::Trace;
using namespace native_object_tick_detail::boundary;
using native_small_queries_detail::flag;
using native_small_queries_detail::VerifySummary;
using native_small_queries_detail::run_owner;
namespace logic = halo2::native_startup_sound_alloc_streaming_buffers;
using Access = logic::startup_sound_alloc_streaming_buffers::Access;
using Outcome = logic::startup_sound_alloc_streaming_buffers::Outcome;

inline bool reference_mode() { static const bool v = flag("HALO2_REFERENCE_STARTUP_SOUND_ALLOC_STREAMING_BUFFERS"); return v; }
inline bool verify_mode() { static const bool v = flag("HALO2_VERIFY_STARTUP_SOUND_ALLOC_STREAMING_BUFFERS"); return v; }
enum Branch : unsigned { allocated_ok, alloc_failed_reported, branch_count };
static_assert(unsigned(Outcome::alloc_failed_reported) + 1u == Branch::branch_count);
inline std::atomic<std::uint64_t> &coverage() { static std::atomic<std::uint64_t> v{0}; return v; }
inline VerifySummary &summary() { static VerifySummary v{"Startup sound alloc streaming buffers"}; return v; }

inline constexpr std::uint32_t sites[]{
    0x2131b1u, 0x2131b6u, 0x2131c6u, 0x2131d9u, 0x2131f3u, 0x21320au, 0x213210u,
};
static_assert(sizeof(sites) / sizeof(sites[0]) == unsigned(Access::secondary_b_write) + 1u);

template<class State, class VirtualAllocChild, class Route>
struct Adapter : Port<State> {
    VirtualAllocChild &virtual_alloc_child;
    Route &route;

    Adapter(State &s, std::uint32_t *c, Trace<State> *t, VirtualAllocChild &vc, Route &rt)
        : Port<State>(s, c, t, {}), virtual_alloc_child(vc), route(rt) {}

    std::uint32_t instruction(Access a, std::uint32_t) const { return sites[unsigned(a)]; }

    void push_ecx() { this->push(0x2131b0u, this->gp[ecx]); }
    void push_esi() { this->push(0x2131bcu, this->gp[esi]); }
    std::uint32_t compute_ptr_and_advance(std::uint32_t off, std::uint32_t base, std::uint32_t sz) {
        this->gp[esi] = off + base;
        this->gp[eax] = this->flags.plus(off, sz, 4);
        return this->gp[esi];
    }
    void push_edi() { this->push(0x2131c5u, this->gp[edi]); }
    std::uint32_t prepare_account_call(std::uint32_t tag) {
        this->push(0x2131cbu, tag);
        this->gp[edi] = 4u;
        this->gp[eax] = this->gp[esp] + 0xcu;
        return this->gp[eax];
    }
    void call_account(std::uint32_t target) {
        this->call_routed(route, 0x2131e1u, 0x2131e6u, target);
    }
    void push_virtual_alloc_args(std::uint32_t flags, std::uint32_t sz) {
        this->push(0x2131e6u, this->gp[edi]);
        this->push(0x2131e7u, flags);
        this->push(0x2131ecu, sz);
        this->push(0x2131f1u, 0u);
    }
    std::uint32_t call_virtual_alloc(std::uint32_t target) {
        this->call(0x2131f9u, 0x2131feu, target, virtual_alloc_child);
        this->gp[esi] = this->gp[eax];
        return this->gp[esi];
    }
    bool is_zero_esi(std::uint32_t v) {
        this->flags.logic(v & v, 4);
        return this->flags.zf;
    }
    void call_error_report(std::uint32_t target) {
        this->call_routed(route, 0x213204u, 0x213209u, target);
    }
    void pop_edi() { this->gp[edi] = this->pop(0x213209u); }
    void finish() {
        this->gp[esi] = this->pop(0x213216u);
        this->gp[ecx] = this->pop(0x213217u);
        this->ret(0x213218u, 0u);
        this->publish(0x213218u);
    }

    void loaded(Access a, std::uint32_t, std::uint32_t v) {
        using enum Access;
        if (a == arena_offset_read) this->gp[eax] = v;
        else if (a == arena_base_read) this->gp[ecx] = v;
    }
    void stored(Access, std::uint32_t, std::uint32_t) {}

    void run() {
        Memory<Adapter> memory{*this};
        const auto outcome = logic::startup_sound_alloc_streaming_buffers::run(memory, *this);
        this->reached(unsigned(outcome));
    }
};

template<class State, class Reference, class VirtualAllocChild, class Route>
bool bridge(State &s, Reference reference, VirtualAllocChild virtual_alloc_child, Route route) {
    return run_owner(s, 0x2131b0u, 0x213218u, reference_mode(), verify_mode(), coverage(), summary(), reference,
        [&](State &v, std::uint32_t *c, Trace<State> *t) {
            return Adapter<State, VirtualAllocChild, Route>(v, c, t, virtual_alloc_child, route);
        });
}
} // namespace halo2::native_startup_sound_alloc_streaming_buffers_detail
