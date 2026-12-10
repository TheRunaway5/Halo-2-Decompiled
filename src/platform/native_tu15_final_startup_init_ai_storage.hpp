#pragma once
// Boundary adapter for final startup init AI storage (1CFA40).
#include "gameplay/native_tu15_small_queries_common.hpp"
#include "platform/native_tu15_final_startup_init_ai_storage_systems.hpp"
#include <atomic>
#include <cstdint>

namespace halo2::native_final_startup_init_ai_storage_detail {
using native_object_tick_detail::Trace;
using namespace native_object_tick_detail::boundary;
using native_small_queries_detail::flag;
using native_small_queries_detail::run_owner;
using native_small_queries_detail::VerifySummary;
namespace logic = halo2::native_final_startup_init_ai_storage;
using Access = logic::Access;

inline bool reference_mode() { static const bool v = flag("HALO2_REFERENCE_FINAL_STARTUP_INIT_AI_STORAGE"); return v; }
inline bool verify_mode() { static const bool v = flag("HALO2_VERIFY_FINAL_STARTUP_INIT_AI_STORAGE"); return v; }

enum Branch : unsigned { d0_hit, d0_null, d1_hit, d1_null, d2_hit, d2_null, d3_hit, d3_null, branch_count };

inline std::atomic<std::uint64_t> &coverage() { static std::atomic<std::uint64_t> v{0}; return v; }
inline VerifySummary &summary() { static VerifySummary v{"Final startup init AI storage"}; return v; }

inline constexpr std::uint32_t sites[]{
    0x1cfa41u, 0x1cfa46u, 0x1cfa57u, 0x1cfa6au,
    0x1cfa77u, 0x1cfa7cu, 0x1cfa82u, 0x1cfa8eu, 0x1cfa9cu, 0x1cfaa9u,
    0x1cfac8u, 0x1cfacdu, 0x1cfad9u, 0x1cfae7u,
    0x1cfaf4u, 0x1cfafau, 0x1cfb01u, 0x1cfb09u, 0x1cfb29u, 0x1cfb29u,
    0x1cfb2du, 0x1cfb33u, 0x1cfb3au, 0x1cfb42u, 0x1cfb62u, 0x1cfb62u,
    0x1cfb66u, 0x1cfb6cu, 0x1cfb73u, 0x1cfb79u, 0x1cfb84u, 0x1cfba4u, 0x1cfba4u,
    0x1cfba8u,
    0x1cfbb8u, 0x1cfbbdu, 0x1cfbc9u, 0x1cfbd7u, 0x1cfbe4u,
    0x1cfbf4u, 0x1cfbfau, 0x1cfc03u, 0x1cfc23u, 0x1cfc23u,
    0x1cfc27u, 0x1cfc2cu, 0x1cfc32u, 0x1cfc3eu, 0x1cfc4cu, 0x1cfc5au,
};
static_assert(sizeof(sites) / sizeof(sites[0]) == unsigned(Access::b4_ptr_write) + 1u);

template<class State, class Route>
struct Adapter : Port<State> {
    Route &route;
    Adapter(State &s, std::uint32_t *c, Trace<State> *t, Route &r) : Port<State>(s, c, t, {}), route(r) {}

    std::uint32_t instruction(Access a, std::uint32_t) const { return sites[unsigned(a)]; }
    void loaded(Access a, std::uint32_t, unsigned, std::uint32_t v) {
        auto &gp = this->gp;
        switch (a) {
        case Access::b0_cur_read:
        case Access::b1_cur_read:
        case Access::b2_cur_read:
        case Access::b3_cur_read:
        case Access::b4_cur_read:
        case Access::d1_vtbl_read:
            gp[Register::eax] = v; break;
        case Access::b0_base_read:
        case Access::b2_base_read:
        case Access::b3_base_read:
        case Access::b4_base_read:
        case Access::d0_alloc_read:
        case Access::d1_alloc_read:
        case Access::d2_alloc_read:
        case Access::d3_alloc_read:
            gp[Register::ecx] = v; break;
        case Access::b1_base_read:
        case Access::d0_vtbl_read:
        case Access::d2_vtbl_read:
        case Access::d3_vtbl_read:
            gp[Register::edx] = v; break;
        default: break;
        }
    }

