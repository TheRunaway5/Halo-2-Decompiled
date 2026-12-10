#pragma once
// Boundary adapter for DirectSound MCPX voice pause-state transition, 38B2DA
// (native_tu15_sound_frontend_dpc_update_pause_state_systems.hpp).
// ABI: thiscall (ECX = voice, [ESP+4] = pause_bits) -> HRESULT, RET 4.
#include "audio/native_tu15_sound_frontend_dpc_update_pause_state_systems.hpp"
#include "gameplay/native_tu15_small_queries_common.hpp"

namespace halo2::native_sound_frontend_dpc_update_pause_state_detail {
using native_object_tick_detail::Trace;
using namespace native_object_tick_detail::boundary;
using native_small_queries_detail::flag;
using native_small_queries_detail::VerifySummary;
using native_small_queries_detail::run_owner;
namespace logic = halo2::native_sound_frontend_dpc_update_pause_state;
using Access = logic::sound_frontend_dpc_update_pause_state::Access;
using Outcome = logic::sound_frontend_dpc_update_pause_state::Outcome;

inline bool reference_mode() { static const bool v = flag("HALO2_REFERENCE_SOUND_FRONTEND_DPC_UPDATE_PAUSE_STATE"); return v; }
inline bool verify_mode() { static const bool v = flag("HALO2_VERIFY_SOUND_FRONTEND_DPC_UPDATE_PAUSE_STATE"); return v; }
enum Branch : unsigned { unchanged, updated_no_hw, updated_with_hw, branch_count };
static_assert(unsigned(Outcome::updated_with_hw) + 1u == Branch::branch_count);
inline std::atomic<std::uint64_t> &coverage() { static std::atomic<std::uint64_t> v{0}; return v; }
inline VerifySummary &summary() { static VerifySummary v{"Sound frontend DPC update pause state"}; return v; }

inline constexpr std::uint32_t sites[]{
    0x38b2e0u, 0x38b2e0u, 0x38b2e4u, 0x38b2e4u, 0x38b2fau, 0x38b302u, 0x38b302u, 0x38b307u,
    0x38b310u, 0x38b315u, 0x38b323u, 0x38b32eu, 0x38b338u, 0x38b33bu, 0x38b353u, 0x38b35du,
    0x38b36au, 0x38b385u, 0x38b38au, 0x38b390u, 0x38b3a6u, 0x38b3b6u,
};
static_assert(sizeof(sites) / sizeof(sites[0]) == unsigned(Access::hr_ret_r) + 1u);

inline void set_low16(std::uint32_t &reg, std::uint32_t v) { reg = (reg & 0xffff0000u) | (v & 0xffffu); }

template<class State, class Route>
struct Adapter : Port<State> {
    Route &route;
    Adapter(State &s, std::uint32_t *c, Trace<State> *t, Route &r)
        : Port<State>(s, c, t, {}), route(r) {}

    std::uint32_t instruction(Access a, std::uint32_t) const { return sites[unsigned(a)]; }
    void loaded(Access a, std::uint32_t, std::uint32_t v) {
        switch (a) {
            case Access::status_initial_r:
                set_low16(this->gp[eax], v);
                break;
            case Access::arg_dpc_r:
            case Access::arg_hw_r:
            case Access::hr_ret_r:
                this->gp[eax] = v;
                break;
            case Access::status_dpc_r:
            case Access::status_active_r:
                set_low_byte(this->gp[ecx], v);
                break;
            case Access::status_hw_r:
                set_low16(this->gp[ecx], v);
                break;
            case Access::apu_ptr_r:
            case Access::voice_count_r:
                this->gp[ecx] = v;
                break;
            case Access::fifo_status_r:
            case Access::arg_apply_r:
                this->gp[edx] = v;
                break;
            case Access::hw_voice_idx_r:
            case Access::voice_count_loop_r:
                this->gp[ebx] = v;
                break;
            default:
                break;
        }
    }
    void stored(Access, std::uint32_t, std::uint32_t) {}

