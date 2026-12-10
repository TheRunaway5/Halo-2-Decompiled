#pragma once
// Boundary adapter for renderer storage globals initializer, 133760
// (native_tu15_renderer_storage_globals_initialize_systems.hpp).
// ABI: void () -> RET 0.
// HALO2_REFERENCE_RENDERER_STORAGE_GLOBALS_INITIALIZE=1 restores the translated body.
// HALO2_VERIFY_RENDERER_STORAGE_GLOBALS_INITIALIZE=1 records the native run and replays
// the unmodified translated body against it.
#include "physics/native_tu15_renderer_storage_globals_initialize_systems.hpp"
#include "gameplay/native_tu15_small_queries_common.hpp"
#include <cstddef>
#include <cstdint>

namespace halo2::native_renderer_storage_globals_initialize_detail {
using native_object_tick_detail::Trace;
using namespace native_object_tick_detail::boundary;
using native_small_queries_detail::flag;
using native_small_queries_detail::VerifySummary;
using native_small_queries_detail::run_owner;
namespace logic = halo2::native_renderer_storage_globals_initialize;
using Access = logic::renderer_storage_globals_initialize::Access;
using Outcome = logic::renderer_storage_globals_initialize::Outcome;

inline bool reference_mode() { static const bool v = flag("HALO2_REFERENCE_RENDERER_STORAGE_GLOBALS_INITIALIZE"); return v; }
inline bool verify_mode() { static const bool v = flag("HALO2_VERIFY_RENDERER_STORAGE_GLOBALS_INITIALIZE"); return v; }
enum Branch : unsigned { allocated_ok, alloc_failed_then_initialized, branch_count };
static_assert(unsigned(Outcome::alloc_failed_then_initialized) + 1u == Branch::branch_count);
inline std::atomic<std::uint64_t> &coverage() { static std::atomic<std::uint64_t> v{0}; return v; }
inline VerifySummary &summary() { static VerifySummary v{"Renderer storage globals initialize"}; return v; }

inline constexpr std::uint32_t sites[]{
    0x133787u, // primary_lim0_write
    0x13378cu, // primary_lim1_write
    0x133791u, // primary_lim2_write
    0x133796u, // primary_lim3_write
    0x13379bu, // primary_lim4_write
    0x1337a2u, // primary_lim5_write
    0x1337a9u, // secondary_lim0_write
    0x1337b0u, // secondary_lim1_write
    0x1337b5u, // secondary_lim2_write
    0x1337bau, // secondary_lim3_write
    0x1337bfu, // secondary_lim4_write
    0x1337c6u, // secondary_lim5_write
    0x1337e6u, // backing_buffer_write
    0x1337f1u, // backing_buffer_read
};

template<class State, class Route, class InitPool> struct Adapter : Port<State> {
    Route &route;
    InitPool &init_pool;
    Adapter(State &s, std::uint32_t *c, Trace<State> *t, Route &r, InitPool &ip)
        : Port<State>(s, c, t, {}), route(r), init_pool(ip) {}

    std::uint32_t instruction(Access a, std::uint32_t) const { return sites[unsigned(a)]; }
    std::uint32_t esp_off(std::uint32_t d) const { return this->gp[esp] + d; }

    void prologue_and_push_alloc_args() {
        this->gp[esp] = this->flags.minus(this->gp[esp], logic::stack_frame_bytes, 4);
        this->push(0x133763u, this->gp[ebx]);
        this->push(0x133764u, this->gp[esi]);
        this->push(0x133765u, logic::backing_alloc_align);
        this->push(0x133767u, logic::backing_alloc_flags);
        this->gp[edx] = logic::primary_limit_a;
        this->gp[ecx] = logic::primary_limit_opt;
        this->gp[eax] = logic::primary_limit_b;
        this->push(0x13377bu, logic::backing_alloc_bytes);
        this->gp[esi] = logic::primary_limit_0;
        this->push(0x133785u, logic::backing_alloc_tag);
    }

    std::uint32_t call_backing_alloc(std::uint32_t target) {
        this->call_routed(route, 0x1337cbu, 0x134b70u, target);
        this->gp[esi] = this->gp[eax];
        return this->gp[esi];
    }

    bool is_null_block(std::uint32_t block) {
        this->flags.logic(block & block, 4);
        return this->flags.zf;
    }

    void call_fail_handler(std::uint32_t target) {
        this->call_routed(route, 0x1337d6u, 0x134b7bu, target);
    }

    void prepare_primary_pool(std::uint32_t block, std::uint32_t pool_addr) {
        this->gp[ecx] = block;
        this->gp[eax] = this->gp[esp] + 0x8u;
        this->gp[ebx] = pool_addr;
    }

    void call_init_primary() {
        this->call(0x1337ecu, 0x134b91u, 0x1360f0u, init_pool);
    }

    void prepare_secondary_pool(std::uint32_t base, std::uint32_t pool_addr) {
        this->gp[ecx] = this->flags.plus(base, logic::secondary_buffer_offset, 4);
        this->gp[eax] = this->gp[esp] + 0x14u;
        this->gp[ebx] = pool_addr;
    }

    void call_init_secondary() {
        this->call(0x133806u, 0x134babu, 0x1360f0u, init_pool);
    }

    void finish() {
        this->gp[esi] = this->pop(0x13380bu);
        this->gp[ebx] = this->pop(0x13380cu);
        this->gp[esp] = this->flags.plus(this->gp[esp], logic::stack_frame_bytes, 4);
        this->ret(0x133810u, 0u);
        this->publish(0x133810u);
    }

    void loaded(Access a, std::uint32_t, std::uint32_t value) {
        if (a == Access::backing_buffer_read) this->gp[ecx] = value;
    }

    void stored(Access, std::uint32_t, std::uint32_t) {}

    void run() {
        Memory<Adapter> memory{*this};
        const auto outcome = logic::renderer_storage_globals_initialize::run(memory, *this);
        this->reached(unsigned(outcome));
    }
};

template<class State, class Reference, class Route, class InitPool>
bool bridge(State &s, Reference reference, Route route, InitPool init_pool) {
    return run_owner(s, 0x133760u, 0x133810u, reference_mode(), verify_mode(), coverage(), summary(), reference,
        [&](State &v, std::uint32_t *c, Trace<State> *t) {
            return Adapter<State, Route, InitPool>(v, c, t, route, init_pool);
        });
}
} // namespace halo2::native_renderer_storage_globals_initialize_detail
