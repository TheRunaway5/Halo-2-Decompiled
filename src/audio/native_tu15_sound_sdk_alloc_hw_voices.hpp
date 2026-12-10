#pragma once
// Boundary adapter for DirectSound MCPX hardware voice allocation, 388817
// (native_tu15_sound_sdk_alloc_hw_voices_systems.hpp).
// ABI: thiscall (ECX = apu, [ESP+4] = voice) -> HRESULT, RET 4.
#include "audio/native_tu15_sound_sdk_alloc_hw_voices_systems.hpp"
#include "gameplay/native_tu15_small_queries_common.hpp"

namespace halo2::native_sound_sdk_alloc_hw_voices_detail {
using native_object_tick_detail::Trace;
using namespace native_object_tick_detail::boundary;
using native_small_queries_detail::flag;
using native_small_queries_detail::VerifySummary;
using native_small_queries_detail::run_owner;
namespace logic = halo2::native_sound_sdk_alloc_hw_voices;
using Access = logic::sound_sdk_alloc_hw_voices::Access;
using Outcome = logic::sound_sdk_alloc_hw_voices::Outcome;

inline bool reference_mode() { static const bool v = flag("HALO2_REFERENCE_SOUND_SDK_ALLOC_HW_VOICES"); return v; }
inline bool verify_mode() { static const bool v = flag("HALO2_VERIFY_SOUND_SDK_ALLOC_HW_VOICES"); return v; }
enum Branch : unsigned { out_of_voices, allocated_3d_voices, allocated_2d_voices, branch_count };
static_assert(unsigned(Outcome::allocated_2d_voices) + 1u == Branch::branch_count);
inline std::atomic<std::uint64_t> &coverage() { static std::atomic<std::uint64_t> v{0}; return v; }
inline VerifySummary &summary() { static VerifySummary v{"Sound SDK alloc HW voices"}; return v; }

inline constexpr std::uint32_t sites[]{
    0x388826u, 0x38882eu, 0x38882eu, 0x388835u, 0x388838u, 0x38883bu, 0x388844u, 0x388849u, 0x38884fu,
    0x388853u, 0x38885bu, 0x38885fu, 0x388870u, 0x388878u, 0x38887du, 0x388882u, 0x388890u, 0x388890u,
};
static_assert(sizeof(sites) / sizeof(sites[0]) == unsigned(Access::apu_guard_dec_w) + 1u);

template<class State, class Route>
struct Adapter : Port<State> {
    Route &route;
    Adapter(State &s, std::uint32_t *c, Trace<State> *t, Route &r)
        : Port<State>(s, c, t, {}), route(r) {}

    std::uint32_t instruction(Access a, std::uint32_t) const { return sites[unsigned(a)]; }
    std::uint32_t apu_ptr() const { return this->gp[esi]; }
    void loaded(Access a, std::uint32_t, std::uint32_t v) {
        if (a == Access::arg_voice_r) this->gp[ecx] = v;
        else if (a == Access::settings_ptr_r || a == Access::pool_free_r) this->gp[eax] = v;
        else if (a == Access::free_3d_ptr_r || a == Access::free_2d_ptr_r) this->gp[edx] = v;
        else if (a == Access::req_count_r) this->gp[edi] = v;
    }
    void stored(Access, std::uint32_t, std::uint32_t) {}

