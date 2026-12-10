#pragma once
// Boundary adapter for DirectSound MCPX hardware voice stop, 38BFD8
// (native_tu15_sound_frontend_dpc_stop_voice_systems.hpp).
// ABI: thiscall (ECX = voice, [ESP+4] = release_flag) -> void, RET 4.
#include "audio/native_tu15_sound_frontend_dpc_stop_voice_systems.hpp"
#include "gameplay/native_tu15_small_queries_common.hpp"

namespace halo2::native_sound_frontend_dpc_stop_voice_detail {
using native_object_tick_detail::Trace;
using namespace native_object_tick_detail::boundary;
using native_small_queries_detail::flag;
using native_small_queries_detail::VerifySummary;
using native_small_queries_detail::run_owner;
namespace logic = halo2::native_sound_frontend_dpc_stop_voice;
using Access = logic::sound_frontend_dpc_stop_voice::Access;
using Outcome = logic::sound_frontend_dpc_stop_voice::Outcome;

inline bool reference_mode() { static const bool v = flag("HALO2_REFERENCE_SOUND_FRONTEND_DPC_STOP_VOICE"); return v; }
inline bool verify_mode() { static const bool v = flag("HALO2_VERIFY_SOUND_FRONTEND_DPC_STOP_VOICE"); return v; }
enum Branch : unsigned { stopped_active, inactive_notified, inactive_skipped, branch_count };
static_assert(unsigned(Outcome::inactive_skipped) + 1u == Branch::branch_count);
inline std::atomic<std::uint64_t> &coverage() { static std::atomic<std::uint64_t> v{0}; return v; }
inline VerifySummary &summary() { static VerifySummary v{"Sound frontend DPC stop voice"}; return v; }

inline constexpr std::uint32_t sites[]{
    0x38bfe5u, 0x38bfeeu, 0x38bff6u, 0x38c00au, 0x38c00du, 0x38c00du, 0x38c01fu, 0x38c01fu,
    0x38c025u, 0x38c034u, 0x38c03bu, 0x38c053u, 0x38c056u, 0x38c05cu, 0x38c067u, 0x38c06du,
    0x38c070u, 0x38c076u, 0x38c081u, 0x38c084u, 0x38c084u, 0x38c08fu, 0x38c095u, 0x38c09au,
    0x38c0a2u, 0x38c0a5u, 0x38c0a8u, 0x38c0b2u, 0x38c0b9u, 0x38c0bfu, 0x38c0cbu, 0x38c0cfu,
    0x38c0dau, 0x38c0f0u, 0x38c0f7u, 0x38c0fcu, 0x38c0ffu,
};
static_assert(sizeof(sites) / sizeof(sites[0]) == unsigned(Access::arg_release2_r) + 1u);

inline void set_low16(std::uint32_t &reg, std::uint32_t v) { reg = (reg & 0xffff0000u) | (v & 0xffffu); }

template<class State, class Route>
struct Adapter : Port<State> {
    Route &route;
    Adapter(State &s, std::uint32_t *c, Trace<State> *t, Route &r)
        : Port<State>(s, c, t, {}), route(r) {}

    std::uint32_t instruction(Access a, std::uint32_t) const { return sites[unsigned(a)]; }
    std::uint32_t voice_ptr() const { return this->gp[esi]; }
    std::uint32_t status_addr() const { return this->gp[edi]; }
    void loaded(Access a, std::uint32_t, std::uint32_t v) {
        switch (a) {
            case Access::status_pause_r:
            case Access::apu_inc_ptr_r:
            case Access::voice_count_r:
            case Access::apu_dec_ptr_r:
            case Access::vtable_stop_cb_r:
            case Access::settings_ptr_r:
            case Access::submix_ptr_r:
            case Access::submix_settings_r:
            case Access::submix_head_r:
            case Access::submix_node_next_r:
            case Access::vtable_inact_r:
                this->gp[eax] = v;
                break;
            case Access::status_active_r:
                set_low_byte(this->gp[eax], v);
                break;
            case Access::hw_idx1_r:
            case Access::hw_cfg_r:
            case Access::hw_idx2_r:
            case Access::voice_count_loop_r:
            case Access::submix_voice_r:
                this->gp[ecx] = v;
                break;
            case Access::fifo_status_r:
                this->gp[edx] = v;
                break;
            case Access::submix_node_status_r:
                set_low_byte(this->gp[edx], v);
                break;
            default:
                break;
        }
    }
    void stored(Access, std::uint32_t, std::uint32_t) {}

