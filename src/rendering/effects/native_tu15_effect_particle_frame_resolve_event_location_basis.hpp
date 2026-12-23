#pragma once
// Boundary adapter for resolving an effect event location basis transform, 17BA50.
#include "rendering/effects/native_tu15_effect_particle_frame_resolve_event_location_basis_systems.hpp"
#include "gameplay/units/native_tu15_observed_effect_owner.hpp"
#include "gameplay/objects/native_tu15_indexed_gate_transfer.hpp"
#include "physics/runtime/native_tu15_frame_effect_transfer.hpp"
#include <bit>

namespace halo2::native_effect_particle_frame_resolve_event_location_basis_detail {
using native_object_tick_detail::Trace;
using native_object_tick_detail::sx16;
inline void set_low_word(std::uint32_t &reg, std::uint32_t value) { reg = (reg & 0xffff0000u) | (value & 0xffffu); }
using namespace native_object_tick_detail::boundary;
using native_small_queries_detail::flag;
using native_small_queries_detail::VerifySummary;
using native_observed_effect::EffectPort;
namespace logic = halo2::native_effect_particle_frame_resolve_event_location_basis;
using Access = logic::effect_particle_frame_resolve_event_location_basis::Access;
using Outcome = logic::effect_particle_frame_resolve_event_location_basis::Outcome;

inline bool reference_mode() { static const bool v = flag("HALO2_REFERENCE_EFFECT_PARTICLE_FRAME_RESOLVE_EVENT_LOCATION_BASIS"); return v; }
inline bool verify_mode() { static const bool v = flag("HALO2_VERIFY_EFFECT_PARTICLE_FRAME_RESOLVE_EVENT_LOCATION_BASIS"); return v; }
enum Branch : unsigned { no_node_index, no_object_handle, computed_no_adjust, computed_detached_object, computed_adjusted, branch_count };
static_assert(unsigned(Outcome::computed_adjusted) + 1u == Branch::branch_count);
inline std::atomic<std::uint64_t> &coverage() { static std::atomic<std::uint64_t> v{0}; return v; }
inline VerifySummary &summary() { static VerifySummary v{"Effect particle frame resolve_event_location_basis"}; return v; }

inline constexpr std::uint32_t sites[]{
    0x17ba52u, 0x17ba63u, 0x17ba6eu, 0x17ba8au, 0x17ba97u,
    0x17ba9fu, 0x17baa5u, 0x17baa8u, 0x17baaeu, 0x17babau, 0x17babeu, 0x17bac6u,
    0x17bacbu, 0x17bad0u, 0x17bad7u, 0x17baddu, 0x17bae2u, 0x17baeeu,
};
static_assert(sizeof(sites) / sizeof(sites[0]) == unsigned(Access::delta_z_w) + 1u);

template<class State, class Child, bool DeathCycle = false, bool CombatAction = false>
struct Adapter : EffectPort<State> {
    Child &child;
    Adapter(State &s, std::uint32_t *c, Trace<State> *t, Child &ch) : EffectPort<State>(s, c, t, {}), child(ch) {}
    std::uint32_t instruction(Access a, std::uint32_t) const { return sites[unsigned(a)]; }
    void loaded(Access a, std::uint32_t, std::uint32_t v) {
        switch (a) {
        case Access::node_index_r: set_low_word(this->gp[eax], v); break;
        case Access::flag_arg_r: set_low_byte(this->gp[eax], v); break;
        case Access::effect_adjust_word_r: this->gp[edx] = sx16(v); break;
        case Access::effect_object_handle_again_r:
        case Access::object_ptr_r: this->gp[eax] = v; break;
        case Access::objects_table_r:
        case Access::origin_vec_ptr_r: this->gp[ecx] = v; break;
        case Access::objects_data_r: this->gp[edx] = v; break;
        default: break;
        }
    }
    void stored(Access, std::uint32_t, std::uint32_t) {}
    void clear_eax() { this->gp[eax] = this->flags.logic(this->gp[eax] ^ this->gp[eax], 4); }
    std::uint32_t location_ptr() const { return this->gp[ebx]; }
    std::uint32_t effect_ptr() const { return this->gp[esi]; }
    std::uint32_t current_esp() const { return this->gp[esp]; }
    std::uint32_t obj_pos_ptr() const { return this->gp[eax]; }
    void alloc_frame() { this->gp[esp] = this->flags.minus(this->gp[esp], logic::kFrameSize, 4); }
    bool is_invalid_node(std::uint16_t node_idx) {
        this->flags.minus(node_idx, logic::kInvalidNodeIndex, 2);
        return this->flags.zf;
    }
    bool is_invalid_handle(std::uint32_t h) {
        this->flags.minus(h, logic::kInvalidHandle, 4);
        return this->flags.zf;
    }
    void push_node_index() { this->push(0x17ba6du, this->gp[eax]); }
    std::uint32_t flag_arg_addr() const { return this->gp[esp] + 0x48u; }
    void call_query_and_compose() {
        this->gp[ecx] = this->gp[esp] + 0x10u;
        this->gp[edx] = this->gp[esi];
        this->call_routed(child, 0x17ba78u, 0x17ba7du, logic::kQueryNodeBasisTarget);
        compose();
    }
    void compose() {
        if constexpr (DeathCycle || CombatAction) {
            if (native_frame_effect_transfer::compose_basis(*this, this->gp[esp] + 12u,
                    this->gp[ebx] + offsetof(logic::EventLocation, basis_start), this->gp[edi])) return;
        }
        this->push(0x17ba7du, this->gp[edi]);
        this->gp[edx] = this->gp[ebx] + offsetof(logic::EventLocation, basis_start);
        this->gp[ecx] = this->gp[esp] + 0x10u;
        this->call_routed(child, 0x17ba85u, 0x17ba8au, logic::kComposeBasisTarget);
    }
    bool call_needs_adjust(std::uint32_t location) {
        if constexpr (DeathCycle || CombatAction) {
            const auto direct = native_indexed_gate_transfer::attempt<0x17ba8eu>(*this, sx16(location));
            if (direct.admitted) {
                this->test8(this->gp[eax]);
                return direct.matched;
            }
        }
        this->call_routed(child, 0x17ba8eu, 0x17ba93u, logic::kNeedsOriginAdjustTarget);
        const std::uint32_t al = this->gp[eax] & 0xffu;
        this->flags.logic(al & al, 1);
        return !this->flags.zf;
    }
    void sse_load_origin(std::uint32_t bits) {
        this->s.xmm[0] = _mm_set_ss(std::bit_cast<float>(bits));
    }
    std::uint32_t compute_object_entry_offset(std::uint32_t h) {
        this->gp[eax] = this->flags.logic(h & 0xffffu, 4);
        this->gp[eax] = this->gp[eax] + this->gp[eax] * 2u;
        return this->gp[eax] * 4u;
    }
    std::uint32_t sse_sub_obj_x_and_advance(std::uint32_t px) {
        this->s.xmm[0] = _mm_sub_ss(this->s.xmm[0], _mm_set_ss(std::bit_cast<float>(px)));
        this->gp[eax] = this->flags.plus(this->gp[eax], offsetof(logic::ObjectDatum, pos_x), 4);
        return std::bit_cast<std::uint32_t>(_mm_cvtss_f32(this->s.xmm[0]));
    }
    std::uint32_t sse_sub_obj_y_and_push_one(std::uint32_t py) {
        this->s.xmm[0] = _mm_sub_ss(this->s.xmm[0], _mm_set_ss(std::bit_cast<float>(py)));
        this->push(0x17bad5u, 1u);
        return std::bit_cast<std::uint32_t>(_mm_cvtss_f32(this->s.xmm[0]));
    }
    std::uint32_t sse_sub_obj_z_and_push_args(std::uint32_t pz) {
        this->s.xmm[0] = _mm_sub_ss(this->s.xmm[0], _mm_set_ss(std::bit_cast<float>(pz)));
        this->push(0x17bae7u, this->gp[edi]);
        this->push(0x17bae8u, this->gp[edi]);
        this->gp[eax] = this->gp[esp] + 0xcu;
        this->push(0x17baedu, this->gp[eax]);
        return std::bit_cast<std::uint32_t>(_mm_cvtss_f32(this->s.xmm[0]));
    }
    void call_translate_basis() {
        this->call_routed(child, 0x17baf4u, 0x17baf9u, logic::kTranslateBasisTarget);
    }
    void finish_computed() {
        this->gp[eax] = this->gp[edi];
        this->gp[esp] = this->flags.plus(this->gp[esp], logic::kFrameSize, 4);
        this->ret(0x17bafeu, 4u);
        this->publish(0x17bafeu);
    }
    void finish_fallback() {
        this->gp[eax] = this->gp[ebx] + offsetof(logic::EventLocation, basis_start);
        this->gp[esp] = this->flags.plus(this->gp[esp], logic::kFrameSize, 4);
        this->ret(0x17bb07u, 4u);
        this->publish(0x17bb07u);
    }
    void run() {
        Memory<Adapter> memory{*this};
        this->reached(unsigned(logic::effect_particle_frame_resolve_event_location_basis::run(memory, *this)));
    }
};

template<bool DeathCycle = false, bool CombatAction = false, class State, class Reference, class Child>
bool bridge(State &s, Reference reference, Child child, bool resumable = false) {
    return native_observed_effect::run(s, resumable, 0x17ba50u, 0x17bb07u, reference_mode(), verify_mode(), coverage(), summary(), reference,
        [&](State &v, std::uint32_t *c, Trace<State> *t) { return Adapter<State, Child, DeathCycle, CombatAction>(v, c, t, child); });
}
} // namespace halo2::native_effect_particle_frame_resolve_event_location_basis_detail
