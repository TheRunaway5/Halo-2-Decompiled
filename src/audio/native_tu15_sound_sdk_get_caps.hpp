#pragma once
// Boundary adapter for DirectSound GetCaps query, 3842B0
// (native_tu15_sound_sdk_get_caps_systems.hpp).
// ABI: stdcall (this_ignored, DsCapsOutput *out) -> HRESULT, RET 8.
#include "audio/native_tu15_sound_sdk_get_caps_systems.hpp"
#include "gameplay/native_tu15_small_queries_common.hpp"

namespace halo2::native_sound_sdk_get_caps_detail {
using native_object_tick_detail::Trace;
using namespace native_object_tick_detail::boundary;
using native_small_queries_detail::flag;
using native_small_queries_detail::VerifySummary;
using native_small_queries_detail::run_owner;
namespace logic = halo2::native_sound_sdk_get_caps;
using Access = logic::sound_sdk_get_caps::Access;
using Outcome = logic::sound_sdk_get_caps::Outcome;

inline bool reference_mode() { static const bool v = flag("HALO2_REFERENCE_SOUND_SDK_GET_CAPS"); return v; }
inline bool verify_mode() { static const bool v = flag("HALO2_VERIFY_SOUND_SDK_GET_CAPS"); return v; }
enum Branch : unsigned { failed_unlocked, failed_locked, succeeded_unlocked, succeeded_locked, branch_count };
static_assert(unsigned(Outcome::succeeded_locked) + 1u == Branch::branch_count);
inline std::atomic<std::uint64_t> &coverage() { static std::atomic<std::uint64_t> v{0}; return v; }
inline VerifySummary &summary() { static VerifySummary v{"Sound SDK get caps"}; return v; }

inline constexpr std::uint32_t sites[]{
    0x3842b5u, 0x3842cau, 0x3842d7u, 0x3842ddu, 0x3842e1u, 0x3842e3u, 0x3842e9u,
    0x3842ecu, 0x3842f3u, 0x3842f6u, 0x3842fcu, 0x384306u, 0x384311u,
};
static_assert(sizeof(sites) / sizeof(sites[0]) == unsigned(Access::leave_cs_ok_fn_r) + 1u);

template<class State, class Route>
struct Adapter : Port<State> {
    Route &route;
    bool shutdown_zf{};
    Adapter(State &s, std::uint32_t *c, Trace<State> *t, Route &r)
        : Port<State>(s, c, t, {}), route(r) {}

    std::uint32_t instruction(Access a, std::uint32_t) const { return sites[unsigned(a)]; }
    std::uint32_t esp() const { return this->gp[Register::esp]; }
    void loaded(Access a, std::uint32_t, std::uint32_t v) {
        if (a == Access::free_2d_r || a == Access::free_3d_r || a == Access::free_sges_r || a == Access::mem_pool_r)
            this->gp[edx] = v;
        else if (a == Access::arg_out_r) this->gp[eax] = v;
        else if (a == Access::mem_extra_r) this->gp[esi] = v;
    }
    void stored(Access, std::uint32_t, std::uint32_t) {}

    std::uint32_t call_enter_lock() {
        this->call_routed(route, 0x3842b0u, 0x3842b5u, logic::kEnterApiLockTarget);
        return this->gp[eax];
    }
    bool capture_lock_and_check_shutdown(std::uint32_t lock_ret, std::uint32_t shutdown) {
        this->flags.minus(shutdown, 0u, 4);
        this->gp[ecx] = lock_ret & 0xffu;
        shutdown_zf = this->flags.zf;
        if (!shutdown_zf) {
            this->flags.logic(this->gp[ecx] & this->gp[ecx], 4);
            return !this->flags.zf;
        }
        return this->gp[ecx] != 0u;
    }
    bool shutdown_is_zero() const { return shutdown_zf; }
    void push_cs_addr(std::uint32_t pc, std::uint32_t addr) { this->push(pc, addr); }
    void call_leave_cs(std::uint32_t pc_call, std::uint32_t pc_ret, std::uint32_t target) {
        this->call_routed(route, pc_call, pc_ret, target);
    }
    void push_esi() { this->push(0x3842f2u, this->gp[esi]); }
    void pop_esi() { this->gp[esi] = this->pop(0x384309u); }
    std::uint32_t add_mem_and_test_lock(std::uint32_t m1, std::uint32_t m0) {
        this->gp[esi] = this->flags.plus(m1, m0, 4);
        this->flags.logic(this->gp[ecx] & this->gp[ecx], 4);
        return this->gp[esi];
    }
    void finish_fail() {
        this->gp[eax] = logic::kHresultFail;
        this->ret(0x384319u, 8u);
        this->publish(0x384319u);
    }
    void finish_ok() {
        this->gp[eax] = this->flags.logic(this->gp[eax] ^ this->gp[eax], 4);
        this->ret(0x384319u, 8u);
        this->publish(0x384319u);
    }

    void run() {
        Memory<Adapter> memory{*this};
        const auto outcome = logic::sound_sdk_get_caps::run(memory, *this);
        this->reached(unsigned(outcome));
    }
};

template<class State, class Reference, class Route>
bool bridge(State &s, Reference reference, Route route) {
    return run_owner(s, 0x3842b0u, 0x384319u, reference_mode(), verify_mode(), coverage(), summary(), reference,
        [&](State &v, std::uint32_t *c, Trace<State> *t) { return Adapter<State, Route>(v, c, t, route); });
}
} // namespace halo2::native_sound_sdk_get_caps_detail
