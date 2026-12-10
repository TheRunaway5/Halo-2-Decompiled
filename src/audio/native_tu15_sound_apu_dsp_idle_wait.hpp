#pragma once
// Boundary adapter for MCPX APU DSP idle/pause synchronization, 38EB16
// (native_tu15_sound_apu_dsp_idle_wait_systems.hpp).
// ABI: thiscall ECX (unused), stdcall (uint32_t pause) -> EAX = status (RET 4).
// Direct calls: run_383d70, run_383d92; dispatches 0x38A9C4, 0x3894E7, and [0x41B7B8].
// HALO2_REFERENCE_SOUND_APU_DSP_IDLE_WAIT=1 restores the translated body.
// HALO2_VERIFY_SOUND_APU_DSP_IDLE_WAIT=1 records the native run and replays
// the unmodified translated body against it.
#include "audio/native_tu15_sound_apu_dsp_idle_wait_systems.hpp"
#include "gameplay/native_tu15_small_queries_common.hpp"

namespace halo2::native_sound_apu_dsp_idle_wait_detail {
using native_object_tick_detail::Trace;
using namespace native_object_tick_detail::boundary;
using native_small_queries_detail::flag;
using native_small_queries_detail::VerifySummary;
using native_small_queries_detail::run_owner;
namespace logic = halo2::native_sound_apu_dsp_idle_wait;
using Access = logic::sound_apu_dsp_idle_wait::Access;
using Outcome = logic::sound_apu_dsp_idle_wait::Outcome;

inline bool reference_mode() { static const bool v = flag("HALO2_REFERENCE_SOUND_APU_DSP_IDLE_WAIT"); return v; }
inline bool verify_mode() { static const bool v = flag("HALO2_VERIFY_SOUND_APU_DSP_IDLE_WAIT"); return v; }
enum Branch : unsigned {
    resumed,
    vp_busy_abort,
    gp_inactive_abort,
    paused_no_isr_event,
    paused_event_signaled,
    paused_event_timeout,
    branch_count,
};
static_assert(unsigned(Outcome::paused_event_timeout) == Branch::paused_event_timeout);
inline std::atomic<std::uint64_t> &coverage() { static std::atomic<std::uint64_t> v{0}; return v; }
inline VerifySummary &summary() { static VerifySummary v{"Sound APU DSP idle wait"}; return v; }

inline constexpr std::uint32_t sites[]{
    0x38eb29u, 0x38eb2cu, 0x38eb2fu, 0x38eb37u, 0x38eb40u, 0x38eb47u,
    0x38eb50u, 0x38eb63u, 0x38eb66u, 0x38eb73u, 0x38eb79u, 0x38eb85u,
    0x38eb88u, 0x38eb90u, 0x38eb9du, 0x38ebc2u, 0x38ebcau, 0x38ebd7u,
    0x38ebe9u,
};
static_assert(sizeof(sites) / sizeof(sites[0]) == unsigned(Access::ret_status_read) + 1u);

template<class State, class RaiseChild, class LowerChild, class Dispatch>
struct Adapter : Port<State> {
    RaiseChild &raise_child;
    LowerChild &lower_child;
    Dispatch &dispatch_child;
    Adapter(State &s, std::uint32_t *c, Trace<State> *t, RaiseChild &rc, LowerChild &lc, Dispatch &dc)
        : Port<State>(s, c, t, {}), raise_child(rc), lower_child(lc), dispatch_child(dc) {}

    std::uint32_t instruction(Access a, std::uint32_t) const { return sites[unsigned(a)]; }
    std::uint32_t ebp_off(std::uint32_t off) const { return this->gp[ebp] + off; }

    void dispatch_at(std::uint32_t target, std::uint32_t site, std::uint32_t ret_pc) {
        this->push(site, ret_pc);
        this->enter(target, [&](State &st) { dispatch_child(st, target, site, false); });
    }

    void prologue_begin() {
        auto &gp = this->gp;
        this->push(0x38eb16u, gp[ebp]);
        gp[ebp] = gp[esp];
        gp[esp] = this->flags.minus(gp[esp], logic::stack_frame_bytes, 4);
        this->push(0x38eb1cu, gp[ebx]);
        this->push(0x38eb1du, gp[esi]);
        gp[esi] = this->flags.logic(gp[esi] ^ gp[esi], 4);
        this->push(0x38eb20u, gp[edi]);
        gp[ecx] = gp[ebp] + 0xfffffff0u;
        gp[ebx] = logic::max_wait_iterations;
    }

    void call_irql_raise() {
        this->call(0x38eb32u, 0x38eb37u, logic::irql_raise_target, raise_child);
    }

