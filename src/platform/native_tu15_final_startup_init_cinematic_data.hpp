#pragma once
// Boundary adapter for final_startup_init_cinematic_data (22CDC0).
#include "gameplay/native_tu15_small_queries_common.hpp"
#include "platform/native_tu15_final_startup_init_cinematic_data_systems.hpp"
#include <atomic>
#include <cstdint>

namespace halo2::native_final_startup_init_cinematic_data_detail {
using native_object_tick_detail::Trace;
using namespace native_object_tick_detail::boundary;
using native_small_queries_detail::flag;
using native_small_queries_detail::run_owner;
using native_small_queries_detail::VerifySummary;
namespace logic = halo2::native_final_startup_init_cinematic_data;
using Access = logic::Access;

inline bool reference_mode() { static const bool v = flag("HALO2_REFERENCE_FINAL_STARTUP_INIT_CINEMATIC_DATA"); return v; }
inline bool verify_mode() { static const bool v = flag("HALO2_VERIFY_FINAL_STARTUP_INIT_CINEMATIC_DATA"); return v; }

enum Branch : unsigned { t0_hit, t0_null, t1_hit, t1_null, branch_count };

inline std::atomic<std::uint64_t> &coverage() { static std::atomic<std::uint64_t> v{0}; return v; }
inline VerifySummary &summary() { static VerifySummary v{"final_startup_init_cinematic_data"}; return v; }

inline constexpr std::uint32_t sites[]{
    0x22cdc0u, 0x22cdc6u, 0x22cdd2u, 0x22cdf2u, 0x22cdf2u, 0x22cdf6u, 0x22cdfcu, 0x22ce03u, 0x22ce0bu, 0x22ce2bu, 0x22ce2bu, 0x22ce30u,
};
static_assert(sizeof(sites) / sizeof(sites[0]) == unsigned(Access::t1_ptr_write) + 1u);

template<class State, class Route>
struct Adapter : Port<State> {
    Route &route;
    Adapter(State &s, std::uint32_t *c, Trace<State> *t, Route &r) : Port<State>(s, c, t, {}), route(r) {}

    std::uint32_t instruction(Access a, std::uint32_t) const { return sites[unsigned(a)]; }
    void loaded(Access a, std::uint32_t, unsigned, std::uint32_t v) {
        switch (a) {
        case Access::a0_read: this->gp[Register::ecx] = v; break;
        case Access::v0_read: this->gp[Register::eax] = v; break;
        case Access::a1_read: this->gp[Register::ecx] = v; break;
        case Access::v1_read: this->gp[Register::edx] = v; break;
        default: break;
        }
    }

    void push_prologue_and_size0(std::uint32_t alloc) {
        auto &gp = this->gp;
        this->push(0x22cdc8u, gp[Register::ebx]);
        this->push(0x22cdc9u, gp[Register::esi]);
        this->push(0x22cdcau, gp[Register::edi]);
        this->push(0x22cdcbu, 0x1450u);
        gp[Register::edi] = alloc;
    }
    void push_const(std::uint32_t pc, std::uint32_t v) { this->push(pc, v); }
    void save_edi(std::uint32_t alloc) { this->gp[Register::edi] = alloc; }
    std::uint32_t call_alloc(std::uint32_t pc, std::uint32_t next, std::uint32_t fn) {
        this->call(pc, next, fn, [&](State &v) { route(v, fn, pc); });
        this->gp[Register::esi] = this->gp[Register::eax];
        this->flags.logic(this->gp[Register::esi] & this->gp[Register::esi], 4);
        return this->gp[Register::esi];
    }
    void init_datum(std::uint32_t p1, std::uint32_t p2, std::uint32_t p3, std::uint32_t cpc, std::uint32_t npc,
                    std::uint32_t name, std::uint32_t stride, std::uint32_t count) {
        auto &gp = this->gp;
        this->push(p1, gp[Register::edi]);
        this->push(p2, name);
        this->push(p3, gp[Register::esi]);
        gp[Register::ecx] = this->flags.logic(gp[Register::ecx] ^ gp[Register::ecx], 4);
        gp[Register::edx] = stride;
        gp[Register::ebx] = count;
        this->call(cpc, npc, logic::init_datum_target, [&](State &v) { route(v, logic::init_datum_target, cpc); });
    }
    std::uint32_t or_flag4(std::uint32_t b) { return this->flags.logic((b & 0xffu) | 4u, 1); }
    void pop_edi() { this->gp[Register::edi] = this->pop(0x22ce2fu); }
    void epilogue_and_return() {
        this->gp[Register::esi] = this->pop(0x22ce36u);
        this->gp[Register::ebx] = this->pop(0x22ce37u);
        this->ret(0x22ce38u, 0u);
        this->publish(0x22ce38u);
    }
    void mark_hit(unsigned idx) { this->reached(idx * 2u); }
    void mark_null(unsigned idx) { this->reached(idx * 2u + 1u); }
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
    return run_owner(s, 0x22cdc0u, 0x22ce38u, reference_mode(), verify_mode(), coverage(), summary(), reference,
                     [&](State &v, std::uint32_t *c, Trace<State> *t) { return Adapter<State, Route>(v, c, t, route); });
}

} // namespace halo2::native_final_startup_init_cinematic_data_detail