    std::uint32_t prolog_frame() {
        this->push(0x38b2dau, this->gp[ebp]);
        this->gp[ebp] = this->gp[esp];
        this->gp[esp] = this->flags.minus(this->gp[esp], 0xcu, 4);
        return this->gp[ebp];
    }
    std::uint32_t clear32(std::uint32_t v) { return this->flags.logic(v & 0u, 4); }
    std::uint32_t enter_irql_guard(std::uint32_t guard_addr) {
        this->push(0x38b2e8u, this->gp[ebx]);
        this->push(0x38b2e9u, this->gp[esi]);
        this->gp[esi] = this->gp[ecx];
        this->push(0x38b2ecu, this->gp[edi]);
        this->gp[ecx] = guard_addr;
        this->call_routed(route, 0x38b2f0u, 0x38b2f5u, logic::kRaiseIrqlTarget);
        return this->gp[esi];
    }
    std::uint32_t init_status_addr(std::uint32_t voice) {
        this->gp[eax] = this->flags.logic(this->gp[eax] ^ this->gp[eax], 4);
        this->gp[edi] = voice + 0x12u;
        return this->gp[edi];
    }
    void set_pause_mask_ebx() { this->gp[ebx] = logic::kPauseBitsMask; }
    std::uint32_t and32_ebx(std::uint32_t v) { return this->flags.logic(v & this->gp[ebx], 4); }
    std::uint32_t mask_eax_ebx(std::uint32_t) {
        this->gp[eax] = this->flags.logic(this->gp[eax] & this->gp[ebx], 4);
        return this->gp[eax];
    }
    bool equals32(std::uint32_t a, std::uint32_t b) {
        this->flags.minus(a, b, 4);
        return this->flags.zf;
    }
    void clear_ecx() { this->gp[ecx] = this->flags.logic(this->gp[ecx] ^ this->gp[ecx], 4); }
    bool pause_bit40_changed(std::uint32_t, std::uint32_t) {
        this->gp[eax] = this->flags.logic(this->gp[eax] & 0x40u, 4);
        this->gp[ecx] = this->flags.logic(this->gp[ecx] & 0x40u, 4);
        this->flags.minus(this->gp[eax], this->gp[ecx], 4);
        return !this->flags.zf;
    }
    bool test_eax_nonzero() {
        this->flags.logic(this->gp[eax] & this->gp[eax], 4);
        return !this->flags.zf;
    }
    void push_voice(std::uint32_t voice) { this->push(0x38b326u, voice); }
    std::uint32_t call_enter_deferred(std::uint32_t) {
        this->call_routed(route, 0x38b329u, 0x38b32eu, logic::kEnterDeferredPauseTarget);
        return this->gp[eax];
    }
    void call_leave_deferred(std::uint32_t) {
        this->call_routed(route, 0x38b333u, 0x38b338u, logic::kLeaveDeferredPauseTarget);
    }
    bool pause_aggregate_changed(std::uint32_t, std::uint32_t) {
        set_low16(this->gp[ecx], this->flags.logic((this->gp[ecx] & 0xffffu) & (this->gp[ebx] & 0xffffu), 2));
        set_low16(this->gp[ecx], this->flags.minus(0u, this->gp[ecx] & 0xffffu, 2));
        this->gp[ecx] = this->flags.borrow(this->gp[ecx], this->gp[ecx], 4);
        this->gp[edx] = this->flags.logic(this->gp[edx] ^ this->gp[edx], 4);
        this->gp[ecx] = this->flags.minus(0u, this->gp[ecx], 4);
        this->flags.logic(this->gp[eax] & this->gp[eax], 4);
        set_low_byte(this->gp[edx], !this->flags.zf ? 1u : 0u);
        this->flags.minus(this->gp[ecx], this->gp[edx], 4);
        return !this->flags.zf;
    }
    bool is_voice_active(std::uint32_t) {
        set_low_byte(this->gp[ecx], this->flags.logic((this->gp[ecx] & 0xffu) & 3u, 1));
        this->flags.minus(this->gp[ecx] & 0xffu, 3u, 1);
        return this->flags.zf;
    }
    std::uint32_t compute_hw_pause_bit(std::uint32_t) {
        this->gp[eax] = this->flags.minus(0u, this->gp[eax], 4);
        this->gp[eax] = this->flags.borrow(this->gp[eax], this->gp[eax], 4);
        this->gp[eax] = this->flags.logic(this->gp[eax] & 0x40000u, 4);
        return this->gp[eax];
    }
    bool fifo_below_count(std::uint32_t fifo, std::uint32_t count) {
        this->gp[edx] = this->flags.right(fifo, 2u, 4, false);
        this->flags.minus(this->gp[edx], count, 4);
        return this->flags.cf;
    }
    bool has_hw_voices(std::uint32_t count) {
        this->gp[edx] = this->flags.logic(this->gp[edx] ^ this->gp[edx], 4);
        this->flags.logic(count & count, 4);
        return !(this->flags.cf || this->flags.zf);
    }
    std::uint32_t prepare_hw_loop(std::uint32_t cmd, std::uint32_t voice) {
        this->gp[eax] = this->flags.logic(cmd & 0xffff0000u, 4);
        this->gp[ecx] = voice + 0xcu;
        return this->gp[eax];
    }
    std::uint32_t or_hw_cmd(std::uint32_t hw_idx, std::uint32_t cmd_hi) {
        this->gp[ebx] = this->flags.logic(hw_idx | cmd_hi, 4);
        return this->gp[ebx];
    }
    bool step_hw_loop(std::uint32_t &idx, std::uint32_t &ptr, std::uint32_t limit) {
        this->gp[edx] = this->flags.increment(this->gp[edx], 4, false);
        this->gp[ecx] = this->flags.increment(this->gp[ecx], 4, false);
        this->gp[ecx] = this->flags.increment(this->gp[ecx], 4, false);
        idx = this->gp[edx];
        ptr = this->gp[ecx];
        this->flags.minus(this->gp[edx], limit, 4);
        return this->flags.cf;
    }
    void call_clear_status_bits(std::uint32_t status_addr) {
        set_low16(this->gp[edx], 0xfbbbu);
        this->gp[ecx] = status_addr;
        this->call_routed(route, 0x38b3a1u, 0x38b3a6u, logic::kClearStatusBitsTarget);
    }
    void call_set_status_bits(std::uint32_t) {
        this->call_routed(route, 0x38b3a9u, 0x38b3aeu, logic::kSetStatusBitsTarget);
    }
    void leave_irql(std::uint32_t guard_addr) {
        this->gp[ecx] = guard_addr;
        this->call_routed(route, 0x38b3b1u, 0x38b3b6u, logic::kLowerIrqlTarget);
    }
    void finish() {
        this->gp[edi] = this->pop(0x38b3b9u);
        this->gp[esi] = this->pop(0x38b3bau);
        this->gp[ebx] = this->pop(0x38b3bbu);
        this->gp[esp] = this->gp[ebp];
        this->gp[ebp] = this->pop(0x38b3bcu);
        this->ret(0x38b3bdu, 4u);
        this->publish(0x38b3bdu);
    }

    void run() {
        Memory<Adapter> memory{*this};
        const auto outcome = logic::sound_frontend_dpc_update_pause_state::run(memory, *this);
        this->reached(unsigned(outcome));
    }
};

template<class State, class Reference, class Route>
bool bridge(State &s, Reference reference, Route route) {
    return run_owner(s, 0x38b2dau, 0x38b3bdu, reference_mode(), verify_mode(), coverage(), summary(), reference,
        [&](State &v, std::uint32_t *c, Trace<State> *t) { return Adapter<State, Route>(v, c, t, route); });
}
} // namespace halo2::native_sound_frontend_dpc_update_pause_state_detail