    std::uint32_t prolog_frame() {
        this->push(0x38bfd8u, this->gp[ebp]);
        this->gp[ebp] = this->gp[esp];
        this->push(0x38bfdbu, this->gp[ecx]);
        this->push(0x38bfdcu, this->gp[ecx]);
        this->push(0x38bfddu, this->gp[ebx]);
        this->push(0x38bfdeu, this->gp[esi]);
        this->push(0x38bfdfu, this->gp[edi]);
        this->gp[esi] = this->gp[ecx];
        this->gp[edi] = this->gp[esi] + 0x12u;
        return this->gp[ebp];
    }
    void prepare_clear_pause(std::uint32_t status0) {
        this->gp[eax] = this->flags.logic(status0 & 0xffffffbfu, 4);
        this->gp[ebx] = this->flags.logic(this->gp[ebx] ^ this->gp[ebx], 4);
        this->push(0x38bfedu, this->gp[eax]);
    }
    void call_update_pause() {
        this->call_routed(route, 0x38bff1u, 0x38bff6u, logic::kUpdatePauseTarget);
    }
    bool is_voice_active(std::uint32_t) {
        set_low_byte(this->gp[eax], this->flags.logic((this->gp[eax] & 0xffu) & 3u, 1));
        this->flags.minus(this->gp[eax] & 0xffu, 3u, 1);
        return this->flags.zf;
    }
    void call_raise_irql(std::uint32_t guard_addr) {
        this->gp[ecx] = guard_addr;
        this->call_routed(route, 0x38c005u, 0x38c00au, logic::kRaiseIrqlTarget);
    }
    std::uint32_t add1(std::uint32_t v) { return this->flags.plus(v, 1u, 4); }
    std::uint32_t sub1(std::uint32_t v) { return this->flags.minus(v, 1u, 4); }
    void call_clear_status_bits(std::uint32_t status_addr) {
        set_low16(this->gp[edx], 0x3111u);
        this->gp[ecx] = status_addr;
        this->call_routed(route, 0x38c01au, 0x38c01fu, logic::kClearStatusBitsTarget);
    }
    std::uint32_t mask_cfg_hi(std::uint32_t v) { return this->flags.logic((v & 0xffffu) & 0xfd7fu, 2); }
    bool below3_u8(std::uint32_t v) {
        this->flags.minus(v & 0xffu, 3u, 1);
        return this->flags.cf;
    }
    void call_set_stopped_bit() {
        set_low16(this->gp[edx], 0x8000u);
        this->call_routed(route, 0x38c02fu, 0x38c034u, logic::kSetStatusBitsTarget);
    }
    std::uint32_t triple_count(std::uint32_t count) {
        this->gp[ecx] = count + count * 2u;
        return this->gp[ecx];
    }
    bool fifo_below(std::uint32_t fifo, std::uint32_t needed) {
        this->gp[edx] = this->flags.right(fifo, 2u, 4, false);
        this->flags.minus(this->gp[edx], needed, 4);
        return this->flags.cf;
    }
    bool has_hw_voices(std::uint32_t count) {
        this->gp[edx] = this->flags.logic(this->gp[edx] ^ this->gp[edx], 4);
        this->flags.minus(count, this->gp[ebx], 4);
        return !(this->flags.cf || this->flags.zf);
    }
    std::uint32_t init_hw_ptr(std::uint32_t voice) {
        this->gp[eax] = voice + 0xcu;
        return this->gp[eax];
    }
    bool idx_is_zero(std::uint32_t idx) {
        this->flags.minus(idx, this->gp[ebx], 4);
        return this->flags.zf;
    }
    std::uint32_t or_secondary_voice(std::uint32_t cfg) {
        this->gp[ecx] = this->flags.logic(cfg | 0x400000u, 4);
        return this->gp[ecx];
    }
    bool step_hw_loop(std::uint32_t &idx, std::uint32_t &ptr, std::uint32_t limit) {
        this->gp[edx] = this->flags.increment(this->gp[edx], 4, false);
        this->gp[eax] = this->flags.increment(this->gp[eax], 4, false);
        this->gp[eax] = this->flags.increment(this->gp[eax], 4, false);
        idx = this->gp[edx];
        ptr = this->gp[eax];
        this->flags.minus(this->gp[edx], limit, 4);
        return this->flags.cf;
    }
    void push_timer_addr(std::uint32_t timer_addr) {
        this->gp[eax] = timer_addr;
        this->push(0x38c08eu, timer_addr);
    }
    void call_cancel_timer(std::uint32_t target) {
        this->call_routed(route, 0x38c08fu, 0x38c095u, target);
    }
    bool equals_ebx(std::uint32_t v) {
        this->flags.minus(v, this->gp[ebx], 4);
        return this->flags.zf;
    }
    void push_four_zeros_and_this(std::uint32_t voice) {
        this->push(0x38c09cu, this->gp[ebx]);
        this->push(0x38c09du, this->gp[ebx]);
        this->push(0x38c09eu, this->gp[ebx]);
        this->push(0x38c09fu, this->gp[ebx]);
        this->gp[ecx] = voice;
    }
    void call_stop_cb(std::uint32_t target) {
        this->call_routed(route, 0x38c0a2u, 0x38c0a5u, target);
    }
    bool test_mask32(std::uint32_t v, std::uint32_t mask) {
        this->flags.logic(v & mask, 4);
        return this->flags.zf;
    }
    std::uint32_t set_submix_head(std::uint32_t sub_voice) {
        this->gp[edi] = sub_voice + 0x44u;
        return this->gp[edi];
    }
    bool equals32(std::uint32_t a, std::uint32_t b) {
        this->flags.minus(a, b, 4);
        return this->flags.zf;
    }
    bool node_is_active(std::uint32_t) {
        set_low_byte(this->gp[edx], this->flags.logic((this->gp[edx] & 0xffu) & 3u, 1));
        this->flags.minus(this->gp[edx] & 0xffu, 3u, 1);
        return this->flags.zf;
    }
    void call_submix_stop() {
        this->push(0x38c0e0u, this->gp[ebx]);
        this->call_routed(route, 0x38c0e1u, 0x38c0e6u, logic::kSubmixStopTarget);
    }
    void call_lower_irql(std::uint32_t guard_addr) {
        this->gp[ecx] = guard_addr;
        this->call_routed(route, 0x38c0e9u, 0x38c0eeu, logic::kLowerIrqlTarget);
    }
    bool test_mask16(std::uint32_t v, std::uint32_t mask) {
        this->flags.logic((v & 0xffffu) & (mask & 0xffffu), 2);
        return this->flags.zf;
    }
    void push_zero_and_this(std::uint32_t voice) {
        this->push(0x38c0f9u, this->gp[ebx]);
        this->gp[ecx] = voice;
    }
    void call_inactive_cb(std::uint32_t target) {
        this->call_routed(route, 0x38c0fcu, 0x38c0ffu, target);
    }
    void call_release_resources(std::uint32_t voice) {
        this->gp[ecx] = voice;
        this->call_routed(route, 0x38c106u, 0x38c10bu, logic::kReleaseVoiceResourcesTarget);
    }
    void finish() {
        this->gp[edi] = this->pop(0x38c10bu);
        this->gp[esi] = this->pop(0x38c10cu);
        this->gp[ebx] = this->pop(0x38c10du);
        this->gp[esp] = this->gp[ebp];
        this->gp[ebp] = this->pop(0x38c10eu);
        this->ret(0x38c10fu, 4u);
        this->publish(0x38c10fu);
    }

    void run() {
        Memory<Adapter> memory{*this};
        const auto outcome = logic::sound_frontend_dpc_stop_voice::run(memory, *this);
        this->reached(unsigned(outcome));
    }
};

template<class State, class Reference, class Route>
bool bridge(State &s, Reference reference, Route route) {
    return run_owner(s, 0x38bfd8u, 0x38c10fu, reference_mode(), verify_mode(), coverage(), summary(), reference,
        [&](State &v, std::uint32_t *c, Trace<State> *t) { return Adapter<State, Route>(v, c, t, route); });
}
} // namespace halo2::native_sound_frontend_dpc_stop_voice_detail
