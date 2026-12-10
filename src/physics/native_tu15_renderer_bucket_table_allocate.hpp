#pragma once
// Boundary adapter for renderer bucket table allocator, 165740
// (native_tu15_renderer_bucket_table_allocate_systems.hpp).
// ABI: EDI = capacity, ESI = table_ptr -> EAX = table_ptr (RET 0).
// HALO2_REFERENCE_RENDERER_BUCKET_TABLE_ALLOCATE=1 restores the translated body.
// HALO2_VERIFY_RENDERER_BUCKET_TABLE_ALLOCATE=1 records the native run and replays
// the unmodified translated body against it.
#include "physics/native_tu15_renderer_bucket_table_allocate_systems.hpp"
#include "gameplay/native_tu15_small_queries_common.hpp"
#include <cstddef>
#include <cstdint>

namespace halo2::native_renderer_bucket_table_allocate_detail {
using native_object_tick_detail::Trace;
using namespace native_object_tick_detail::boundary;
using native_small_queries_detail::flag;
using native_small_queries_detail::VerifySummary;
using native_small_queries_detail::run_owner;
namespace logic = halo2::native_renderer_bucket_table_allocate;
using Access = logic::renderer_bucket_table_allocate::Access;
using Outcome = logic::renderer_bucket_table_allocate::Outcome;

inline bool reference_mode() { static const bool v = flag("HALO2_REFERENCE_RENDERER_BUCKET_TABLE_ALLOCATE"); return v; }
inline bool verify_mode() { static const bool v = flag("HALO2_VERIFY_RENDERER_BUCKET_TABLE_ALLOCATE"); return v; }
enum Branch : unsigned { allocated, branch_count };
static_assert(unsigned(Outcome::allocated) + 1u == Branch::branch_count);
inline std::atomic<std::uint64_t> &coverage() { static std::atomic<std::uint64_t> v{0}; return v; }
inline VerifySummary &summary() { static VerifySummary v{"Renderer bucket table allocate"}; return v; }

inline constexpr std::uint32_t sites[]{
    0x165753u, // hashes_a_write
    0x16575cu, // indices_a_write
    0x16575fu, // capacity_write
    0x165767u, // hashes_b_write
    0x165773u, // indices_b_write
};

template<class State, class Route> struct Adapter : Port<State> {
    Route &route;
    Adapter(State &s, std::uint32_t *c, Trace<State> *t, Route &r)
        : Port<State>(s, c, t, {}), route(r) {}

    std::uint32_t instruction(Access a, std::uint32_t) const { return sites[unsigned(a)]; }
    std::uint32_t table_ptr() const { return this->gp[esi]; }
    std::uint32_t capacity() const { return this->gp[edi]; }

    void prologue() {
        this->push(0x165740u, this->gp[ebx]);
        this->push(0x165741u, this->gp[ebp]);
        this->gp[ebx] = this->gp[edi] * 4u;
        this->push(0x165749u, this->gp[ebx]);
    }

    std::uint32_t alloc_hashes_a(std::uint32_t target) {
        this->call_routed(route, 0x16574au, 0x166b2fu, target);
        return this->gp[eax];
    }

    void push_word_bytes_for_indices_a() {
        this->gp[ebp] = this->gp[edi] + this->gp[edi];
        this->push(0x165752u, this->gp[ebp]);
    }

    std::uint32_t call_alloc_indices_a(std::uint32_t target) {
        this->call_routed(route, 0x165756u, 0x166b3bu, target);
        return this->gp[eax];
    }

    void push_dword_bytes_for_hashes_b() {
        this->push(0x16575bu, this->gp[ebx]);
    }

    std::uint32_t call_alloc_hashes_b(std::uint32_t target) {
        this->call_routed(route, 0x165761u, 0x166b46u, target);
        return this->gp[eax];
    }

    void push_word_bytes_for_indices_b() {
        this->push(0x165766u, this->gp[ebp]);
    }

    std::uint32_t call_alloc_indices_b(std::uint32_t target) {
        this->call_routed(route, 0x16576au, 0x166b4fu, target);
        return this->gp[eax];
    }

    void cleanup_args_and_pop_ebp() {
        this->gp[esp] = this->flags.plus(this->gp[esp], logic::cdecl_arg_cleanup_bytes, 4);
        this->gp[ebp] = this->pop(0x165772u);
    }

    void finish() {
        this->gp[eax] = this->gp[esi];
        this->gp[ebx] = this->pop(0x165778u);
        this->ret(0x165779u, 0u);
        this->publish(0x165779u);
    }

    void loaded(Access, std::uint32_t, std::uint32_t) {}
    void stored(Access, std::uint32_t, std::uint32_t) {}

    void run() {
        Memory<Adapter> memory{*this};
        const auto outcome = logic::renderer_bucket_table_allocate::run(memory, *this);
        this->reached(unsigned(outcome));
    }
};

template<class State, class Reference, class Route>
bool bridge(State &s, Reference reference, Route route) {
    return run_owner(s, 0x165740u, 0x165779u, reference_mode(), verify_mode(), coverage(), summary(), reference,
        [&](State &v, std::uint32_t *c, Trace<State> *t) { return Adapter<State, Route>(v, c, t, route); });
}
} // namespace halo2::native_renderer_bucket_table_allocate_detail