    std::uint32_t esp_off(std::uint32_t off) const { return this->gp[Register::esp] + off; }
    std::uint32_t current_eax() const { return this->gp[Register::eax]; }
    void push_ecx() { this->push(0x1cfa40u, this->gp[Register::ecx]); }
    std::uint32_t prologue_and_bump0(std::uint32_t cur, std::uint32_t base, std::uint32_t bytes) {
        auto &gp = this->gp;
        this->push(0x1cfa4cu, gp[Register::ebx]);
        this->push(0x1cfa4du, gp[Register::esi]);
        gp[Register::esi] = cur + base;
        gp[Register::eax] = this->flags.plus(cur, bytes, 4);
        this->push(0x1cfa56u, gp[Register::edi]);
        return gp[Register::esi];
    }
    void prep_check0() {
        this->push(0x1cfa5cu, logic::heap_guard_addr);
        this->gp[Register::edi] = 4u;
        this->gp[Register::eax] = this->gp[Register::esp] + 0x10u;
    }
    void prep_check(std::uint32_t push_pc) {
        this->push(push_pc, logic::heap_guard_addr);
        this->gp[Register::eax] = this->gp[Register::esp] + 0x10u;
    }
    std::uint32_t bump_edx(std::uint32_t cur, std::uint32_t base, std::uint32_t bytes) {
        auto &gp = this->gp;
        gp[Register::esi] = cur + base;
        gp[Register::eax] = this->flags.plus(cur, bytes, 4);
        return gp[Register::esi];
    }
    std::uint32_t bump_ecx(std::uint32_t cur, std::uint32_t base, std::uint32_t bytes) {
        auto &gp = this->gp;
        gp[Register::esi] = cur + base;
        gp[Register::eax] = this->flags.plus(cur, bytes, 4);
        return gp[Register::esi];
    }
    void call_check(std::uint32_t pc, std::uint32_t next) {
        this->call(pc, next, logic::check_heap_target, [&](State &v) { route(v, logic::check_heap_target, pc); });
    }
    void call_stage1_subsystems() {
        this->call(0x1cfaafu, 0x1cfab4u, logic::reset_ai_globals_target, [&](State &v) { route(v, logic::reset_ai_globals_target, 0x1cfaafu); });
        this->call(0x1cfab4u, 0x1cfab9u, logic::init_actors_target, [&](State &v) { route(v, logic::init_actors_target, 0x1cfab4u); });
        this->call(0x1cfab9u, 0x1cfabeu, logic::init_dialogue_target, [&](State &v) { route(v, logic::init_dialogue_target, 0x1cfab9u); });
        this->call(0x1cfabeu, 0x1cfac3u, logic::init_flocks_target, [&](State &v) { route(v, logic::init_flocks_target, 0x1cfabeu); });
        this->call(0x1cfac3u, 0x1cfac8u, logic::init_squads_target, [&](State &v) { route(v, logic::init_squads_target, 0x1cfac3u); });
    }
    void call_stage2_subsystems() {
        this->call(0x1cfbaeu, 0x1cfbb3u, logic::init_clumps_target, [&](State &v) { route(v, logic::init_clumps_target, 0x1cfbaeu); });
        this->call(0x1cfbb3u, 0x1cfbb8u, logic::init_props_target, [&](State &v) { route(v, logic::init_props_target, 0x1cfbb3u); });
    }
    void call_stage3_subsystems() {
        this->call(0x1cfbeau, 0x1cfbefu, logic::init_directions_target, [&](State &v) { route(v, logic::init_directions_target, 0x1cfbeau); });
        this->call(0x1cfbefu, 0x1cfbf4u, logic::init_pathfinding_target, [&](State &v) { route(v, logic::init_pathfinding_target, 0x1cfbefu); });
    }
    void push_const(std::uint32_t pc, std::uint32_t val) { this->push(pc, val); }
    void save_alloc_to_ebx(std::uint32_t alloc) { this->gp[Register::ebx] = alloc; }
    std::uint32_t call_alloc(std::uint32_t pc, std::uint32_t next, std::uint32_t fn) {
        this->call(pc, next, fn, [&](State &v) { route(v, fn, pc); });
        this->gp[Register::esi] = this->gp[Register::eax];
        this->flags.logic(this->gp[Register::esi] & this->gp[Register::esi], 4);
        return this->gp[Register::esi];
    }
    void init_datum(std::uint32_t p1, std::uint32_t p2, std::uint32_t p3, std::uint32_t cpc, std::uint32_t npc,
                    std::uint32_t name, std::uint32_t stride, std::uint32_t count) {
        auto &gp = this->gp;
        this->push(p1, gp[Register::ebx]);
        this->push(p2, name);
        this->push(p3, gp[Register::esi]);
        gp[Register::ecx] = this->flags.logic(gp[Register::ecx] ^ gp[Register::ecx], 4);
        gp[Register::edx] = stride;
        gp[Register::ebx] = count;
        this->call(cpc, npc, logic::init_datum_target, [&](State &v) { route(v, logic::init_datum_target, cpc); });
    }
    std::uint32_t or_word_edi(std::uint32_t w) {
        return this->flags.logic((w & 0xffffu) | (this->gp[Register::edi] & 0xffffu), 2);
    }
    void pop_edi() { this->gp[Register::edi] = this->pop(0x1cfc59u); }
    void epilogue_and_return() {
        auto &gp = this->gp;
        gp[Register::esi] = this->pop(0x1cfc60u);
        gp[Register::ebx] = this->pop(0x1cfc61u);
        gp[Register::ecx] = this->pop(0x1cfc62u);
        this->ret(0x1cfc63u, 0u);
        this->publish(0x1cfc63u);
    }
    void mark_d0_hit() { this->reached(Branch::d0_hit); }
    void mark_d0_null() { this->reached(Branch::d0_null); }
    void mark_d1_hit() { this->reached(Branch::d1_hit); }
    void mark_d1_null() { this->reached(Branch::d1_null); }
    void mark_d2_hit() { this->reached(Branch::d2_hit); }
    void mark_d2_null() { this->reached(Branch::d2_null); }
    void mark_d3_hit() { this->reached(Branch::d3_hit); }
    void mark_d3_null() { this->reached(Branch::d3_null); }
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
    return run_owner(s, 0x1cfa40u, 0x1cfc63u, reference_mode(), verify_mode(), coverage(), summary(), reference,
                     [&](State &v, std::uint32_t *c, Trace<State> *t) { return Adapter<State, Route>(v, c, t, route); });
}

} // namespace halo2::native_final_startup_init_ai_storage_detail