    std::uint32_t prolog_frame() {
        this->push(0x388817u, this->gp[ebp]);
        this->gp[ebp] = this->gp[esp];
        this->push(0x38881au, this->gp[ecx]);
        this->push(0x38881bu, this->gp[ecx]);
        this->push(0x38881cu, this->gp[ebx]);
        this->push(0x38881du, this->gp[esi]);
        this->gp[esi] = this->gp[ecx];
        this->gp[ebx] = this->flags.logic(this->gp[ebx] ^ this->gp[ebx], 4);
        this->push(0x388822u, this->gp[edi]);
        this->gp[ecx] = this->gp[ebp] + 0xfffffff8u;
        return this->gp[ebp];
    }
    void call_raise_irql(std::uint32_t) {
        this->call_routed(route, 0x388829u, 0x38882eu, logic::kRaiseIrqlTarget);
    }
    std::uint32_t add1(std::uint32_t v) { return this->flags.plus(v, 1u, 4); }
    std::uint32_t sub1(std::uint32_t v) { return this->flags.minus(v, 1u, 4); }
    bool test_mask32(std::uint32_t v, std::uint32_t mask) {
        this->flags.logic(v & mask, 4);
        return this->flags.zf;
    }
    void set_2d_start_index() {
        this->push(0x38884cu, logic::kFirst2dVoiceIndex);
        this->gp[ebx] = this->pop(0x38884eu);
    }
    bool has_enough_voices(std::uint32_t req, std::uint32_t avail) {
        this->flags.minus(req, avail, 4);
        return this->flags.cf || this->flags.zf;
    }
    std::uint32_t sub32(std::uint32_t avail, std::uint32_t req) {
        this->gp[eax] = this->flags.minus(avail, req, 4);
        return this->gp[eax];
    }
    void zero_dl() {
        set_low_byte(this->gp[edx], this->flags.logic((this->gp[edx] & 0xffu) ^ (this->gp[edx] & 0xffu), 1));
    }
    std::uint32_t init_scan_slot() {
        this->gp[edi] = this->gp[ebx];
        return this->gp[edi];
    }
    bool req_nonzero(std::uint32_t req) {
        this->flags.minus(req & 0xffu, this->gp[edx] & 0xffu, 1);
        return !(this->flags.cf || this->flags.zf);
    }
    std::uint32_t slot_entry_addr(std::uint32_t apu, std::uint32_t slot) {
        this->gp[eax] = slot & 0xffffu;
        this->gp[eax] = apu + 0x88u + this->gp[eax] * 4u;
        return this->gp[eax];
    }
    bool equals_zero32(std::uint32_t v) {
        this->flags.minus(v, 0u, 4);
        return this->flags.zf;
    }
    std::uint32_t capture_assigned_index(std::uint32_t assigned) {
        this->gp[ebx] = assigned & 0xffu;
        return this->gp[ebx];
    }
    std::uint32_t inc_assigned_dl() {
        set_low_byte(this->gp[edx], this->flags.increment(this->gp[edx] & 0xffu, 1, false));
        return this->gp[edx] & 0xffu;
    }
    std::uint32_t inc_slot() {
        this->gp[edi] = this->flags.increment(this->gp[edi], 4, false);
        return this->gp[edi];
    }
    bool below_limit_u8(std::uint32_t assigned, std::uint32_t limit) {
        this->flags.minus(assigned & 0xffu, limit & 0xffu, 1);
        return this->flags.cf;
    }
    void set_ok_result() { this->gp[edi] = this->flags.logic(this->gp[edi] ^ this->gp[edi], 4); }
    void set_no_voices_result() { this->gp[edi] = logic::kDserrNoVoices; }
    void call_lower_irql_and_finish(std::uint32_t guard_addr) {
        this->gp[ecx] = guard_addr;
        this->call_routed(route, 0x38889au, 0x38889fu, logic::kLowerIrqlTarget);
        this->gp[eax] = this->gp[edi];
        this->gp[edi] = this->pop(0x3888a1u);
        this->gp[esi] = this->pop(0x3888a2u);
        this->gp[ebx] = this->pop(0x3888a3u);
        this->gp[esp] = this->gp[ebp];
        this->gp[ebp] = this->pop(0x3888a4u);
        this->ret(0x3888a5u, 4u);
        this->publish(0x3888a5u);
    }

    void run() {
        Memory<Adapter> memory{*this};
        const auto outcome = logic::sound_sdk_alloc_hw_voices::run(memory, *this);
        this->reached(unsigned(outcome));
    }
};

template<class State, class Reference, class Route>
bool bridge(State &s, Reference reference, Route route) {
    return run_owner(s, 0x388817u, 0x3888a5u, reference_mode(), verify_mode(), coverage(), summary(), reference,
        [&](State &v, std::uint32_t *c, Trace<State> *t) { return Adapter<State, Route>(v, c, t, route); });
}
} // namespace halo2::native_sound_sdk_alloc_hw_voices_detail