    bool is_zero_esi(std::uint32_t v) {
        this->flags.minus(v, this->gp[esi], 4);
        return this->flags.zf;
    }

    bool test_vp_busy(std::uint32_t v) {
        this->flags.logic((v & 0xffu) & logic::vp_busy_mask, 1);
        return !this->flags.zf;
    }

    bool test_gp_running(std::uint32_t v) {
        this->flags.logic(v & logic::gp_running_mask, 4);
        return !this->flags.zf;
    }

    std::uint32_t set_edi_one() {
        auto &gp = this->gp;
        gp[edi] = this->flags.logic(gp[edi] ^ gp[edi], 4);
        gp[edi] = this->flags.increment(gp[edi], 4, false);
        return gp[edi];
    }

    bool is_fifo_ready(std::uint32_t fifo) {
        auto &gp = this->gp;
        gp[eax] = this->flags.logic(fifo & logic::fifo_align_mask, 4);
        this->flags.minus(gp[eax], logic::fifo_ready_threshold, 4);
        return !this->flags.cf;
    }

    void push_timeout_for_sleep() { this->push(0x38ebc1u, this->gp[ebx]); }
    void dispatch_nosync_sleep(std::uint32_t fn) { dispatch_at(fn, 0x38ebc2u, 0x38ebc8u); }

    void set_ecx_local_event() { this->gp[ecx] = this->gp[ebp] + 0xfffffff8u; }
    void dispatch_event_arm() { dispatch_at(logic::event_toggle_target, 0x38eb8bu, 0x38eb90u); }

    bool dispatch_event_poll() {
        this->gp[ecx] = this->gp[ebp] + 0xfffffff8u;
        this->push(0x38ebadu, this->gp[esi]);
        dispatch_at(logic::event_poll_target, 0x38ebaeu, 0x38ebb3u);
        this->flags.logic(this->gp[eax] & this->gp[eax], 4);
        return !this->flags.zf;
    }

    void push_one_for_sleep() { this->push(0x38eb9cu, this->gp[edi]); }
    void dispatch_loop_sleep(std::uint32_t fn) { dispatch_at(fn, 0x38eb9du, 0x38eba3u); }

    bool decrement_wait_budget_exhausted() {
        auto &gp = this->gp;
        gp[eax] = gp[ebx];
        gp[ebx] = this->flags.increment(gp[ebx], 4, true);
        this->flags.logic(gp[eax] & gp[eax], 4);
        return this->flags.zf;
    }

    void dispatch_event_disarm() {
        this->gp[ecx] = this->gp[ebp] + 0xfffffff8u;
        dispatch_at(logic::event_toggle_target, 0x38ebbau, 0x38ebbfu);
    }

    void call_irql_lower() {
        this->gp[ecx] = this->gp[ebp] + 0xfffffff0u;
        this->call(0x38ebe4u, 0x38ebe9u, logic::irql_lower_target, lower_child);
    }

    void finish() {
        auto &gp = this->gp;
        gp[edi] = this->pop(0x38ebecu);
        gp[esi] = this->pop(0x38ebedu);
        gp[ebx] = this->pop(0x38ebeeu);
        gp[esp] = gp[ebp];
        gp[ebp] = this->pop(0x38ebefu);
        this->ret(0x38ebf0u, logic::stack_cleanup_bytes);
        this->publish(0x38ebf0u);
    }

    void loaded(Access a, std::uint32_t, std::uint32_t v) {
        using enum Access;
        if (a == pause_fifo_read || a == resume_fifo_read || a == isr_event_read || a == ret_status_read) {
            this->gp[eax] = v;
        }
    }

    void stored(Access, std::uint32_t, std::uint32_t) {}

    void run() {
        Memory<Adapter> memory{*this};
        const auto outcome = logic::sound_apu_dsp_idle_wait::run(memory, *this);
        this->reached(unsigned(outcome));
    }
};

template<class State, class Reference, class RaiseChild, class LowerChild, class Dispatch>
bool bridge(State &s, Reference reference, RaiseChild raise_child, LowerChild lower_child, Dispatch dispatch_child) {
    return run_owner(s, 0x38eb16u, 0x38ebf0u, reference_mode(), verify_mode(), coverage(), summary(), reference,
        [&](State &v, std::uint32_t *c, Trace<State> *t) {
            return Adapter<State, RaiseChild, LowerChild, Dispatch>(v, c, t, raise_child, lower_child, dispatch_child);
        });
}
} // namespace halo2::native_sound_apu_dsp_idle_wait_detail
