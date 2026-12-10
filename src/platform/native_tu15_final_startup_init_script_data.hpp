#pragma once
// Boundary adapter for final startup init script data (1D6EE0).
#include "gameplay/native_tu15_small_queries_common.hpp"
#include "platform/native_tu15_final_startup_init_script_data_systems.hpp"
#include <atomic>
#include <cstdint>

namespace halo2::native_final_startup_init_script_data_detail {
using native_object_tick_detail::Trace;
using namespace native_object_tick_detail::boundary;
using native_small_queries_detail::flag;
using native_small_queries_detail::run_owner;
using native_small_queries_detail::VerifySummary;
namespace logic = halo2::native_final_startup_init_script_data;
using Access = logic::Access;

inline bool reference_mode() { static const bool v = flag("HALO2_REFERENCE_FINAL_STARTUP_INIT_SCRIPT_DATA"); return v; }
inline bool verify_mode() { static const bool v = flag("HALO2_VERIFY_FINAL_STARTUP_INIT_SCRIPT_DATA"); return v; }

enum Branch : unsigned { allocated, null_alloc, branch_count };

inline std::atomic<std::uint64_t> &coverage() { static std::atomic<std::uint64_t> v{0}; return v; }
inline VerifySummary &summary() { static VerifySummary v{"Final startup init script data"}; return v; }

inline constexpr std::uint32_t sites[]{ 0x1d6ee0u, 0x1d6ee6u, 0x1d6ef1u, 0x1d6f15u, 0x1d6f15u, 0x1d6f1bu };
static_assert(sizeof(sites) / sizeof(sites[0]) == unsigned(Access::table_ptr_write) + 1u);

template<class State, class Route>
struct Adapter : Port<State> {
    Route &route;
    Adapter(State &s, std::uint32_t *c, Trace<State> *t, Route &r) : Port<State>(s, c, t, {}), route(r) {}

    std::uint32_t instruction(Access a, std::uint32_t) const { return sites[unsigned(a)]; }
    void loaded(Access a, std::uint32_t, unsigned, std::uint32_t v) {
        if (a == Access::alloc_ptr_read) this->gp[Register::ecx] = v;
        else if (a == Access::vtable_ptr_read) this->gp[Register::eax] = v;
    }

    void push_prologue_and_size(std::uint32_t alloc) {
        auto &gp = this->gp;
        this->push(0x1d6ee8u, gp[Register::esi]);
        this->push(0x1d6ee9u, gp[Register::edi]);
        this->push(0x1d6eeau, logic::alloc_bytes);
        gp[Register::edi] = alloc;
    }
    std::uint32_t call_alloc(std::uint32_t fn) {
        this->call(0x1d6ef1u, 0x1d6ef3u, fn, [&](State &v) { route(v, fn, 0x1d6ef1u); });
        this->gp[Register::esi] = this->gp[Register::eax];
        this->flags.logic(this->gp[Register::esi] & this->gp[Register::esi], 4);
        return this->gp[Register::esi];
    }
    void init_datum() {
        auto &gp = this->gp;
        this->push(0x1d6ef9u, gp[Register::ebx]);
        this->push(0x1d6efau, gp[Register::edi]);
        this->push(0x1d6efbu, logic::table_name_addr);
        this->push(0x1d6f00u, gp[Register::esi]);
        gp[Register::ecx] = 4u;
        gp[Register::edx] = 0xa0u;
        gp[Register::ebx] = 0x200u;
        this->call(0x1d6f10u, 0x1d6f15u, logic::init_datum_target,
                   [&](State &v) { route(v, logic::init_datum_target, 0x1d6f10u); });
    }
    std::uint32_t or_flag4(std::uint32_t b) { return this->flags.logic((b & 0xffu) | 4u, 1); }
    void pop_ebx() { this->gp[Register::ebx] = this->pop(0x1d6f19u); }
    void pop_edi() { this->gp[Register::edi] = this->pop(0x1d6f1au); }
    void epilogue_and_return() {
        this->gp[Register::esi] = this->pop(0x1d6f21u);
        this->ret(0x1d6f22u, 0u);
        this->publish(0x1d6f22u);
    }
    void mark_allocated() { this->reached(Branch::allocated); }
    void mark_null_alloc() { this->reached(Branch::null_alloc); }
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
    return run_owner(s, 0x1d6ee0u, 0x1d6f22u, reference_mode(), verify_mode(), coverage(), summary(), reference,
                     [&](State &v, std::uint32_t *c, Trace<State> *t) { return Adapter<State, Route>(v, c, t, route); });
}

} // namespace halo2::native_final_startup_init_script_data_detail
