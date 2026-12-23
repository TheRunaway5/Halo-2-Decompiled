#pragma once
// Boundary adapter for AI firing-position membership check, 1BEC60.
#include "campaign/ai/native_tu15_ai_object_callbacks_point_in_firing_position_set_systems.hpp"
#include "gameplay/native_tu15_small_queries_common.hpp"
#include "physics/runtime/physics_world_runtime_internal.hpp"

namespace halo2::native_ai_object_callbacks_point_in_firing_position_set_detail {
using native_object_tick_detail::Trace;
using namespace native_object_tick_detail::boundary;
using native_small_queries_detail::flag;
using native_small_queries_detail::VerifySummary;
using native_small_queries_detail::run_owner;
namespace logic = halo2::native_ai_object_callbacks_point_in_firing_position_set;
using Access = logic::ai_object_callbacks_point_in_firing_position_set::Access;
using Outcome = logic::ai_object_callbacks_point_in_firing_position_set::Outcome;

inline bool reference_mode() { static const bool v = flag("HALO2_REFERENCE_AI_OBJECT_CALLBACKS_POINT_IN_FIRING_POSITION_SET"); return v; }
inline bool verify_mode() { static const bool v = flag("HALO2_VERIFY_AI_OBJECT_CALLBACKS_POINT_IN_FIRING_POSITION_SET"); return v; }
enum Branch : unsigned { empty_set, not_found, found, branch_count };
static_assert(unsigned(Outcome::found) + 1u == Branch::branch_count);
inline std::atomic<std::uint64_t> &coverage() { static std::atomic<std::uint64_t> v{0}; return v; }
inline VerifySummary &summary() { static VerifySummary v{"AI object callbacks point in firing position set"}; return v; }

inline constexpr std::uint32_t sites[]{
    0x1bec60u, 0x1bec73u, 0x1bec76u, 0x1bec7du, 0x1bec82u, 0x1bec88u, 0x1bec8du, 0x1bec9cu, 0x1beca3u,
};
static_assert(sizeof(sites) / sizeof(sites[0]) == unsigned(Access::slot_key_r) + 1u);

template<class State>
struct Adapter : Port<State> {
    Adapter(State &s, std::uint32_t *c, Trace<State> *t) : Port<State>(s, c, t, {}) {}
    std::uint32_t instruction(Access a, std::uint32_t) const { return sites[unsigned(a)]; }
    std::uint32_t esp_off(std::uint32_t off) const { return this->gp[Register::esp] + off; }
    void loaded(Access a, std::uint32_t, std::uint32_t v) {
        switch (a) {
        case Access::arr_hdr_r: this->gp[edx] = v; break;
        case Access::arr_data_r: this->gp[ebx] = v; break;
        case Access::arg_lo_r: case Access::arg_hi_r:
            this->gp[edx] = (this->gp[edx] & ~0xffffu) | (v & 0xffffu); break;
        case Access::packed_key_r: this->gp[edi] = v; break;
        default: break;
        }
    }
    void stored(Access, std::uint32_t, std::uint32_t) {}

    std::uint32_t compute_entry_off_and_push_ebx() {
        this->gp[ecx] = this->flags.logic(this->gp[ecx] & 0xffffu, 4);
        this->gp[ecx] = this->flags.product(this->gp[ecx], logic::kFiringSetStride);
        this->push(0x1bec72u, this->gp[ebx]);
        return this->gp[ecx];
    }
    std::uint32_t add_entry_ptr(std::uint32_t off, std::uint32_t data) {
        this->gp[ecx] = this->flags.plus(off, data, 4);
        return this->gp[ecx];
    }
    void push_esi() { this->push(0x1bec87u, this->gp[esi]); }
    std::int16_t sign_extend_cnt(std::uint8_t c8) {
        const std::int16_t s16 = static_cast<std::int16_t>(static_cast<std::int8_t>(c8));
        this->gp[esi] = (this->gp[esi] & ~0xffffu) | (std::uint32_t(std::uint16_t(s16)));
        return s16;
    }
    bool init_loop_and_has_entries(std::int16_t cnt) {
        this->gp[eax] = (this->gp[eax] & ~0xffu) | this->flags.logic(0u, 1);
        this->gp[edx] = this->flags.logic(this->gp[edx] ^ this->gp[edx], 4);
        const std::uint16_t u16 = static_cast<std::uint16_t>(cnt);
        this->flags.logic(u16 & u16, 2);
        return !this->flags.zf && (this->flags.sf == this->flags.of);
    }
    void push_edi() { this->push(0x1bec9bu, this->gp[edi]); }
    std::uint32_t sign_extend_idx() {
        this->gp[ebx] = static_cast<std::uint32_t>(static_cast<std::int32_t>(static_cast<std::int16_t>(this->gp[edx] & 0xffffu)));
        return this->gp[ebx];
    }
    bool matches_key(std::uint32_t key, std::uint32_t slot) {
        this->flags.minus(key, slot, 4);
        return this->flags.zf;
    }
    bool inc_and_continue(std::int16_t cnt) {
        this->gp[edx] = this->flags.increment(this->gp[edx], 4, false);
        this->flags.minus(this->gp[edx] & 0xffffu, static_cast<std::uint16_t>(cnt), 2);
        return this->flags.sf != this->flags.of;
    }
    void finish_not_found() {
        this->gp[edi] = this->pop(0x1becafu);
        this->gp[esi] = this->pop(0x1becb0u);
        this->gp[ebx] = this->pop(0x1becb1u);
        this->ret(0x1becb2u, 8u);
        this->publish(0x1becb2u);
    }
    void finish_found() {
        this->gp[eax] = (this->gp[eax] & ~0xffu) | 1u;
        this->gp[edi] = this->pop(0x1becb7u);
        this->gp[esi] = this->pop(0x1becb8u);
        this->gp[ebx] = this->pop(0x1becb9u);
        this->ret(0x1becbau, 8u);
        this->publish(0x1becbau);
    }
    void finish_no_edi() {
        this->gp[esi] = this->pop(0x1becb8u);
        this->gp[ebx] = this->pop(0x1becb9u);
        this->ret(0x1becbau, 8u);
        this->publish(0x1becbau);
    }
    void run() {
        Memory<Adapter> memory{*this};
        this->reached(unsigned(logic::ai_object_callbacks_point_in_firing_position_set::run(memory, *this)));
    }
};

template<class State, class Reference>
bool bridge(State &s, Reference reference) {
    return run_owner(s, 0x1bec60u, 0x1becbau, reference_mode(), verify_mode(), coverage(), summary(), reference,
        [&](State &v, std::uint32_t *c, Trace<State> *t) { return Adapter<State>(v, c, t); });
}
} // namespace halo2::native_ai_object_callbacks_point_in_firing_position_set_detail
