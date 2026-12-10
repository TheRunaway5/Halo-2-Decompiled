#pragma once
// Boundary adapter for unit damage detach / knockback check, 1F5620
// (native_tu15_unit_damage_detach_systems.hpp).
// ABI: ECX = damage_record_ptr, [ESP+4] = unit_datum (RET 4).
// HALO2_REFERENCE_UNIT_DAMAGE_DETACH=1 restores the translated body.
// HALO2_VERIFY_UNIT_DAMAGE_DETACH=1 records the native run and replays
// the unmodified translated body against it.
#include "gameplay/units/native_tu15_unit_damage_detach_systems.hpp"
#include "gameplay/native_tu15_small_queries_common.hpp"
#include "physics/runtime/native_tu15_matrix_leaves.hpp"
#include "physics/runtime/native_tu15_world_leaves.hpp"
#include <bit>

namespace halo2::native_unit_damage_detach_detail {
using native_object_tick_detail::Trace;
using namespace native_object_tick_detail::boundary;
using native_small_queries_detail::flag;
using native_small_queries_detail::VerifySummary;
using native_small_queries_detail::run_owner;
using native_tu15_leaves::ordered_mul_ss;
using native_world_leaves_detail::ordered_add_ss;
namespace logic = halo2::native_unit_damage_detach;
using Access = logic::unit_damage_detach::Access;
using Outcome = logic::unit_damage_detach::Outcome;
using Kept = logic::unit_damage_detach::Kept;

inline bool reference_mode() { static const bool v = flag("HALO2_REFERENCE_UNIT_DAMAGE_DETACH"); return v; }
inline bool verify_mode() { static const bool v = flag("HALO2_VERIFY_UNIT_DAMAGE_DETACH"); return v; }
enum Branch : unsigned {
    flag_bit6_set,
    query_false,
    velocity_le_threshold,
    velocity_above_threshold,
    branch_count
};
static_assert(unsigned(Outcome::velocity_above_threshold) == Branch::velocity_above_threshold);
inline std::atomic<std::uint64_t> &coverage() { static std::atomic<std::uint64_t> v{0}; return v; }
inline VerifySummary &summary() { static VerifySummary v{"Unit damage detach"}; return v; }

inline constexpr std::uint32_t sites[]{
    0x1f5620u, 0x1f5626u, 0x1f562du, 0x1f563bu, 0x1f5642u, 0x1f5645u, 0x1f5648u,
    0x1f565au, 0x1f5660u, 0x1f566fu, 0x1f56a7u, 0x1f56b4u, 0x1f56c1u, 0x1f56d6u,
};
static_assert(sizeof(sites) / sizeof(sites[0]) == unsigned(Access::speed_thresh_read) + 1u);

template<class State, class Dispatch> struct Adapter : Port<State> {
    Dispatch &dispatch;
    Adapter(State &s, std::uint32_t *c, Trace<State> *t, Dispatch &d)
        : Port<State>(s, c, t, {}), dispatch(d) {}

    std::uint32_t instruction(Access a, std::uint32_t) { return sites[unsigned(a)]; }
    std::uint32_t esp_offset(std::uint32_t off) const { return this->gp[esp] + off; }

    void sub_frame_and_push_ebp() {
        this->gp[esp] = this->flags.minus(this->gp[esp], logic::stack_frame_size, 4);
        this->push(0x1f562cu, this->gp[ebp]);
    }

    std::uint32_t compute_object_header_index(std::uint32_t unit_datum) {
        auto &gp = this->gp;
        gp[eax] = unit_datum;
        gp[eax] = this->flags.logic(gp[eax] & logic::datum_index_mask, 4);
        gp[eax] = gp[eax] + gp[eax] * 2u;
        return gp[eax];
    }

    std::uint32_t set_invalid_edx() {
        this->gp[edx] = this->flags.logic(this->gp[edx] | logic::invalid_datum, 4);
        return this->gp[edx];
    }

    bool test_bit6_set(std::uint32_t flags_byte) {
        std::uint32_t cl = this->flags.right(flags_byte & 0xffu, logic::object_flag_bit6_shift, 1, false);
        set_low_byte(this->gp[ecx], cl);
        this->flags.logic(cl & 1u, 1);
        return !this->flags.zf;
    }

    void push_esi_and_mul5(std::uint32_t sec_datum) {
        auto &gp = this->gp;
        this->push(0x1f5666u, gp[esi]);
        gp[eax] = this->flags.logic(sec_datum & logic::datum_index_mask, 4);
        gp[esi] = gp[eax] + gp[eax] * 4u;
    }

    void finish_secondary_ptr(std::uint32_t sec_data) {
        auto &gp = this->gp;
        gp[esi] = this->flags.shift(gp[esi], logic::secondary_stride_shift, 4);
        gp[esi] = this->flags.plus(gp[esi], sec_data, 4);
    }

    void sync_kept(Kept &kept) { kept = {this->gp[ebp], this->gp[esi], this->gp[edi]}; }

    bool call_query_detach(std::uint32_t unit_datum, Kept &kept) {
        this->push(0x1f5677u, 0u);
        this->gp[eax] = this->gp[esp] + 0x0cu;
        this->push(0x1f567du, this->gp[eax]);
        this->push(0x1f567eu, unit_datum);
        auto child = [&](State &v) { dispatch(v, logic::query_detach_target, 0x1f567fu, false); };
        this->call(0x1f567fu, 0x1f5684u, logic::query_detach_target, child);
        sync_kept(kept);
        const std::uint32_t al = this->gp[eax] & 0xffu;
        this->flags.logic(al & al, 1);
        return !this->flags.zf;
    }

    void push_ebx_edi_and_call_velocity(Kept &kept) {
        auto &gp = this->gp;
        this->push(0x1f5688u, gp[ebx]);
        this->push(0x1f5689u, gp[edi]);
        this->push(0x1f568au, 0u);
        gp[edi] = this->flags.logic(gp[edi] ^ gp[edi], 4);
        gp[ecx] = gp[esp] + 0x14u;
        gp[eax] = kept.ebp_val;
        auto child = [&](State &v) { dispatch(v, logic::get_velocity_target, 0x1f5694u, false); };
        this->call(0x1f5694u, 0x1f5699u, logic::get_velocity_target, child);
        sync_kept(kept);
    }

    void call_adjust_velocity(Kept &kept) {
        auto &gp = this->gp;
        this->push(0x1f5699u, 1u);
        this->push(0x1f569bu, kept.edi_val);
        gp[ebx] = gp[esp] + 0x18u;
        gp[eax] = kept.ebp_val;
        auto child = [&](State &v) { dispatch(v, logic::adjust_velocity_target, 0x1f56a2u, false); };
        this->call(0x1f56a2u, 0x1f56a7u, logic::adjust_velocity_target, child);
        sync_kept(kept);
    }

    void square_x(std::uint32_t vx) {
        this->s.xmm[0] = _mm_set_ss(std::bit_cast<float>(vx));
        this->s.xmm[1] = this->s.xmm[0];
        this->s.xmm[1] = ordered_mul_ss(this->s.xmm[1], this->s.xmm[0]);
    }

    void square_y(std::uint32_t vy) {
        this->s.xmm[0] = _mm_set_ss(std::bit_cast<float>(vy));
        this->s.xmm[2] = this->s.xmm[0];
        this->s.xmm[2] = ordered_mul_ss(this->s.xmm[2], this->s.xmm[0]);
    }

    void accum_z(std::uint32_t vz) {
        this->s.xmm[0] = _mm_set_ss(std::bit_cast<float>(vz));
        this->s.xmm[1] = ordered_add_ss(this->s.xmm[1], this->s.xmm[2]);
        this->s.xmm[2] = this->s.xmm[0];
        this->s.xmm[2] = ordered_mul_ss(this->s.xmm[2], this->s.xmm[0]);
        this->s.xmm[1] = ordered_add_ss(this->s.xmm[1], this->s.xmm[2]);
    }

    bool compare_and_pop_ebx_edi(std::uint32_t thresh_bits) {
        this->flags.scalar_compare(this->s.xmm[1], _mm_set_ss(std::bit_cast<float>(thresh_bits)), false);
        this->gp[edi] = this->pop(0x1f56ddu);
        this->gp[ebx] = this->pop(0x1f56deu);
        return !this->flags.cf && !this->flags.zf;
    }

    void call_impulse_chain(Kept &kept) {
        auto &gp = this->gp;
        this->push(0x1f56e1u, kept.ebp_val);
        const std::uint32_t dl = gp[edx] & 0xffu;
        set_low_byte(gp[edx], this->flags.logic(dl ^ dl, 1));
        auto c1 = [&](State &v) { dispatch(v, logic::notify_impulse_target, 0x1f56e4u, false); };
        this->call(0x1f56e4u, 0x1f56e9u, logic::notify_impulse_target, c1);
        sync_kept(kept);

        gp[eax] = kept.ebp_val;
        auto c2 = [&](State &v) { dispatch(v, logic::release_state_target, 0x1f56ebu, false); };
        this->call(0x1f56ebu, 0x1f56f0u, logic::release_state_target, c2);
        sync_kept(kept);

        gp[eax] = kept.ebp_val;
        auto c3 = [&](State &v) { dispatch(v, logic::wake_physics_target, 0x1f56f2u, false); };
        this->call(0x1f56f2u, 0x1f56f7u, logic::wake_physics_target, c3);
        sync_kept(kept);
    }

    void call_finalize_and_epilogue(Kept &kept) {
        this->push(0x1f56f7u, kept.ebp_val);
        auto c1 = [&](State &v) { dispatch(v, logic::finalize_object_target, 0x1f56f8u, false); };
        this->call(0x1f56f8u, 0x1f56fdu, logic::finalize_object_target, c1);
        sync_kept(kept);

        auto c2 = [&](State &v) { dispatch(v, logic::finalize_entry_target, 0x1f56fdu, false); };
        this->call(0x1f56fdu, 0x1f5702u, logic::finalize_entry_target, c2);

        this->gp[esi] = this->pop(0x1f5702u);
        epilogue_no_esi();
    }

    void epilogue_no_esi() {
        auto &gp = this->gp;
        gp[ebp] = this->pop(0x1f5703u);
        gp[esp] = this->flags.plus(gp[esp], logic::stack_frame_size, 4);
        this->ret(0x1f5707u, 4u);
        this->publish(0x1f5707u);
    }

    void loaded(Access a, std::uint32_t, std::uint32_t v) {
        auto &gp = this->gp;
        using enum Access;
        switch (a) {
        case object_headers_ptr:
        case object_headers_data:
        case secondary_array_ptr:
            gp[edx] = v;
            break;
        case unit_datum_arg:
            gp[ebp] = v;
            break;
        case object_ptr_read:
        case secondary_datum_read:
        case secondary_data_ptr:
            gp[eax] = v;
            break;
        case object_flags_read:
            set_low_byte(gp[ecx], v);
            break;
        default:
            break;
        }
    }

    void stored(Access, std::uint32_t, std::uint32_t) {}

    void run() {
        Memory<Adapter> memory{*this};
        const auto outcome = logic::unit_damage_detach::run(memory, *this, this->gp[ecx]);
        this->reached(unsigned(outcome));
    }
};

template<class State, class Reference, class Dispatch>
bool bridge(State &s, Reference reference, Dispatch dispatch) {
    return run_owner(s, 0x1f5620u, 0x1f5707u, reference_mode(), verify_mode(), coverage(), summary(), reference,
        [&](State &v, std::uint32_t *c, Trace<State> *t) { return Adapter<State, Dispatch>(v, c, t, dispatch); });
}
} // namespace halo2::native_unit_damage_detach_detail
