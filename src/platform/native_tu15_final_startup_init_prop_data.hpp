#pragma once
// Boundary adapter for final startup init prop data (213C00).
#include "gameplay/native_tu15_small_queries_common.hpp"
#include "platform/native_tu15_final_startup_init_prop_data_systems.hpp"
#include <atomic>
#include <cstdint>

namespace halo2::native_final_startup_init_prop_data_detail {
using native_object_tick_detail::Trace;
using namespace native_object_tick_detail::boundary;
using native_small_queries_detail::flag;
using native_small_queries_detail::run_owner;
using native_small_queries_detail::VerifySummary;
namespace logic = halo2::native_final_startup_init_prop_data;
using Access = logic::Access;

inline bool reference_mode() { static const bool v = flag("HALO2_REFERENCE_FINAL_STARTUP_INIT_PROP_DATA"); return v; }
inline bool verify_mode() { static const bool v = flag("HALO2_VERIFY_FINAL_STARTUP_INIT_PROP_DATA"); return v; }

enum Branch : unsigned { allocated, null_alloc, branch_count };

inline std::atomic<std::uint64_t> &coverage() { static std::atomic<std::uint64_t> v{0}; return v; }
inline VerifySummary &summary() { static VerifySummary v{"Final startup init prop data"}; return v; }

inline constexpr std::uint32_t sites[]{
    0x213c01u, 0x213c06u, 0x213c16u, 0x213c29u,
    0x213c36u, 0x213c3cu, 0x213c43u, 0x213c4bu,
    0x213c6cu, 0x213c6cu, 0x213c72u,
};
static_assert(sizeof(sites) / sizeof(sites[0]) == unsigned(Access::table_ptr_write) + 1u);

template<class State, class Route>
struct Adapter : Port<State> {
    Route &route;
    Adapter(State &s, std::uint32_t *c, Trace<State> *t, Route &r) : Port<State>(s, c, t, {}), route(r) {}

    std::uint32_t instruction(Access a, std::uint32_t) const { return sites[unsigned(a)]; }
    void loaded(Access a, std::uint32_t, unsigned, std::uint32_t v) {
        if (a == Access::cursor_read) this->gp[Register::eax] = v;
        else if (a == Access::base_read || a == Access::alloc_ptr_read) this->gp[Register::ecx] = v;
        else if (a == Access::vtable_ptr_read) this->gp[Register::edx] = v;
    }

    std::uint32_t esp_off(std::uint32_t off) const { return this->gp[Register::esp] + off; }
    std::uint32_t current_eax() const { return this->gp[Register::eax]; }
    void push_ecx() { this->push(0x213c00u, this->gp[Register::ecx]); }
    std::uint32_t push_esi_bump_push_edi(std::uint32_t cur, std::uint32_t base) {
        auto &gp = this->gp;
        this->push(0x213c0cu, gp[Register::esi]);
        gp[Register::esi] = cur + base;
        gp[Register::eax] = this->flags.plus(cur, 0xfb8u, 4);
        this->push(0x213c15u, gp[Register::edi]);
        return gp[Register::esi];
    }
    void prep_check_heap() {
        this->push(0x213c1bu, logic::heap_guard_addr);
        this->gp[Register::edi] = 4u;
        this->gp[Register::eax] = this->gp[Register::esp] + 0xcu;
    }
    void call_check_heap() {
        this->call(0x213c31u, 0x213c36u, logic::check_heap_target,
                   [&](State &v) { route(v, logic::check_heap_target, 0x213c31u); });
    }
    void push_size() { this->push(0x213c3eu, 0x53cu); }
    void save_edi(std::uint32_t alloc) { this->gp[Register::edi] = alloc; }
    std::uint32_t call_alloc(std::uint32_t fn) {
        this->call(0x213c4bu, 0x213c4du, fn, [&](State &v) { route(v, fn, 0x213c4bu); });
        this->gp[Register::esi] = this->gp[Register::eax];
        this->flags.logic(this->gp[Register::esi] & this->gp[Register::esi], 4);
        return this->gp[Register::esi];
    }
    void init_datum() {
        auto &gp = this->gp;
        this->push(0x213c53u, gp[Register::ebx]);
        this->push(0x213c54u, gp[Register::edi]);
        this->push(0x213c55u, 0x462690u);
        this->push(0x213c5au, gp[Register::esi]);
        gp[Register::ecx] = this->flags.logic(gp[Register::ecx] ^ gp[Register::ecx], 4);
        gp[Register::edx] = 0x54u;
        gp[Register::ebx] = 0xfu;
        this->call(0x213c67u, 0x213c6cu, logic::init_datum_target,
                   [&](State &v) { route(v, logic::init_datum_target, 0x213c67u); });
    }
    std::uint32_t or_flag4(std::uint32_t b) { return this->flags.logic((b & 0xffu) | 4u, 1); }
    void pop_ebx() { this->gp[Register::ebx] = this->pop(0x213c70u); }
    void pop_edi() { this->gp[Register::edi] = this->pop(0x213c71u); }
    void epilogue_and_return() {
        this->gp[Register::esi] = this->pop(0x213c78u);
        this->gp[Register::ecx] = this->pop(0x213c79u);
        this->ret(0x213c7au, 0u);
        this->publish(0x213c7au);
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
    return run_owner(s, 0x213c00u, 0x213c7au, reference_mode(), verify_mode(), coverage(), summary(), reference,
                     [&](State &v, std::uint32_t *c, Trace<State> *t) { return Adapter<State, Route>(v, c, t, route); });
}

} // namespace halo2::native_final_startup_init_prop_data_detail
