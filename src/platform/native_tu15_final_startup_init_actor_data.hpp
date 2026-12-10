#pragma once
// Boundary adapter for final startup init actor data (1E7D90).
#include "gameplay/native_tu15_small_queries_common.hpp"
#include "platform/native_tu15_final_startup_init_actor_data_systems.hpp"
#include <atomic>
#include <cstdint>

namespace halo2::native_final_startup_init_actor_data_detail {
using native_object_tick_detail::Trace;
using namespace native_object_tick_detail::boundary;
using native_small_queries_detail::flag;
using native_small_queries_detail::run_owner;
using native_small_queries_detail::VerifySummary;
namespace logic = halo2::native_final_startup_init_actor_data;
using Access = logic::Access;

inline bool reference_mode() { static const bool v = flag("HALO2_REFERENCE_FINAL_STARTUP_INIT_ACTOR_DATA"); return v; }
inline bool verify_mode() { static const bool v = flag("HALO2_VERIFY_FINAL_STARTUP_INIT_ACTOR_DATA"); return v; }

enum Branch : unsigned { actor_allocated, actor_null, branch_count };

inline std::atomic<std::uint64_t> &coverage() { static std::atomic<std::uint64_t> v{0}; return v; }
inline VerifySummary &summary() { static VerifySummary v{"Final startup init actor data"}; return v; }

inline constexpr std::uint32_t sites[]{
    0x1e7d91u, 0x1e7d97u, 0x1e7da3u, 0x1e7dc3u, 0x1e7dc3u, 0x1e7dc7u, 0x1e7dccu,
    0x1e7dd2u, 0x1e7de0u, 0x1e7df3u, 0x1e7e10u, 0x1e7e20u, 0x1e7e2du,
};
static_assert(sizeof(sites) / sizeof(sites[0]) == unsigned(Access::actor_hash_ptr_write) + 1u);

template<class State, class Route>
struct Adapter : Port<State> {
    Route &route;
    Adapter(State &s, std::uint32_t *c, Trace<State> *t, Route &r) : Port<State>(s, c, t, {}), route(r) {}

    std::uint32_t instruction(Access a, std::uint32_t) const { return sites[unsigned(a)]; }
    void loaded(Access a, std::uint32_t, unsigned, std::uint32_t v) {
        auto &gp = this->gp;
        switch (a) {
        case Access::alloc_ptr_read:
        case Access::base_read: gp[Register::ecx] = v; break;
        case Access::vtable_ptr_read:
        case Access::cursor_read: gp[Register::eax] = v; break;
        case Access::hash_alloc_read: gp[Register::edi] = v; break;
        default: break;
        }
    }

    std::uint32_t esp_off(std::uint32_t off) const { return this->gp[Register::esp] + off; }
    std::uint32_t current_eax() const { return this->gp[Register::eax]; }
    void push_ecx() { this->push(0x1e7d90u, this->gp[Register::ecx]); }
    void push_regs_and_size(std::uint32_t alloc) {
        auto &gp = this->gp;
        this->push(0x1e7d99u, gp[Register::ebx]);
        this->push(0x1e7d9au, gp[Register::esi]);
        this->push(0x1e7d9bu, gp[Register::edi]);
        this->push(0x1e7d9cu, 0x8886cu);
        gp[Register::edi] = alloc;
    }
    std::uint32_t call_alloc(std::uint32_t fn) {
        this->call(0x1e7da3u, 0x1e7da5u, fn, [&](State &v) { route(v, fn, 0x1e7da3u); });
        this->gp[Register::esi] = this->gp[Register::eax];
        this->flags.logic(this->gp[Register::esi] & this->gp[Register::esi], 4);
        return this->gp[Register::esi];
    }
    void init_actor_datum() {
        auto &gp = this->gp;
        this->push(0x1e7dabu, gp[Register::edi]);
        this->push(0x1e7dacu, 0x461bc8u);
        this->push(0x1e7db1u, gp[Register::esi]);
        gp[Register::ecx] = this->flags.logic(gp[Register::ecx] ^ gp[Register::ecx], 4);
        gp[Register::edx] = 0x888u;
        gp[Register::ebx] = 0x100u;
        this->call(0x1e7dbeu, 0x1e7dc3u, logic::init_datum_target,
                   [&](State &v) { route(v, logic::init_datum_target, 0x1e7dbeu); });
    }
    std::uint32_t or_flag4(std::uint32_t b) { return this->flags.logic((b & 0xffu) | 4u, 1); }
    std::uint32_t bump_aux(std::uint32_t cur, std::uint32_t base) {
        auto &gp = this->gp;
        gp[Register::esi] = cur + base;
        gp[Register::eax] = this->flags.plus(cur, 0x640u, 4);
        return gp[Register::esi];
    }
    void prep_check_heap() {
        this->push(0x1e7de5u, logic::heap_guard_addr);
        this->gp[Register::edi] = 4u;
        this->gp[Register::eax] = this->gp[Register::esp] + 0x10u;
    }
    void call_check_heap() {
        this->call(0x1e7dfbu, 0x1e7e00u, logic::check_heap_target,
                   [&](State &v) { route(v, logic::check_heap_target, 0x1e7dfbu); });
    }
    void push_hash_args_prefix() {
        this->push(0x1e7e00u, 0x267a40u);
        this->push(0x1e7e05u, 0x267a30u);
        this->push(0x1e7e0au, 0x400u);
        this->push(0x1e7e0fu, this->gp[Register::edi]);
    }
    void push_hash_args_suffix() {
        this->push(0x1e7e16u, 0x461ba8u);
        this->gp[Register::ebx] = 0x100u;
    }
    std::uint32_t call_create_hash() {
        this->call(0x1e7e26u, 0x1e7e2bu, logic::create_hash_target,
                   [&](State &v) { route(v, logic::create_hash_target, 0x1e7e26u); });
        return this->gp[Register::eax];
    }
    void pop_edi_esi() {
        this->gp[Register::edi] = this->pop(0x1e7e2bu);
        this->gp[Register::esi] = this->pop(0x1e7e2cu);
    }
    void epilogue_and_return() {
        this->gp[Register::ebx] = this->pop(0x1e7e32u);
        this->gp[Register::ecx] = this->pop(0x1e7e33u);
        this->ret(0x1e7e34u, 0u);
        this->publish(0x1e7e34u);
    }
    void mark_actor_allocated() { this->reached(Branch::actor_allocated); }
    void mark_actor_null() { this->reached(Branch::actor_null); }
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
    return run_owner(s, 0x1e7d90u, 0x1e7e34u, reference_mode(), verify_mode(), coverage(), summary(), reference,
                     [&](State &v, std::uint32_t *c, Trace<State> *t) { return Adapter<State, Route>(v, c, t, route); });
}

} // namespace halo2::native_final_startup_init_actor_data_detail
