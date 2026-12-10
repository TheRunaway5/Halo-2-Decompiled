#pragma once
// Boundary adapter for final startup init dialogue data (297640).
#include "gameplay/native_tu15_small_queries_common.hpp"
#include "platform/native_tu15_final_startup_init_dialogue_data_systems.hpp"
#include <atomic>
#include <cstdint>

namespace halo2::native_final_startup_init_dialogue_data_detail {
using native_object_tick_detail::Trace;
using namespace native_object_tick_detail::boundary;
using native_small_queries_detail::flag;
using native_small_queries_detail::run_owner;
using native_small_queries_detail::VerifySummary;
namespace logic = halo2::native_final_startup_init_dialogue_data;
using Access = logic::Access;

inline bool reference_mode() { static const bool v = flag("HALO2_REFERENCE_FINAL_STARTUP_INIT_DIALOGUE_DATA"); return v; }
inline bool verify_mode() { static const bool v = flag("HALO2_VERIFY_FINAL_STARTUP_INIT_DIALOGUE_DATA"); return v; }

enum Branch : unsigned { allocated, null_alloc, branch_count };

inline std::atomic<std::uint64_t> &coverage() { static std::atomic<std::uint64_t> v{0}; return v; }
inline VerifySummary &summary() { static VerifySummary v{"Final startup init dialogue data"}; return v; }

inline constexpr std::uint32_t sites[]{
    0x297641u, 0x297647u, 0x297652u, 0x297673u, 0x297673u,
    0x297678u, 0x29767du, 0x297683u, 0x297691u, 0x2976a4u,
    0x2976b2u, 0x2976c0u, 0x2976c6u,
};
static_assert(sizeof(sites) / sizeof(sites[0]) == unsigned(Access::chan_datum_write) + 1u);

template<class State, class Route>
struct Adapter : Port<State> {
    Route &route;
    Adapter(State &s, std::uint32_t *c, Trace<State> *t, Route &r) : Port<State>(s, c, t, {}), route(r) {}

    std::uint32_t instruction(Access a, std::uint32_t) const { return sites[unsigned(a)]; }
    void loaded(Access a, std::uint32_t, unsigned, std::uint32_t v) {
        if (a == Access::alloc_ptr_read || a == Access::base_read) this->gp[Register::ecx] = v;
        else if (a == Access::vtable_ptr_read || a == Access::cursor_read) this->gp[Register::eax] = v;
    }

    std::uint32_t esp_off(std::uint32_t off) const { return this->gp[Register::esp] + off; }
    std::uint32_t current_eax() const { return this->gp[Register::eax]; }
    void push_ecx() { this->push(0x297640u, this->gp[Register::ecx]); }
    void push_esi_edi_size(std::uint32_t alloc) {
        auto &gp = this->gp;
        this->push(0x297649u, gp[Register::esi]);
        this->push(0x29764au, gp[Register::edi]);
        this->push(0x29764bu, 0x6d0u);
        gp[Register::edi] = alloc;
    }
    std::uint32_t call_alloc(std::uint32_t fn) {
        this->call(0x297652u, 0x297654u, fn, [&](State &v) { route(v, fn, 0x297652u); });
        this->gp[Register::esi] = this->gp[Register::eax];
        this->flags.logic(this->gp[Register::esi] & this->gp[Register::esi], 4);
        return this->gp[Register::esi];
    }
    void init_datum() {
        auto &gp = this->gp;
        this->push(0x29765au, gp[Register::ebx]);
        this->push(0x29765bu, gp[Register::edi]);
        this->push(0x29765cu, 0x466df0u);
        this->push(0x297661u, gp[Register::esi]);
        gp[Register::ecx] = this->flags.logic(gp[Register::ecx] ^ gp[Register::ecx], 4);
        gp[Register::edx] = 0x34u;
        gp[Register::ebx] = 0x20u;
        this->call(0x29766eu, 0x297673u, logic::init_datum_target,
                   [&](State &v) { route(v, logic::init_datum_target, 0x29766eu); });
    }
    std::uint32_t or_flag4(std::uint32_t b) { return this->flags.logic((b & 0xffu) | 4u, 1); }
    void pop_ebx() { this->gp[Register::ebx] = this->pop(0x297677u); }
    std::uint32_t bump_channels(std::uint32_t cur, std::uint32_t base) {
        auto &gp = this->gp;
        gp[Register::esi] = cur + base;
        gp[Register::eax] = this->flags.plus(cur, 0x190u, 4);
        return gp[Register::esi];
    }
    void prep_check_heap() {
        this->push(0x297696u, logic::heap_guard_addr);
        this->gp[Register::edi] = 4u;
        this->gp[Register::eax] = this->gp[Register::esp] + 0xcu;
    }
    void call_check_heap() {
        this->call(0x2976acu, 0x2976b1u, logic::check_heap_target,
                   [&](State &v) { route(v, logic::check_heap_target, 0x2976acu); });
    }
    void pop_edi() { this->gp[Register::edi] = this->pop(0x2976b1u); }
    std::uint32_t prepare_channel_loop(std::uint32_t blk) {
        auto &gp = this->gp;
        gp[Register::eax] = blk;
        gp[Register::ecx] = logic::channel_count;
        gp[Register::esi] = this->pop(0x2976bfu);
        return gp[Register::eax];
    }
    bool advance_channel_slot(std::uint32_t &slot) {
        auto &gp = this->gp;
        gp[Register::eax] = this->flags.plus(gp[Register::eax], 0x50u, 4);
        gp[Register::ecx] = this->flags.increment(gp[Register::ecx], 4, true);
        slot = gp[Register::eax];
        return !this->flags.zf;
    }
    void epilogue_and_return() {
        this->gp[Register::ecx] = this->pop(0x2976d2u);
        this->ret(0x2976d3u, 0u);
        this->publish(0x2976d3u);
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
    return run_owner(s, 0x297640u, 0x2976d3u, reference_mode(), verify_mode(), coverage(), summary(), reference,
                     [&](State &v, std::uint32_t *c, Trace<State> *t) { return Adapter<State, Route>(v, c, t, route); });
}

} // namespace halo2::native_final_startup_init_dialogue_data_detail
