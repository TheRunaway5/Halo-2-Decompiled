#pragma once
// Boundary adapter for final startup alloc effects flag (22C980).
#include "gameplay/native_tu15_small_queries_common.hpp"
#include "platform/native_tu15_final_startup_alloc_effects_flag_systems.hpp"
#include <atomic>
#include <cstdint>

namespace halo2::native_final_startup_alloc_effects_flag_detail {
using native_object_tick_detail::Trace;
using namespace native_object_tick_detail::boundary;
using native_small_queries_detail::flag;
using native_small_queries_detail::run_owner;
using native_small_queries_detail::VerifySummary;
namespace logic = halo2::native_final_startup_alloc_effects_flag;
using Access = logic::Access;

inline bool reference_mode() { static const bool v = flag("HALO2_REFERENCE_FINAL_STARTUP_ALLOC_EFFECTS_FLAG"); return v; }
inline bool verify_mode() { static const bool v = flag("HALO2_VERIFY_FINAL_STARTUP_ALLOC_EFFECTS_FLAG"); return v; }

enum Branch : unsigned { allocated, branch_count };

inline std::atomic<std::uint64_t> &coverage() { static std::atomic<std::uint64_t> v{0}; return v; }
inline VerifySummary &summary() { static VerifySummary v{"Final startup alloc effects flag"}; return v; }

inline constexpr std::uint32_t sites[]{ 0x22c981u, 0x22c986u, 0x22c998u, 0x22c9a6u, 0x22c9b0u };
static_assert(sizeof(sites) / sizeof(sites[0]) == unsigned(Access::ptr_write) + 1u);

template<class State, class Route>
struct Adapter : Port<State> {
    Route &route;
    Adapter(State &s, std::uint32_t *c, Trace<State> *t, Route &r) : Port<State>(s, c, t, {}), route(r) {}

    std::uint32_t instruction(Access a, std::uint32_t) const { return sites[unsigned(a)]; }
    void loaded(Access a, std::uint32_t, unsigned, std::uint32_t v) {
        if (a == Access::cursor_read) this->gp[Register::eax] = v;
        else if (a == Access::base_read) this->gp[Register::ecx] = v;
    }

    std::uint32_t esp_off(std::uint32_t off) const { return this->gp[Register::esp] + off; }
    std::uint32_t current_eax() const { return this->gp[Register::eax]; }
    void push_ecx() { this->push(0x22c980u, this->gp[Register::ecx]); }
    std::uint32_t push_esi_edi_bump(std::uint32_t cur, std::uint32_t base) {
        auto &gp = this->gp;
        this->push(0x22c98cu, gp[Register::esi]);
        this->push(0x22c98du, gp[Register::edi]);
        gp[Register::edi] = 4u;
        gp[Register::esi] = cur + base;
        gp[Register::eax] = this->flags.plus(cur, gp[Register::edi], 4);
        return gp[Register::esi];
    }
    void prep_check_heap() {
        this->push(0x22c99du, logic::heap_guard_addr);
        this->gp[Register::eax] = this->gp[Register::esp] + 0xcu;
    }
    void call_check_heap() {
        this->reached(Branch::allocated);
        this->call(0x22c9aau, 0x22c9afu, logic::check_heap_target,
                   [&](State &v) { route(v, logic::check_heap_target, 0x22c9aau); });
    }
    void pop_edi() { this->gp[Register::edi] = this->pop(0x22c9afu); }
    void epilogue_and_return() {
        this->gp[Register::esi] = this->pop(0x22c9b6u);
        this->gp[Register::ecx] = this->pop(0x22c9b7u);
        this->ret(0x22c9b8u, 0u);
        this->publish(0x22c9b8u);
    }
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
    return run_owner(s, 0x22c980u, 0x22c9b8u, reference_mode(), verify_mode(), coverage(), summary(), reference,
                     [&](State &v, std::uint32_t *c, Trace<State> *t) { return Adapter<State, Route>(v, c, t, route); });
}

} // namespace halo2::native_final_startup_alloc_effects_flag_detail
