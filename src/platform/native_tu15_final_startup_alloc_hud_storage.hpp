#pragma once
// Boundary adapter for final startup alloc HUD storage (1F5EA0).
#include "gameplay/native_tu15_small_queries_common.hpp"
#include "platform/native_tu15_final_startup_alloc_hud_storage_systems.hpp"
#include <atomic>
#include <cstdint>

namespace halo2::native_final_startup_alloc_hud_storage_detail {
using native_object_tick_detail::Trace;
using namespace native_object_tick_detail::boundary;
using native_small_queries_detail::flag;
using native_small_queries_detail::run_owner;
using native_small_queries_detail::VerifySummary;
namespace logic = halo2::native_final_startup_alloc_hud_storage;
using Access = logic::Access;

inline bool reference_mode() { static const bool v = flag("HALO2_REFERENCE_FINAL_STARTUP_ALLOC_HUD_STORAGE"); return v; }
inline bool verify_mode() { static const bool v = flag("HALO2_VERIFY_FINAL_STARTUP_ALLOC_HUD_STORAGE"); return v; }

enum Branch : unsigned { allocated, already_allocated, branch_count };

inline std::atomic<std::uint64_t> &coverage() { static std::atomic<std::uint64_t> v{0}; return v; }
inline VerifySummary &summary() { static VerifySummary v{"Final startup alloc HUD storage"}; return v; }

inline constexpr std::uint32_t sites[]{ 0x1f5ea1u, 0x1f5eaau, 0x1f5eafu, 0x1f5ebfu, 0x1f5ed2u, 0x1f5ee0u };
static_assert(sizeof(sites) / sizeof(sites[0]) == unsigned(Access::hud_ptr_write) + 1u);

template<class State, class Route>
struct Adapter : Port<State> {
    Route &route;
    Adapter(State &s, std::uint32_t *c, Trace<State> *t, Route &r) : Port<State>(s, c, t, {}), route(r) {}

    std::uint32_t instruction(Access a, std::uint32_t) const { return sites[unsigned(a)]; }
    void loaded(Access a, std::uint32_t, unsigned, std::uint32_t v) {
        if (a == Access::existing_ptr_read || a == Access::cursor_read) this->gp[Register::eax] = v;
        else if (a == Access::base_read) this->gp[Register::ecx] = v;
    }

    std::uint32_t esp_off(std::uint32_t off) const { return this->gp[Register::esp] + off; }
    std::uint32_t current_eax() const { return this->gp[Register::eax]; }
    void push_ecx() { this->push(0x1f5ea0u, this->gp[Register::ecx]); }
    bool ptr_is_zero(std::uint32_t p) { this->flags.logic(p & p, 4); return this->flags.zf; }
    std::uint32_t push_esi_bump_push_edi(std::uint32_t cur, std::uint32_t base) {
        auto &gp = this->gp;
        this->push(0x1f5eb5u, gp[Register::esi]);
        gp[Register::esi] = cur + base;
        gp[Register::eax] = this->flags.plus(cur, logic::alloc_bytes, 4);
        this->push(0x1f5ebeu, gp[Register::edi]);
        return gp[Register::esi];
    }
    void prep_check_heap() {
        this->push(0x1f5ec4u, logic::heap_guard_addr);
        this->gp[Register::edi] = 4u;
        this->gp[Register::eax] = this->gp[Register::esp] + 0xcu;
    }
    void call_check_heap() {
        this->call(0x1f5edau, 0x1f5edfu, logic::check_heap_target,
                   [&](State &v) { route(v, logic::check_heap_target, 0x1f5edau); });
    }
    void pop_edi() { this->gp[Register::edi] = this->pop(0x1f5edfu); }
    void pop_esi() { this->gp[Register::esi] = this->pop(0x1f5ee6u); }
    void epilogue_and_return() {
        this->gp[Register::ecx] = this->pop(0x1f5ee7u);
        this->ret(0x1f5ee8u, 0u);
        this->publish(0x1f5ee8u);
    }
    void mark_allocated() { this->reached(Branch::allocated); }
    void mark_already_allocated() { this->reached(Branch::already_allocated); }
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
    return run_owner(s, 0x1f5ea0u, 0x1f5ee8u, reference_mode(), verify_mode(), coverage(), summary(), reference,
                     [&](State &v, std::uint32_t *c, Trace<State> *t) { return Adapter<State, Route>(v, c, t, route); });
}

} // namespace halo2::native_final_startup_alloc_hud_storage_detail
