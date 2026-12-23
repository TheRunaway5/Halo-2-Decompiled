#pragma once
// Boundary adapter for querying an effect event position, direction, and scale, 17E160.
#include "rendering/effects/native_tu15_effect_particle_frame_query_effect_event_transform_systems.hpp"
#include "gameplay/native_tu15_small_queries_common.hpp"

namespace halo2::native_effect_particle_frame_query_effect_event_transform_detail {
using native_object_tick_detail::Trace;
using native_object_tick_detail::sx16;
inline void set_low_word(std::uint32_t &reg, std::uint32_t value) { reg = (reg & 0xffff0000u) | (value & 0xffffu); }
using namespace native_object_tick_detail::boundary;
using native_small_queries_detail::flag;
using native_small_queries_detail::VerifySummary;
using native_small_queries_detail::run_owner;
namespace logic = halo2::native_effect_particle_frame_query_effect_event_transform;
using Access = logic::effect_particle_frame_query_effect_event_transform::Access;
using Outcome = logic::effect_particle_frame_query_effect_event_transform::Outcome;

inline bool reference_mode() { static const bool v = flag("HALO2_REFERENCE_EFFECT_PARTICLE_FRAME_QUERY_EFFECT_EVENT_TRANSFORM"); return v; }
inline bool verify_mode() { static const bool v = flag("HALO2_VERIFY_EFFECT_PARTICLE_FRAME_QUERY_EFFECT_EVENT_TRANSFORM"); return v; }
enum Branch : unsigned { null_effect, no_location, static_location, node_location, branch_count };
static_assert(unsigned(Outcome::node_location) + 1u == Branch::branch_count);
inline std::atomic<std::uint64_t> &coverage() { static std::atomic<std::uint64_t> v{0}; return v; }
inline VerifySummary &summary() { static VerifySummary v{"Effect particle frame query_effect_event_transform"}; return v; }

inline constexpr std::uint32_t sites[]{
    0x17e160u, 0x17e175u, 0x17e17au,
    0x17e189u, 0x17e18cu, 0x17e19au, 0x17e19eu, 0x17e1a2u, 0x17e1afu,
    0x17e1c3u,
    0x17e1f5u, 0x17e1f7u, 0x17e1f9u, 0x17e1fcu, 0x17e1ffu, 0x17e202u,
    0x17e208u, 0x17e20au, 0x17e20du, 0x17e210u, 0x17e213u, 0x17e216u, 0x17e21au,
    0x17e21du, 0x17e222u,
};
static_assert(sizeof(sites) / sizeof(sites[0]) == unsigned(Access::out_scale_w) + 1u);

template<class State, class Child>
struct Adapter : Port<State> {
    Child &child;
    Adapter(State &s, std::uint32_t *c, Trace<State> *t, Child &ch) : Port<State>(s, c, t, {}), child(ch) {}
    std::uint32_t instruction(Access a, std::uint32_t) const { return sites[unsigned(a)]; }
    void loaded(Access a, std::uint32_t, std::uint32_t v) {
        switch (a) {
        case Access::effects_table_r:
        case Access::tag_def_ptr_r:
        case Access::pos_x_r:
        case Access::pos_y_r:
        case Access::dir_x_r:
        case Access::dir_z_r: this->gp[edx] = v; break;
        case Access::out_dir_arg_r: this->gp[ebp] = v; break;
        case Access::effects_data_r: this->gp[esi] = v; break;
        case Access::effect_tag_handle_r:
        case Access::effect_scale_r: this->gp[eax] = v; break;
        case Access::tag_instances_r:
        case Access::location_handle_r:
        case Access::pos_z_r:
        case Access::dir_y_r:
        case Access::out_scale_arg_r: this->gp[ecx] = v; break;
        case Access::location_slot_idx_r: this->gp[eax] = sx16(v); break;
        case Access::node_index_r: set_low_word(this->gp[eax], v); break;
        default: break;
        }
    }
    void stored(Access, std::uint32_t, std::uint32_t) {}
    std::uint32_t enter_and_scale_effect() {
        this->gp[eax] = this->flags.logic(this->gp[eax] & 0xffffu, 4);
        this->gp[eax] = this->flags.product(this->gp[eax], logic::kEffectDatumStride);
        this->gp[esp] = this->flags.minus(this->gp[esp], logic::kFrameSize, 4);
        this->push(0x17e174u, this->gp[ebp]);
        return this->gp[eax];
    }
    std::uint32_t out_dir_arg_addr() const { return this->gp[esp] + 0x70u; }
    void push_esi() { this->push(0x17e179u, this->gp[esi]); }
    std::uint32_t compute_effect_ptr(std::uint32_t eff_off, std::uint32_t data) {
        set_low_byte(this->gp[ecx], this->flags.logic((this->gp[ecx] & 0xffu) ^ (this->gp[ecx] & 0xffu), 1));
        this->gp[eax] = this->flags.plus(eff_off, data, 4);
        this->gp[esi] = this->gp[eax];
        return this->gp[eax];
    }
    void finish_null_effect() {
        this->gp[esi] = this->pop(0x17e238u);
        set_low_byte(this->gp[eax], this->gp[ecx] & 0xffu);
        this->gp[ebp] = this->pop(0x17e23bu);
        this->gp[esp] = this->flags.plus(this->gp[esp], logic::kFrameSize, 4);
        this->ret(0x17e23fu, 8u);
        this->publish(0x17e23fu);
    }
    std::uint32_t scale_tag_handle(std::uint32_t tag_h) {
        this->gp[eax] = this->flags.logic(tag_h & 0xffffu, 4);
        this->gp[eax] = this->flags.shift(this->gp[eax], 4u, 4);
        return this->gp[eax];
    }
    std::uint32_t sx16_slot(std::uint16_t slot_idx) const { return sx16(slot_idx); }
    std::uint32_t push_lookup_args() {
        this->push(0x17e1a6u, this->gp[edi]);
        this->push(0x17e1a7u, 3u);
        this->gp[edx] = this->gp[esp] + 0x7cu;
        this->push(0x17e1adu, this->gp[edx]);
        this->push(0x17e1aeu, this->gp[esi]);
        return this->gp[esp] + 0x84u;
    }
    std::uint32_t call_lookup_location() {
        this->call_routed(child, 0x17e1b6u, 0x17e1bbu, logic::kLookupLocationTarget);
        this->gp[edi] = this->gp[eax];
        this->flags.logic(this->gp[edi] & this->gp[edi], 4);
        return this->gp[edi];
    }
    void finish_no_location() {
        this->gp[edi] = this->pop(0x17e22du);
        this->gp[esi] = this->pop(0x17e22eu);
        set_low_byte(this->gp[eax], this->flags.logic((this->gp[eax] & 0xffu) ^ (this->gp[eax] & 0xffu), 1));
        this->gp[ebp] = this->pop(0x17e231u);
        this->gp[esp] = this->flags.plus(this->gp[esp], logic::kFrameSize, 4);
        this->ret(0x17e235u, 8u);
        this->publish(0x17e235u);
    }
    void clear_eax() { this->gp[eax] = this->flags.logic(this->gp[eax] ^ this->gp[eax], 4); }
    bool is_invalid_node(std::uint16_t node_idx) {
        this->flags.minus(node_idx, logic::kInvalidNodeIndex, 2);
        return this->flags.zf;
    }
    std::uint32_t select_static_basis(std::uint32_t loc) {
        this->gp[eax] = loc + offsetof(logic::EventLocation, basis_start);
        return this->gp[eax];
    }
    std::uint32_t call_node_and_compose(std::uint32_t loc) {
        this->gp[ecx] = this->gp[esp] + 0xcu;
        this->gp[edx] = this->gp[esi];
        this->call_routed(child, 0x17e1d3u, 0x17e1d8u, logic::kQueryNodeTransformTarget);
        this->gp[eax] = this->gp[esp] + 0x40u;
        this->push(0x17e1dcu, this->gp[eax]);
        this->gp[edx] = loc + offsetof(logic::EventLocation, basis_start);
        this->gp[ecx] = this->gp[esp] + 0x10u;
        this->call_routed(child, 0x17e1e4u, 0x17e1e9u, logic::kComposeBasisTarget);
        this->gp[eax] = this->gp[esp] + 0x40u;
        return this->gp[eax];
    }
    std::uint32_t select_basis_pos(std::uint32_t basis) {
        this->gp[ecx] = basis + offsetof(logic::BasisTransform, pos_x);
        return this->gp[ecx];
    }
    std::uint32_t out_pos_ptr() const { return this->gp[ebx]; }
    std::uint32_t advance_basis_dir(std::uint32_t basis) {
        this->gp[eax] = this->flags.plus(basis, offsetof(logic::BasisTransform, dir_x), 4);
        return this->gp[eax];
    }
    std::uint32_t out_dir_ptr() const { return this->gp[ebp]; }
    std::uint32_t out_scale_arg_addr() const { return this->gp[esp] + 0x7cu; }
    std::uint32_t effect_ptr() const { return this->gp[esi]; }
    void pop_edi_esi() {
        this->gp[edi] = this->pop(0x17e220u);
        this->gp[esi] = this->pop(0x17e221u);
    }
    void finish_found() {
        set_low_byte(this->gp[eax], 1u);
        this->gp[ebp] = this->pop(0x17e226u);
        this->gp[esp] = this->flags.plus(this->gp[esp], logic::kFrameSize, 4);
        this->ret(0x17e22au, 8u);
        this->publish(0x17e22au);
    }
    void run() {
        Memory<Adapter> memory{*this};
        this->reached(unsigned(logic::effect_particle_frame_query_effect_event_transform::run(memory, *this)));
    }
};

template<class State, class Reference, class Child>
bool bridge(State &s, Reference reference, Child child) {
    return run_owner(s, 0x17e160u, 0x17e23fu, reference_mode(), verify_mode(), coverage(), summary(), reference,
        [&](State &v, std::uint32_t *c, Trace<State> *t) { return Adapter<State, Child>(v, c, t, child); });
}
} // namespace halo2::native_effect_particle_frame_query_effect_event_transform_detail
