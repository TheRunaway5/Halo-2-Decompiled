#pragma once
// Boundary adapter for DirectSound MCPX DSP idle fence wait, 388915
// (native_tu15_sound_frontend_dpc_wait_dsp_idle_systems.hpp).
// ABI: thiscall (ECX = mcpx_apu) -> void, RET 0.
#include "audio/native_tu15_sound_frontend_dpc_wait_dsp_idle_systems.hpp"
#include "gameplay/native_tu15_small_queries_common.hpp"

namespace halo2::native_sound_frontend_dpc_wait_dsp_idle_detail {
using native_object_tick_detail::Trace;
using namespace native_object_tick_detail::boundary;
using native_small_queries_detail::flag;
using native_small_queries_detail::VerifySummary;
using native_small_queries_detail::run_owner;
namespace logic = halo2::native_sound_frontend_dpc_wait_dsp_idle;
using Access = logic::sound_frontend_dpc_wait_dsp_idle::Access;
using Outcome = logic::sound_frontend_dpc_wait_dsp_idle::Outcome;

inline bool reference_mode() { static const bool v = flag("HALO2_REFERENCE_SOUND_FRONTEND_DPC_WAIT_DSP_IDLE"); return v; }
inline bool verify_mode() { static const bool v = flag("HALO2_VERIFY_SOUND_FRONTEND_DPC_WAIT_DSP_IDLE"); return v; }
enum Branch : unsigned { completed_immediately, completed_after_poll, timed_out, branch_count };
static_assert(unsigned(Outcome::timed_out) + 1u == Branch::branch_count);
inline std::atomic<std::uint64_t> &coverage() { static std::atomic<std::uint64_t> v{0}; return v; }
inline VerifySummary &summary() { static VerifySummary v{"Sound frontend DPC wait DSP idle"}; return v; }

inline constexpr std::uint32_t sites[]{
    0x388915u, 0x38891cu, 0x388927u, 0x388931u, 0x38893cu, 0x388941u,
    0x388946u, 0x38894fu, 0x388964u, 0x38896au, 0x38896cu,
};
static_assert(sizeof(sites) / sizeof(sites[0]) == unsigned(Access::fence_target_r) + 1u);

template<class State, class Route>
struct Adapter : Port<State> {
    Route &route;
    Adapter(State &s, std::uint32_t *c, Trace<State> *t, Route &r)
        : Port<State>(s, c, t, {}), route(r) {}

    std::uint32_t instruction(Access a, std::uint32_t) const { return sites[unsigned(a)]; }
    void loaded(Access a, std::uint32_t, std::uint32_t v) {
        if (a == Access::fence_seq_r || a == Access::fence_phys_r ||
            a == Access::fence_seq_reload_r || a == Access::writeback_poll_r) {
            this->gp[eax] = v;
        } else if (a == Access::writeback_ptr_r) {
            this->gp[esi] = v;
        }
    }
    void stored(Access, std::uint32_t, std::uint32_t) {}

    void push_ebx_esi() {
        this->push(0x38891au, this->gp[ebx]);
        this->push(0x38891bu, this->gp[esi]);
    }
    std::uint32_t init_poll_and_inc(std::uint32_t seq) {
        this->push(0x388922u, this->gp[edi]);
        this->push(0x388923u, logic::kMaxPollIterations);
        this->gp[eax] = this->flags.increment(seq, 4, false);
        this->gp[ebx] = this->pop(0x388926u);
        return this->gp[eax];
    }
    std::uint32_t setup_hw_and_invert(std::uint32_t seq) {
        this->gp[edi] = this->gp[ecx] + 8u;
        this->gp[eax] = ~seq;
        return this->gp[edi];
    }
    void call_lock(std::uint32_t pc_push, std::uint32_t pc_call, std::uint32_t pc_ret, std::uint32_t hw, std::uint32_t arg) {
        this->push(pc_push, arg);
        this->gp[ecx] = hw;
        this->call_routed(route, pc_call, pc_ret, logic::kSetApuLockTarget);
    }
    void prepare_unlock_push(std::uint32_t hw) {
        this->push(0x38894bu, 0u);
        this->gp[ecx] = hw;
    }
    void call_unlock(std::uint32_t pc_call, std::uint32_t pc_ret) {
        this->call_routed(route, pc_call, pc_ret, logic::kSetApuLockTarget);
    }
    bool equals32(std::uint32_t a, std::uint32_t b) {
        this->flags.minus(a, b, 4);
        return this->flags.zf;
    }
    bool dec_budget_is_zero() {
        this->gp[eax] = this->gp[ebx];
        this->gp[ebx] = this->flags.increment(this->gp[ebx], 4, true);
        this->flags.logic(this->gp[eax] & this->gp[eax], 4);
        return this->flags.zf;
    }
    void push_stall_arg() { this->push(0x388962u, 1u); }
    void call_stall(std::uint32_t target) { this->call_routed(route, 0x388964u, 0x38896au, target); }
    void finish() {
        this->gp[edi] = this->pop(0x388974u);
        this->gp[esi] = this->pop(0x388975u);
        this->gp[ebx] = this->pop(0x388976u);
        this->ret(0x388977u, 0u);
        this->publish(0x388977u);
    }

    void run() {
        Memory<Adapter> memory{*this};
        const auto outcome = logic::sound_frontend_dpc_wait_dsp_idle::run(memory, *this);
        this->reached(unsigned(outcome));
    }
};

template<class State, class Reference, class Route>
bool bridge(State &s, Reference reference, Route route) {
    return run_owner(s, 0x388915u, 0x388977u, reference_mode(), verify_mode(), coverage(), summary(), reference,
        [&](State &v, std::uint32_t *c, Trace<State> *t) { return Adapter<State, Route>(v, c, t, route); });
}
} // namespace halo2::native_sound_frontend_dpc_wait_dsp_idle_detail
