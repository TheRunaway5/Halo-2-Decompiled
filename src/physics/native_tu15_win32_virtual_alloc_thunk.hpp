#pragma once
// Boundary adapter for Win32 VirtualAlloc thunk, 33785C
// (native_tu15_win32_virtual_alloc_thunk_systems.hpp).
// ABI: [ESP+4]=base, [ESP+8]=size, [ESP+12]=type, [ESP+16]=protect -> EAX=ptr/0 (RET 16).
// HALO2_REFERENCE_WIN32_VIRTUAL_ALLOC_THUNK=1 restores the translated body.
// HALO2_VERIFY_WIN32_VIRTUAL_ALLOC_THUNK=1 records the native run and replays
// the unmodified translated body against it.
#include "physics/native_tu15_win32_virtual_alloc_thunk_systems.hpp"
#include "physics/native_tu15_pool_startup_port.hpp"
#include <cstddef>
#include <cstdint>

namespace halo2::native_win32_virtual_alloc_thunk_detail {
using native_object_tick_detail::Trace;
using namespace native_object_tick_detail::boundary;
using native_small_queries_detail::flag;
using native_small_queries_detail::VerifySummary;
using native_small_queries_detail::run_owner;
namespace logic = halo2::native_win32_virtual_alloc_thunk;
using Access = logic::win32_virtual_alloc_thunk::Access;
using Outcome = logic::win32_virtual_alloc_thunk::Outcome;

inline bool reference_mode() { static const bool v = flag("HALO2_REFERENCE_WIN32_VIRTUAL_ALLOC_THUNK"); return v; }
inline bool verify_mode() { static const bool v = flag("HALO2_VERIFY_WIN32_VIRTUAL_ALLOC_THUNK"); return v; }
enum Branch : unsigned { succeeded, failed, branch_count };
static_assert(unsigned(Outcome::failed) + 1u == Branch::branch_count);
inline std::atomic<std::uint64_t> &coverage() { static std::atomic<std::uint64_t> v{0}; return v; }
inline VerifySummary &summary() { static VerifySummary v{"Win32 VirtualAlloc thunk"}; return v; }

inline constexpr std::uint32_t sites[]{
    0x33785fu, // arg_protect_read
    0x337865u, // arg_alloc_type_read
    0x33786fu, // nt_alloc_iat_read
    0x337879u, // out_base_addr_read
};

template<class State, class Route> struct Adapter : halo2::native_pool_startup_detail::PoolStartupPort<State, 0x3b50u> {
    Route &route;
    Adapter(State &s, std::uint32_t *c, Trace<State> *t, Route &r)
        : halo2::native_pool_startup_detail::PoolStartupPort<State, 0x3b50u>(s, c, t, {}), route(r) {}

    std::uint32_t instruction(Access a, std::uint32_t) const { return sites[unsigned(a)]; }

    std::uint32_t prologue() {
        this->push(0x33785cu, this->gp[ebp]);
        this->gp[ebp] = this->gp[esp];
        return this->gp[ebp];
    }

    void push_protect_and_lea_size(std::uint32_t protect) {
        this->push(0x33785fu, protect);
        this->gp[eax] = this->gp[ebp] + 0xcu;
    }

    void push_alloc_args(std::uint32_t alloc_type, std::uint32_t zero_bits) {
        this->push(0x337865u, alloc_type);
        this->push(0x337868u, this->gp[eax]);
        this->push(0x337869u, zero_bits);
        this->gp[eax] = this->gp[ebp] + 0x8u;
        this->push(0x33786eu, this->gp[eax]);
    }

    std::uint32_t call_nt_alloc(std::uint32_t target) {
        this->call_routed(route, 0x33786fu, 0x33b3c5u, target);
        return this->gp[eax];
    }

    bool is_nt_error(std::uint32_t status) {
        this->flags.logic(status & status, 4);
        return this->flags.sf != this->flags.of;
    }

    void call_set_last_error_and_zero(std::uint32_t status, std::uint32_t target) {
        this->push(0x33787eu, status);
        this->call_routed(route, 0x33787fu, 0x33b3d4u, target);
        this->gp[eax] = this->flags.logic(this->gp[eax] ^ this->gp[eax], 4);
    }

    void finish() {
        this->gp[ebp] = this->pop(0x337886u);
        this->ret(0x337887u, logic::ret_pop_bytes);
        this->publish(0x337887u);
    }

    void loaded(Access a, std::uint32_t, std::uint32_t value) {
        if (a == Access::out_base_addr_read) this->gp[eax] = value;
    }

    void stored(Access, std::uint32_t, std::uint32_t) {}

    void run() {
        Memory<Adapter> memory{*this};
        const auto outcome = logic::win32_virtual_alloc_thunk::run(memory, *this);
        this->reached(unsigned(outcome));
    }
};

template<class State, class Reference, class Route>
bool bridge(State &s, Reference reference, Route route) {
    return run_owner(s, 0x33b3acu, 0x33b3d7u, reference_mode(), verify_mode(), coverage(), summary(), reference,
        [&](State &v, std::uint32_t *c, Trace<State> *t) { return Adapter<State, Route>(v, c, t, route); });
}
} // namespace halo2::native_win32_virtual_alloc_thunk_detail
