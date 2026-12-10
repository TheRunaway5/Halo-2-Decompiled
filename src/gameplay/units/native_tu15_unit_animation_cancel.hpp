#pragma once
// Boundary adapter for unit animation overlay canceler, 116790
// (native_tu15_unit_animation_cancel_systems.hpp).
// ABI: EDI = unit_datum, [ESP+4] = target_anim_id (RET 4); returns bool in AL.
// HALO2_REFERENCE_UNIT_ANIMATION_CANCEL=1 restores the translated body.
// HALO2_VERIFY_UNIT_ANIMATION_CANCEL=1 records the native run and replays the
// unmodified translated body against it.
#include "gameplay/units/native_tu15_unit_animation_cancel_systems.hpp"
#include "gameplay/native_tu15_small_queries_common.hpp"
#include <bit>

namespace halo2::native_unit_animation_cancel_detail {
using native_object_tick_detail::Trace;
using namespace native_object_tick_detail::boundary;
using native_small_queries_detail::flag;
using native_small_queries_detail::VerifySummary;
using native_small_queries_detail::run_owner;
namespace logic = halo2::native_unit_animation_cancel;
using Access = logic::unit_animation_cancel::Access;
using Outcome = logic::unit_animation_cancel::Outcome;

inline bool reference_mode() { static const bool v = flag("HALO2_REFERENCE_UNIT_ANIMATION_CANCEL"); return v; }
inline bool verify_mode() { static const bool v = flag("HALO2_VERIFY_UNIT_ANIMATION_CANCEL"); return v; }
enum Branch : unsigned {
    canceled_slot0,
    canceled_slot1,
    canceled_overlay,
    query_not_active,
    query_id_mismatch,
    branch_count
};
static_assert(unsigned(Outcome::query_id_mismatch) == Branch::query_id_mismatch);
inline std::atomic<std::uint64_t> &coverage() { static std::atomic<std::uint64_t> v{0}; return v; }
inline VerifySummary &summary() { static VerifySummary v{"Unit animation cancel"}; return v; }

inline constexpr std::uint32_t sites[]{
    0x116791u, 0x116797u, 0x1167a4u, 0x1167a8u, 0x1167b2u, 0x1167b9u,
    0x1167ceu, 0x1167d4u, 0x1167dbu, 0x1167e2u, 0x1167eau, 0x1167f9u,
    0x1167ffu, 0x116805u, 0x11680cu, 0x116814u, 0x11681bu, 0x116822u,
    0x116828u, 0x11682eu, 0x116834u,
    0x116849u,
    0x11685bu, 0x116861u, 0x116868u, 0x11686fu, 0x116877u, 0x116886u,
    0x11688cu, 0x116892u, 0x116899u, 0x1168a1u, 0x1168a8u, 0x1168afu,
    0x1168b5u, 0x1168bbu, 0x1168c1u,
    0x1168e9u,
};
static_assert(sizeof(sites) / sizeof(sites[0]) == unsigned(Access::overlay_anim_id_read) + 1u);

template<class State, class Dispatch> struct Adapter : Port<State> {
    Dispatch &dispatch;
    Adapter(State &s, std::uint32_t *c, Trace<State> *t, Dispatch &d)
        : Port<State>(s, c, t, {}), dispatch(d) {}

    std::uint32_t instruction(Access a, std::uint32_t) { return sites[unsigned(a)]; }

    void push_local_ecx() { this->push(0x116790u, this->gp[ecx]); }
    void push_ebx() { this->push(0x1167afu, this->gp[ebx]); }
    void push_ebp() { this->push(0x1167b8u, this->gp[ebp]); }

    std::uint32_t slot_triple_index(std::uint32_t datum) {
        auto &gp = this->gp;
        gp[eax] = this->flags.logic(datum & 0xffffu, 4);
        gp[eax] = gp[eax] + gp[eax] * 2u;
        return gp[eax];
    }

    std::uint32_t add_anim_base(std::uint32_t rel_off, std::uint32_t unit_ptr) {
        this->gp[eax] = this->flags.plus(rel_off, unit_ptr, 4);
        return this->gp[eax];
    }

    std::uint32_t target_arg_addr() const { return this->gp[esp] + 0x10u; }
    std::uint32_t overlay_id_addr() const { return this->gp[esp] + 0x14u; }
    std::uint32_t live_target_id() const { return this->gp[ebp]; }

    bool zero_ebx_cmp_and_save_esi(std::uint32_t slot0_id, std::uint32_t target_id) {
        auto &gp = this->gp;
        gp[ebx] = this->flags.logic(0u, 4);
        this->flags.minus(slot0_id, target_id, 4);
        this->push(0x1167c1u, gp[esi]);
        return this->flags.zf != 0;
    }

    bool cmp_equal(std::uint32_t a, std::uint32_t b) {
        this->flags.minus(a, b, 4);
        return this->flags.zf != 0;
    }

    std::uint32_t zero_xmm0() {
        this->s.xmm[0] = _mm_xor_ps(this->s.xmm[0], this->s.xmm[0]);
        return std::bit_cast<std::uint32_t>(_mm_cvtss_f32(this->s.xmm[0]));
    }

    std::uint32_t set_ecx_invalid() {
        this->gp[ecx] = this->flags.logic(this->gp[ecx] | logic::invalid_handle, 4);
        return this->gp[ecx];
    }

    void push_blend_and_set_esi(std::uint32_t unit_datum, bool is_slot1) {
        this->push(is_slot1 ? 0x11687fu : 0x1167f2u, logic::cancel_blend_time_bits);
        this->gp[esi] = unit_datum;
    }

    void call_blend_reset(bool is_slot1) {
        const std::uint32_t site = is_slot1 ? 0x1168c8u : 0x11683bu;
        const std::uint32_t next = is_slot1 ? 0x1168cdu : 0x116840u;
        auto child = [&](State &v) { dispatch(v, logic::blend_reset_target, site, false); };
        this->call(site, next, logic::blend_reset_target, child);
    }

    bool call_overlay_query(std::uint32_t unit_datum) {
        auto &gp = this->gp;
        gp[edx] = gp[esp] + 0x14u;
        gp[esi] = gp[esp] + 0xcu;
        gp[eax] = unit_datum;
        auto child = [&](State &v) { dispatch(v, logic::overlay_query_target, 0x1168e0u, false); };
        this->call(0x1168e0u, 0x1168e5u, logic::overlay_query_target, child);
        this->flags.logic((gp[eax] & 0xffu) & (gp[eax] & 0xffu), 1);
        return !this->flags.zf;
    }

    void call_overlay_clear() {
        auto &gp = this->gp;
        this->push(0x1168efu, gp[ebx]);
        this->push(0x1168f0u, gp[ebx]);
        this->push(0x1168f1u, logic::overlay_clear_mode_0);
        this->push(0x1168f6u, logic::overlay_clear_mode_rest);
        this->push(0x1168fbu, logic::overlay_clear_mode_rest);
        this->push(0x116900u, logic::overlay_clear_mode_rest);
        this->push(0x116905u, gp[edi]);
        gp[eax] = this->flags.logic(0u, 4);
        auto child = [&](State &v) { dispatch(v, logic::overlay_apply_target, 0x116908u, false); };
        this->call(0x116908u, 0x11690du, logic::overlay_apply_target, child);
    }

    void return_slot0() {
        auto &gp = this->gp;
        gp[esi] = this->pop(0x116840u);
        gp[ebp] = this->pop(0x116841u);
        set_low_byte(gp[eax], 1u);
        gp[ebx] = this->pop(0x116844u);
        gp[ecx] = this->pop(0x116845u);
        this->ret(0x116846u, 4u);
        this->publish(0x116846u);
    }

    void return_slot1() {
        auto &gp = this->gp;
        gp[esi] = this->pop(0x1168cdu);
        gp[ebp] = this->pop(0x1168ceu);
        set_low_byte(gp[eax], 1u);
        gp[ebx] = this->pop(0x1168d1u);
        gp[ecx] = this->pop(0x1168d2u);
        this->ret(0x1168d3u, 4u);
        this->publish(0x1168d3u);
    }

    void return_overlay() {
        auto &gp = this->gp;
        gp[esi] = this->pop(0x11690du);
        gp[ebp] = this->pop(0x11690eu);
        set_low_byte(gp[eax], 1u);
        gp[ebx] = this->pop(0x116911u);
        gp[ecx] = this->pop(0x116912u);
        this->ret(0x116913u, 4u);
        this->publish(0x116913u);
    }

    void return_not_canceled() {
        auto &gp = this->gp;
        gp[esi] = this->pop(0x116916u);
        gp[ebp] = this->pop(0x116917u);
        set_low_byte(gp[eax], gp[ebx] & 0xffu);
        gp[ebx] = this->pop(0x11691au);
        gp[ecx] = this->pop(0x11691bu);
        this->ret(0x11691cu, 4u);
        this->publish(0x11691cu);
    }

    void loaded(Access a, std::uint32_t, std::uint32_t v) {
        auto &gp = this->gp;
        using enum Access;
        switch (a) {
        case object_array_ptr:
        case unit_object_ptr:
        case slot0_anim_id_read:
            gp[ecx] = v;
            break;
        case object_headers_ptr:
            gp[edx] = v;
            break;
        case anim_state_offset_read:
            gp[eax] = logic::widen16(v);
            break;
        case target_anim_arg:
            gp[ebp] = v;
            break;
        case s0_default_weight:
        case s1_default_weight:
            this->s.xmm[0] = _mm_set_ss(std::bit_cast<float>(v));
            break;
        default:
            break;
        }
    }

    void stored(Access, std::uint32_t, std::uint32_t) {}

    void run() {
        Memory<Adapter> memory{*this};
        const auto outcome = logic::unit_animation_cancel::cancel(memory, *this, this->gp[edi]);
        this->reached(unsigned(outcome));
    }
};

template<class State, class Reference, class Dispatch>
bool bridge(State &s, Reference reference, Dispatch dispatch) {
    return run_owner(s, 0x116790u, 0x11691cu, reference_mode(), verify_mode(), coverage(), summary(), reference,
        [&](State &v, std::uint32_t *c, Trace<State> *t) { return Adapter<State, Dispatch>(v, c, t, dispatch); });
}
} // namespace halo2::native_unit_animation_cancel_detail
