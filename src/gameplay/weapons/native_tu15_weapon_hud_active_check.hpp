#pragma once
// Boundary adapter for object HUD/damage-section active check, 10B3D0
// (native_tu15_weapon_hud_active_check_systems.hpp).
// ABI: EDI = query pair {object_handle, section_index}; returns bool in AL.
// Calls BCDF0 (direct in source_sandbox_special, dispatched in source_weapon_hud).
// HALO2_REFERENCE_WEAPON_HUD_ACTIVE_CHECK=1 restores the translated body.
// HALO2_VERIFY_WEAPON_HUD_ACTIVE_CHECK=1 records the native run and replays
// the unmodified translated body against it.
#include "gameplay/native_tu15_small_queries_common.hpp"
#include "gameplay/weapons/native_tu15_weapon_hud_active_check_systems.hpp"
#include <cstring>

namespace halo2::native_weapon_hud_active_check_detail {
using native_object_tick_detail::Trace;
using namespace native_object_tick_detail::boundary;
using native_small_queries_detail::flag;
using native_small_queries_detail::VerifySummary;
using native_small_queries_detail::run_owner;
namespace logic = halo2::native_weapon_hud_active_check;
using Access = logic::weapon_hud_active_check::Access;
using LogicBranch = logic::weapon_hud_active_check::Branch;

inline bool reference_mode() { static const bool v = flag("HALO2_REFERENCE_WEAPON_HUD_ACTIVE_CHECK"); return v; }
inline bool verify_mode() { static const bool v = flag("HALO2_VERIFY_WEAPON_HUD_ACTIVE_CHECK"); return v; }
enum Branch : unsigned {
    invalid_handle,
    null_object,
    vitality_secondary_le0,
    vitality_primary_le0,
    vitality_both_pos,
    type_bit_skipped,
    obj_flag_vitality_hit,
    obj_flag_always_hit,
    obj_flag_miss,
    model_none,
    section_none,
    section_oob,
    entry_vitality_hit,
    entry_always_hit,
    entry_miss,
    branch_count
};
static_assert(unsigned(LogicBranch::branch_count) == Branch::branch_count);
inline std::atomic<std::uint64_t> &coverage() { static std::atomic<std::uint64_t> v{0}; return v; }
inline VerifySummary &summary() { static VerifySummary v{"Weapon HUD active check"}; return v; }

inline __m128 lane0(std::uint32_t bits) {
    float value{};
    std::memcpy(&value, &bits, sizeof(value));
    return _mm_set_ss(value);
}

inline constexpr std::uint32_t sites[]{
    0x10b3d3u, 0x10b3dbu, 0x10b3f4u, 0x10b404u,
    0x10b417u, 0x10b423u, 0x10b429u, 0x10b432u,
    0x10b436u, 0x10b43cu, 0x10b446u, 0x10b458u,
    0x10b45du, 0x10b465u, 0x10b476u, 0x10b47au,
    0x10b47fu, 0x10b487u, 0x10b49eu,
};
static_assert(sizeof(sites) / sizeof(sites[0]) == unsigned(Access::local_result_load) + 1u);

template<class State, class Steps> struct Adapter : Port<State> {
    Steps &steps;
    Adapter(State &s, std::uint32_t *c, Trace<State> *t, Steps &st)
        : Port<State>(s, c, t, {}), steps(st) {}

    std::uint32_t instruction(Access a, std::uint32_t) { return sites[unsigned(a)]; }

    void mark(LogicBranch b) { this->reached(unsigned(b)); }

    void enter_frame() {
        this->gp[esp] = this->flags.minus(this->gp[esp], logic::stack_frame_bytes, 4);
    }

    void init_bl_and_test_handle(std::uint32_t handle) {
        auto &gp = this->gp;
        this->push(0x10b3d5u, gp[ebx]);
        set_low_byte(gp[ebx], this->flags.logic(0u, 1));
        this->flags.minus(handle, logic::invalid_datum, 4);
    }

    std::uint32_t local_result_addr_before_esi() const { return this->gp[esp] + 0x7u; }
    std::uint32_t local_result_addr_after_esi() const { return this->gp[esp] + 0xbu; }
    std::uint32_t shift_seed_addr() const { return this->gp[esp] + 0xcu; }

    std::uint32_t lookup_object() {
        this->push(0x10b3e5u, logic::invalid_datum);
        auto child = [&](State &v) { steps(v, logic::object_lookup_target, 0x10b3e7u); };
        this->call(0x10b3e7u, 0x10b3ecu, logic::object_lookup_target, child);
        this->flags.logic(this->gp[eax] & this->gp[eax], 4);
        return this->gp[eax];
    }

    bool vitality_gt_zero() const { return !this->flags.cf && !this->flags.zf; }
    void set_vitality_true() { set_low_byte(this->gp[ebx], 1u); }
    void set_vitality_false() { set_low_byte(this->gp[ebx], this->flags.logic(0u, 1)); }

    void prepare_tag_lookup() {
        auto &gp = this->gp;
        gp[ecx] = this->flags.logic(gp[ecx] & 0xffffu, 4);
        gp[ecx] = this->flags.shift(gp[ecx], 4u, 4);
        this->push(0x10b422u, gp[esi]);
    }

    void set_shift_seed() { this->gp[ecx] = 1u; }

    bool test_type_bit0(std::uint32_t seed, std::uint32_t obj_type) {
        auto &gp = this->gp;
        gp[eax] = this->flags.shift(seed, obj_type & 0xffu, 4);
        this->flags.logic(gp[eax] & 1u, 1);
        return !this->flags.zf;
    }

    bool test_flags_byte(std::uint32_t flags_val, std::uint32_t mask) {
        this->flags.logic((flags_val & 0xffu) & mask, 1);
        return !this->flags.zf;
    }

    bool test_vitality_flag() {
        const std::uint32_t bl = this->gp[ebx] & 0xffu;
        this->flags.logic(bl & bl, 1);
        return !this->flags.zf;
    }

    bool section_in_bounds() const { return this->flags.sf != this->flags.of; }

    std::uint32_t compute_entry_addr(std::uint32_t section_idx, std::uint32_t entry_data) {
        auto &gp = this->gp;
        gp[eax] = this->flags.product(section_idx, logic::model_entry_stride);
        gp[eax] = this->flags.plus(gp[eax], entry_data, 4);
        return gp[eax];
    }

    void loaded(Access a, std::uint32_t, std::uint32_t v) {
        auto &gp = this->gp;
        auto &fl = this->flags;
        auto &x = this->s.xmm;
        using enum Access;
        switch (a) {
        case query_handle:
        case shift_seed_load:
        case object_hud_flags:
        case model_entry_flags:
            gp[eax] = v;
            break;
        case secondary_vitality:
            x[1] = lane0(v);
            x[0] = _mm_xor_ps(x[0], x[0]);
            fl.scalar_compare(x[1], x[0], false);
            break;
        case primary_vitality:
            x[1] = lane0(v);
            fl.scalar_compare(x[1], x[0], false);
            break;
        case object_def_datum:
            gp[ecx] = v;
            break;
        case tag_instances_ptr:
            gp[esi] = v;
            break;
        case object_def_ptr:
        case model_entry_data:
            gp[edx] = v;
            break;
        case object_type:
            set_low_byte(gp[ecx], v);
            break;
        case model_datum:
            gp[ecx] = v;
            fl.minus(v, logic::invalid_datum, 4);
            break;
        case query_section_index:
            gp[eax] = v;
            fl.minus(v, logic::invalid_datum, 4);
            if (!fl.zf) {
                gp[ecx] = fl.logic(gp[ecx] & 0xffffu, 4);
                gp[ecx] = fl.shift(gp[ecx], 4u, 4);
            }
            break;
        case model_def_ptr:
            gp[ecx] = v;
            break;
        case model_entry_count:
            fl.minus(gp[eax], v, 4);
            break;
        case local_result_load:
            set_low_byte(gp[eax], v);
            break;
        default:
            break;
        }
    }

    void stored(Access, std::uint32_t, std::uint32_t) {}

    void finish_early() {
        auto &gp = this->gp;
        set_low_byte(gp[eax], gp[ebx] & 0xffu);
        gp[ebx] = this->pop(0x10b4aau);
        gp[esp] = this->flags.plus(gp[esp], logic::stack_frame_bytes, 4);
        this->ret(0x10b4aeu, 0u);
        this->publish(0x10b4aeu);
    }

    void finish_true() {
        auto &gp = this->gp;
        gp[esi] = this->pop(0x10b496u);
        set_low_byte(gp[eax], 1u);
        gp[ebx] = this->pop(0x10b499u);
        gp[esp] = this->flags.plus(gp[esp], logic::stack_frame_bytes, 4);
        this->ret(0x10b49du, 0u);
        this->publish(0x10b49du);
    }

    void finish_from_local() {
        auto &gp = this->gp;
        gp[esi] = this->pop(0x10b4a2u);
        gp[ebx] = this->pop(0x10b4a3u);
        gp[esp] = this->flags.plus(gp[esp], logic::stack_frame_bytes, 4);
        this->ret(0x10b4a7u, 0u);
        this->publish(0x10b4a7u);
    }

    void run() {
        Memory<Adapter> memory{*this};
        logic::weapon_hud_active_check::evaluate(memory, *this, this->gp[edi]);
    }
};

template<class State, class Reference, class Steps>
bool bridge(State &s, Reference reference, Steps steps) {
    return run_owner(s, 0x10b3d0u, 0x10b4aeu, reference_mode(), verify_mode(), coverage(), summary(), reference,
        [&](State &v, std::uint32_t *c, Trace<State> *t) { return Adapter<State, Steps>(v, c, t, steps); });
}
} // namespace halo2::native_weapon_hud_active_check_detail
