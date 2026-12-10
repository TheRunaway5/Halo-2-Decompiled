#pragma once
// Boundary adapter for unit damage feedback / knockback handler, E3E20
// (native_tu15_unit_damage_feedback_systems.hpp).
// ABI: EAX = unit_datum, [ESP+4] = enable_knockback_flag (RET 4).
// HALO2_REFERENCE_UNIT_DAMAGE_FEEDBACK=1 restores the translated body.
// HALO2_VERIFY_UNIT_DAMAGE_FEEDBACK=1 records the native run and replays
// the unmodified translated body against it.
#include "gameplay/units/native_tu15_unit_damage_feedback_systems.hpp"
#include "gameplay/native_tu15_small_queries_common.hpp"
#include "physics/runtime/native_tu15_matrix_leaves.hpp"
#include "physics/runtime/native_tu15_world_leaves.hpp"
#include <bit>

namespace halo2::native_unit_damage_feedback_detail {
using native_object_tick_detail::Trace;
using namespace native_object_tick_detail::boundary;
using native_small_queries_detail::flag;
using native_small_queries_detail::VerifySummary;
using native_small_queries_detail::run_owner;
using native_tu15_leaves::ordered_mul_ss;
using native_world_leaves_detail::ordered_add_ss;
namespace logic = halo2::native_unit_damage_feedback;
using Access = logic::unit_damage_feedback::Access;
using Outcome = logic::unit_damage_feedback::Outcome;
using Kept = logic::unit_damage_feedback::Kept;

inline bool reference_mode() { static const bool v = flag("HALO2_REFERENCE_UNIT_DAMAGE_FEEDBACK"); return v; }
inline bool verify_mode() { static const bool v = flag("HALO2_VERIFY_UNIT_DAMAGE_FEEDBACK"); return v; }
enum Branch : unsigned {
    no_knockback_no_dec,
    no_knockback_with_dec,
    bit29_cleared_and_dec,
    post_active_zero,
    vel_le_threshold,
    horiz_len_zero,
    impulse_applied,
    branch_count
};
static_assert(unsigned(Outcome::impulse_applied) == Branch::impulse_applied);
inline std::atomic<std::uint64_t> &coverage() { static std::atomic<std::uint64_t> v{0}; return v; }
inline VerifySummary &summary() { static VerifySummary v{"Unit damage feedback"}; return v; }

inline constexpr std::uint32_t sites[]{
    0xe3e20u, 0xe3e26u, 0xe3e39u, 0xe3e3du, 0xe3e43u, 0xe3e58u, 0xe3e62u, 0xe3e76u,
    0xe3e76u, 0xe3eaau, 0xe3eb1u, 0xe3eb1u, 0xe3ec8u, 0xe3ed4u, 0xe3ef7u, 0xe3efdu,
    0xe3f08u, 0xe3f28u, 0xe3f35u, 0xe3f42u, 0xe3f57u, 0xe3f60u, 0xe3f64u, 0xe3f68u,
    0xe3f6fu, 0xe3f77u, 0xe3f7bu, 0xe3f7fu, 0xe3f8au, 0xe3f97u, 0xe3fb4u, 0xe3fb9u,
    0xe3fb9u,
};
static_assert(sizeof(sites) / sizeof(sites[0]) == unsigned(Access::active_count_write) + 1u);

template<class State, class Dispatch> struct Adapter : Port<State> {
    Dispatch &dispatch;
    Adapter(State &s, std::uint32_t *c, Trace<State> *t, Dispatch &d)
        : Port<State>(s, c, t, {}), dispatch(d) {}

    std::uint32_t instruction(Access a, std::uint32_t) { return sites[unsigned(a)]; }
    std::uint32_t esp_offset(std::uint32_t off) const { return this->gp[esp] + off; }

    std::uint32_t prologue_and_index(std::uint32_t unit_datum) {
        auto &gp = this->gp;
        gp[esp] = this->flags.minus(gp[esp], logic::stack_frame_size, 4);
        this->push(0xe3e2cu, gp[ebx]);
        this->push(0xe3e2du, gp[esi]);
        gp[esi] = unit_datum;
        gp[eax] = this->flags.logic(gp[eax] & logic::datum_index_mask, 4);
        gp[eax] = gp[eax] + gp[eax] * 2u;
        this->push(0xe3e38u, gp[edi]);
        return gp[eax];
    }

    bool eval_active_and_bit29(std::uint32_t active0, std::uint32_t flags0) {
        auto &gp = this->gp;
        this->flags.minus(active0 & 0xffu, 1u, 1);
        set_low_byte(gp[ebx], this->flags.zf ? 1u : 0u);
        gp[eax] = this->flags.right(flags0, logic::flag_bit29_shift, 4, false);
        this->flags.logic(gp[eax] & 1u, 1);
        return !this->flags.zf;
    }

    bool equals_invalid(std::uint32_t unit_datum) {
        this->flags.minus(unit_datum, logic::invalid_datum, 4);
        return this->flags.zf != 0;
    }

    bool parent_slot_invalid(std::uint32_t pslot) {
        this->flags.minus(pslot & 0xffffu, 0xffffu, 2);
        return this->flags.zf != 0;
    }

    bool test_bit29_ecx(std::uint32_t flags1) {
        this->gp[ecx] = this->flags.right(flags1, logic::flag_bit29_shift, 4, false);
        this->flags.logic(this->gp[ecx] & 1u, 1);
        return !this->flags.zf;
    }

    void sync_kept(Kept &kept) { kept = {this->gp[ebx], this->gp[esi], this->gp[edi]}; }

    void call_release_flag29(Kept &kept) {
        this->push(0xe3e6du, 0u);
        this->gp[eax] = kept.esi_val;
        auto child = [&](State &v) { dispatch(v, logic::release_flag29_target, 0xe3e71u, false); };
        this->call(0xe3e71u, 0xe3e76u, logic::release_flag29_target, child);
        sync_kept(kept);
    }

    std::uint32_t mask_clear_bit29(std::uint32_t flags2) {
        return this->flags.logic(flags2 & logic::flag_bit29_clear_mask, 4);
    }

    void call_wake_and_action(Kept &kept) {
        this->push(0xe3e7du, logic::wake_decay_bits);
        auto c1 = [&](State &v) { dispatch(v, logic::wake_decay_target, 0xe3e82u, false); };
        this->call(0xe3e82u, 0xe3e87u, logic::wake_decay_target, c1);
        sync_kept(kept);

        this->push(0xe3e87u, 0u);
        this->push(0xe3e89u, 0u);
        this->push(0xe3e8bu, logic::unit_action_arg_d);
        this->push(0xe3e90u, logic::unit_action_arg_7);
        this->push(0xe3e95u, logic::unit_action_arg_7);
        this->push(0xe3e9au, logic::unit_action_arg_7);
        this->push(0xe3e9fu, kept.esi_val);
        this->gp[eax] = logic::unit_action_mode;
        auto c2 = [&](State &v) { dispatch(v, logic::unit_action_target, 0xe3ea5u, false); };
        this->call(0xe3ea5u, 0xe3eaau, logic::unit_action_target, c2);
        sync_kept(kept);
    }

    std::uint32_t mask_state_bits(std::uint32_t sbits) {
        return this->flags.logic((sbits & 0xffu) & logic::state_flag_clear_mask, 1);
    }

    void call_clear_and_notify(Kept &kept) {
        this->push(0xe3eb8u, kept.esi_val);
        const std::uint32_t dl = this->gp[edx] & 0xffu;
        set_low_byte(this->gp[edx], this->flags.logic(dl ^ dl, 1));
        auto c1 = [&](State &v) { dispatch(v, logic::clear_state_target, 0xe3ebbu, false); };
        this->call(0xe3ebbu, 0xe3ec0u, logic::clear_state_target, c1);
        sync_kept(kept);

        this->push(0xe3ec0u, 0u);
        this->push(0xe3ec2u, kept.esi_val);
        auto c2 = [&](State &v) { dispatch(v, logic::notify_damage_target, 0xe3ec3u, false); };
        this->call(0xe3ec3u, 0xe3ec8u, logic::notify_damage_target, c2);
        sync_kept(kept);
    }

    bool test_byte_nonzero(std::uint32_t b) {
        const std::uint32_t al = b & 0xffu;
        this->flags.logic(al & al, 1);
        return !this->flags.zf;
    }

    void call_query_knockback(Kept &kept) {
        auto &gp = this->gp;
        gp[edx] = gp[esp] + 0x2cu;
        this->push(0xe3ee6u, gp[edx]);
        gp[eax] = gp[esp] + 0x10u;
        this->push(0xe3eebu, gp[eax]);
        gp[ecx] = gp[esp] + 0x24u;
        gp[eax] = kept.esi_val;
        auto child = [&](State &v) { dispatch(v, logic::query_knockback_target, 0xe3ef2u, false); };
        this->call(0xe3ef2u, 0xe3ef7u, logic::query_knockback_target, child);
        sync_kept(kept);
    }

    std::uint32_t scale_knockback_and_push_slot(std::uint32_t kb_val, std::uint32_t kb_scale) {
        this->s.xmm[0] = _mm_set_ss(std::bit_cast<float>(kb_val));
        this->s.xmm[0] = ordered_mul_ss(this->s.xmm[0], _mm_set_ss(std::bit_cast<float>(kb_scale)));
        this->push(0xe3f05u, 0u);
        this->push(0xe3f07u, this->gp[ecx]);
        return std::bit_cast<std::uint32_t>(_mm_cvtss_f32(this->s.xmm[0]));
    }

    void call_damage_effect_and_velocity(Kept &kept) {
        auto &gp = this->gp;
        this->push(0xe3f0du, 0u);
        this->push(0xe3f0fu, 0u);
        this->push(0xe3f11u, 0u);
        this->push(0xe3f13u, logic::invalid_datum);
        this->push(0xe3f15u, kept.esi_val);
        auto c1 = [&](State &v) { dispatch(v, logic::apply_damage_effect_target, 0xe3f16u, false); };
        this->call(0xe3f16u, 0xe3f1bu, logic::apply_damage_effect_target, c1);
        sync_kept(kept);

        this->push(0xe3f1bu, 0u);
        gp[ecx] = gp[esp] + 0x14u;
        gp[eax] = kept.esi_val;
        auto c2 = [&](State &v) { dispatch(v, logic::query_velocity_target, 0xe3f23u, false); };
        this->call(0xe3f23u, 0xe3f28u, logic::query_velocity_target, c2);
        sync_kept(kept);
    }

    void square_z(std::uint32_t vz) {
        this->s.xmm[0] = _mm_set_ss(std::bit_cast<float>(vz));
        this->s.xmm[1] = this->s.xmm[0];
        this->s.xmm[1] = ordered_mul_ss(this->s.xmm[1], this->s.xmm[0]);
    }

    void square_x(std::uint32_t vx) {
        this->s.xmm[0] = _mm_set_ss(std::bit_cast<float>(vx));
        this->s.xmm[2] = this->s.xmm[0];
        this->s.xmm[2] = ordered_mul_ss(this->s.xmm[2], this->s.xmm[0]);
    }

    void accum_y(std::uint32_t vy) {
        this->s.xmm[0] = _mm_set_ss(std::bit_cast<float>(vy));
        this->s.xmm[1] = ordered_add_ss(this->s.xmm[1], this->s.xmm[2]);
        this->s.xmm[2] = this->s.xmm[0];
        this->s.xmm[2] = ordered_mul_ss(this->s.xmm[2], this->s.xmm[0]);
        this->s.xmm[1] = ordered_add_ss(this->s.xmm[1], this->s.xmm[2]);
    }

    bool speed_above_threshold(std::uint32_t thresh_bits) {
        this->flags.scalar_compare(this->s.xmm[1], _mm_set_ss(std::bit_cast<float>(thresh_bits)), false);
        return !this->flags.cf && !this->flags.zf;
    }

    std::uint32_t zero_xmm0() {
        this->s.xmm[0] = _mm_xor_ps(this->s.xmm[0], this->s.xmm[0]);
        return std::bit_cast<std::uint32_t>(_mm_cvtss_f32(this->s.xmm[0]));
    }

    void set_normalize_arg(std::uint32_t hdir) { this->gp[eax] = hdir; }

    void call_normalize(Kept &kept) {
        auto child = [&](State &v) { dispatch(v, logic::normalize_vector_target, 0xe3f85u, false); };
        this->call(0xe3f85u, 0xe3f8au, logic::normalize_vector_target, child);
        sync_kept(kept);
    }

    bool compare_length_nonzero(std::uint32_t zero_bits) {
        this->flags.scalar_compare(this->s.xmm[0], _mm_set_ss(std::bit_cast<float>(zero_bits)), true);
        const std::uint32_t ah = (this->flags.bits() | 2u) & 0xffu;
        this->gp[eax] = (this->gp[eax] & 0xffff00ffu) | (ah << 8u);
        this->flags.logic(ah & logic::lahf_zf_pf_mask, 1);
        return this->flags.pf != 0;
    }

    void call_horizontal_impulse(std::uint32_t, Kept &kept) {
        auto &gp = this->gp;
        this->push(0xe3f9du, 0u);
        this->push(0xe3f9fu, 0u);
        this->push(0xe3fa1u, kept.esi_val);
        gp[ecx] = gp[esp] + 0x28u;
        gp[eax] = this->flags.logic(gp[eax] ^ gp[eax], 4);
        auto child = [&](State &v) { dispatch(v, logic::apply_horizontal_impulse_target, 0xe3fa8u, false); };
        this->call(0xe3fa8u, 0xe3fadu, logic::apply_horizontal_impulse_target, child);
        sync_kept(kept);
    }

    bool pop_and_test_was_active() {
        auto &gp = this->gp;
        gp[edi] = this->pop(0xe3fadu);
        gp[esi] = this->pop(0xe3faeu);
        const std::uint32_t bl = gp[ebx] & 0xffu;
        this->flags.logic(bl & bl, 1);
        gp[ebx] = this->pop(0xe3fb1u);
        return !this->flags.zf;
    }

    std::uint32_t decrement_active_count(std::uint32_t count) {
        return this->flags.increment(count, 4, true);
    }

    void epilogue() {
        this->gp[esp] = this->flags.plus(this->gp[esp], logic::stack_frame_size, 4);
        this->ret(0xe3fc2u, 4u);
        this->publish(0xe3fc2u);
    }

    void loaded(Access a, std::uint32_t, std::uint32_t v) {
        auto &gp = this->gp;
        using enum Access;
        switch (a) {
        case object_headers_ptr:
        case recheck_flags_read:
        case copy_vel_x_read:
            gp[ecx] = v;
            break;
        case object_headers_data:
        case copy_vel_y_read:
        case impulse_scale_read:
            gp[edx] = v;
            break;
        case object_ptr_read:
            gp[edi] = v;
            break;
        case initial_active_read:
            set_low_byte(gp[ebx], v);
            break;
        case initial_flags_read:
        case copy_vel_z_read:
        case globals_ptr_read:
            gp[eax] = v;
            break;
        case arg0_flag_read:
        case post_active_read:
            set_low_byte(gp[eax], v);
            break;
        default:
            break;
        }
    }

    void stored(Access, std::uint32_t, std::uint32_t) {}

    void run() {
        Memory<Adapter> memory{*this};
        const auto outcome = logic::unit_damage_feedback::run(memory, *this, this->gp[eax]);
        this->reached(unsigned(outcome));
    }
};

template<class State, class Reference, class Dispatch>
bool bridge(State &s, Reference reference, Dispatch dispatch) {
    return run_owner(s, 0xe3e20u, 0xe3fc2u, reference_mode(), verify_mode(), coverage(), summary(), reference,
        [&](State &v, std::uint32_t *c, Trace<State> *t) { return Adapter<State, Dispatch>(v, c, t, dispatch); });
}
} // namespace halo2::native_unit_damage_feedback_detail
