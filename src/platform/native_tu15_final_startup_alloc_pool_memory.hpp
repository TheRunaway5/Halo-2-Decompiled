#pragma once
// Boundary adapter for final startup alloc pool memory (149630).
#include "gameplay/native_tu15_small_queries_common.hpp"
#include "platform/native_tu15_final_startup_alloc_pool_memory_systems.hpp"
#include <atomic>
#include <cstdint>

namespace halo2::native_final_startup_alloc_pool_memory_detail {
using native_object_tick_detail::Trace;
using namespace native_object_tick_detail::boundary;
using native_small_queries_detail::flag;
using native_small_queries_detail::run_owner;
using native_small_queries_detail::VerifySummary;
namespace logic = halo2::native_final_startup_alloc_pool_memory;
using Access = logic::Access;

inline bool reference_mode() { static const bool v = flag("HALO2_REFERENCE_FINAL_STARTUP_ALLOC_POOL_MEMORY"); return v; }
inline bool verify_mode() { static const bool v = flag("HALO2_VERIFY_FINAL_STARTUP_ALLOC_POOL_MEMORY"); return v; }

enum Branch : unsigned { alloc_failed, alloc_succeeded, branch_count };

inline std::atomic<std::uint64_t> &coverage() { static std::atomic<std::uint64_t> v{0}; return v; }
inline VerifySummary &summary() { static VerifySummary v{"Final startup alloc pool memory"}; return v; }

inline constexpr std::uint32_t sites[]{ 0x14964eu, 0x149666u, 0x14966du, 0x149670u };
static_assert(sizeof(sites) / sizeof(sites[0]) == unsigned(Access::aligned_pool_write) + 1u);

template<class State, class Route>
struct Adapter : Port<State> {
    Route &route;
    Adapter(State &s, std::uint32_t *c, Trace<State> *t, Route &r) : Port<State>(s, c, t, {}), route(r) {}

    std::uint32_t instruction(Access a, std::uint32_t) const { return sites[unsigned(a)]; }

    std::uint32_t call_virtual_alloc() {
        auto &gp = this->gp;
        this->push(0x149630u, gp[Register::esi]);
        this->push(0x149631u, logic::virtual_alloc_protect);
        this->push(0x149633u, logic::virtual_alloc_flags);
        this->push(0x149638u, logic::virtual_alloc_size);
        gp[Register::esi] = this->flags.logic(gp[Register::esi] ^ gp[Register::esi], 4);
        this->push(0x14963fu, gp[Register::esi]);
        this->call(0x149640u, 0x149645u, logic::virtual_alloc_target,
                   [&](State &v) { route(v, logic::virtual_alloc_target, 0x149640u); });
        this->flags.logic(gp[Register::eax] & gp[Register::eax], 4);
        return gp[Register::eax];
    }
    void call_oom_handler() {
        this->call(0x149649u, 0x14964eu, logic::oom_handler_target,
                   [&](State &v) { route(v, logic::oom_handler_target, 0x149649u); });
    }
    std::uint32_t align_page(std::uint32_t raw) {
        auto &gp = this->gp;
        gp[Register::ecx] = raw + 0x1000u;
        gp[Register::ecx] = this->flags.logic(gp[Register::ecx] & 0xfffff000u, 4);
        return gp[Register::ecx];
    }
    std::uint32_t compute_delta(std::uint32_t aligned, std::uint32_t raw) {
        this->gp[Register::edx] = this->flags.minus(aligned, raw, 4);
        return this->gp[Register::edx];
    }
    void return_failed() {
        this->gp[Register::esi] = this->pop(0x149654u);
        this->ret(0x149655u, 0u);
        this->publish(0x149655u);
    }
    void return_succeeded() {
        this->gp[Register::esi] = this->pop(0x149676u);
        this->ret(0x149677u, 0u);
        this->publish(0x149677u);
    }
    void mark_alloc_failed() { this->reached(Branch::alloc_failed); }
    void mark_alloc_succeeded() { this->reached(Branch::alloc_succeeded); }
    using Port<State>::read;
    template<unsigned N, class A>
    std::uint32_t read(A a, std::uint32_t addr) {
        const auto v = Port<State>::read(this->instruction(a, addr), addr, N);
        if constexpr (requires(Adapter &self) { self.loaded(a, addr, N, v); }) this->loaded(a, addr, N, v);
        return v;
    }
    template<unsigned N, class A>
    void write(A a, std::uint32_t addr, std::uint32_t val) {
        Port<State>::store(this->instruction(a, addr), addr, N, val);
    }
    void run() {
        logic::Runtime::run(*this);
    }
};

template<class State, class Reference, class Route>
bool bridge(State &s, Reference reference, Route route) {
    return run_owner(s, 0x149630u, 0x149677u, reference_mode(), verify_mode(), coverage(), summary(), reference,
                     [&](State &v, std::uint32_t *c, Trace<State> *t) { return Adapter<State, Route>(v, c, t, route); });
}

} // namespace halo2::native_final_startup_alloc_pool_memory_detail
