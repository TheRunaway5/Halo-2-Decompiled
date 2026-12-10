#pragma once
// Boundary adapter for Win32 VirtualFree thunk, 33788A
// (native_tu15_win32_virtual_free_thunk_systems.hpp).
// ABI: [ESP+4]=base, [ESP+8]=size, [ESP+12]=free_type -> EAX=1/0 (RET 12).
// HALO2_REFERENCE_WIN32_VIRTUAL_FREE_THUNK=1 restores the translated body.
// HALO2_VERIFY_WIN32_VIRTUAL_FREE_THUNK=1 records the native run and replays
// the unmodified translated body against it.
#include "physics/native_tu15_win32_virtual_free_thunk_systems.hpp"
#include "physics/native_tu15_pool_startup_port.hpp"
#include <cstddef>
#include <cstdint>

namespace halo2::native_win32_virtual_free_thunk_detail {
using native_object_tick_detail::Trace;
using namespace native_object_tick_detail::boundary;
using native_small_queries_detail::flag;
using native_small_queries_detail::VerifySummary;
using native_small_queries_detail::run_owner;
namespace logic = halo2::native_win32_virtual_free_thunk;
using Access = logic::win32_virtual_free_thunk::Access;
using Outcome = logic::win32_virtual_free_thunk::Outcome;

inline bool reference_mode() { static const bool v = flag("HALO2_REFERENCE_WIN32_VIRTUAL_FREE_THUNK"); return v; }
inline bool verify_mode() { static const bool v = flag("HALO2_VERIFY_WIN32_VIRTUAL_FREE_THUNK"); return v; }
enum Branch : unsigned { invalid_release_size, succeeded, nt_failed, branch_count };
static_assert(unsigned(Outcome::nt_failed) + 1u == Branch::branch_count);
inline std::atomic<std::uint64_t> &coverage() { static std::atomic<std::uint64_t> v{0}; return v; }
inline VerifySummary &summary() { static VerifySummary v{"Win32 VirtualFree thunk"}; return v; }

inline constexpr std::uint32_t sites[]{
    0x33788du, // arg_free_type_hi_read
    0x337893u, // arg_size_check_read
    0x3378a0u, // arg_free_type_read
    0x3378abu, // nt_free_iat_read
};

template<class State, class Route> struct Adapter : halo2::native_pool_startup_detail::PoolStartupPort<State, 0x3b50u> {
    Route &route;
    Adapter(State &s, std::uint32_t *c, Trace<State> *t, Route &r)
        : halo2::native_pool_startup_detail::PoolStartupPort<State, 0x3b50u>(s, c, t, {}), route(r) {}

    std::uint32_t instruction(Access a, std::uint32_t) const { return sites[unsigned(a)]; }

    std::uint32_t prologue() {
        this->push(0x33788au, this->gp[ebp]);
        this->gp[ebp] = this->gp[esp];
        return this->gp[ebp];
    }

    bool has_mem_release_bit(std::uint8_t hi) {
        this->flags.logic(std::uint32_t(hi) & std::uint32_t(logic::mem_release_hi_byte_mask), 1);
        return !this->flags.zf;
    }

    bool is_nonzero_size(std::uint32_t sz) {
        this->flags.minus(sz, 0u, 4);
        return !this->flags.zf;
    }

    void push_nt_free_args(std::uint32_t free_type) {
        this->push(0x3378a0u, free_type);
        this->gp[eax] = this->gp[ebp] + 0xcu;
        this->push(0x3378a6u, this->gp[eax]);
        this->gp[eax] = this->gp[ebp] + 0x8u;
        this->push(0x3378aau, this->gp[eax]);
    }

    std::uint32_t call_nt_free(std::uint32_t target) {
        this->call_routed(route, 0x3378abu, 0x33b401u, target);
        return this->gp[eax];
    }

    bool is_nt_error(std::uint32_t status) {
        this->flags.logic(status & status, 4);
        return this->flags.sf != this->flags.of;
    }

    void push_invalid_param_and_set_last_error(std::uint32_t status, std::uint32_t target) {
        this->push(0x337899u, status);
        this->call_routed(route, 0x3378bbu, 0x33b410u, target);
        this->gp[eax] = this->flags.logic(this->gp[eax] ^ this->gp[eax], 4);
    }

    void push_nt_status_and_set_last_error(std::uint32_t status, std::uint32_t target) {
        this->push(0x3378bau, status);
        this->call_routed(route, 0x3378bbu, 0x33b410u, target);
        this->gp[eax] = this->flags.logic(this->gp[eax] ^ this->gp[eax], 4);
    }

    void set_result_one() {
        this->gp[eax] = this->flags.logic(this->gp[eax] ^ this->gp[eax], 4);
        this->gp[eax] = this->flags.increment(this->gp[eax], 4, false);
    }

    void finish() {
        this->gp[ebp] = this->pop(0x3378c2u);
        this->ret(0x3378c3u, logic::ret_pop_bytes);
        this->publish(0x3378c3u);
    }

    void loaded(Access, std::uint32_t, std::uint32_t) {}
    void stored(Access, std::uint32_t, std::uint32_t) {}

    void run() {
        Memory<Adapter> memory{*this};
        const auto outcome = logic::win32_virtual_free_thunk::run(memory, *this);
        this->reached(unsigned(outcome));
    }
};

template<class State, class Reference, class Route>
bool bridge(State &s, Reference reference, Route route) {
    return run_owner(s, 0x33b3dau, 0x33b413u, reference_mode(), verify_mode(), coverage(), summary(), reference,
        [&](State &v, std::uint32_t *c, Trace<State> *t) { return Adapter<State, Route>(v, c, t, route); });
}
} // namespace halo2::native_win32_virtual_free_thunk_detail
