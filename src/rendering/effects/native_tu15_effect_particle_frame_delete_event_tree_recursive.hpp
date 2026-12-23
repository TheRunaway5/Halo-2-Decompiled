#pragma once
// Boundary adapter for recursively deleting an effect event and its child events, 177020.
#include "rendering/effects/native_tu15_effect_particle_frame_delete_event_tree_recursive_systems.hpp"
#include "gameplay/native_tu15_small_queries_common.hpp"

namespace halo2::native_effect_particle_frame_delete_event_tree_recursive_detail {
using native_object_tick_detail::Trace;
using native_object_tick_detail::sx16;
using namespace native_object_tick_detail::boundary;
using native_small_queries_detail::flag;
using native_small_queries_detail::VerifySummary;
using native_small_queries_detail::run_owner;
namespace logic = halo2::native_effect_particle_frame_delete_event_tree_recursive;
using Access = logic::effect_particle_frame_delete_event_tree_recursive::Access;
using Outcome = logic::effect_particle_frame_delete_event_tree_recursive::Outcome;

inline bool reference_mode() { static const bool v = flag("HALO2_REFERENCE_EFFECT_PARTICLE_FRAME_DELETE_EVENT_TREE_RECURSIVE"); return v; }
inline bool verify_mode() { static const bool v = flag("HALO2_VERIFY_EFFECT_PARTICLE_FRAME_DELETE_EVENT_TREE_RECURSIVE"); return v; }
enum Branch : unsigned { leaf_no_owner, leaf_non_effect_tag, leaf_cleared_slot, recursive_deleted, branch_count };
static_assert(unsigned(Outcome::recursive_deleted) + 1u == Branch::branch_count);
inline std::atomic<std::uint64_t> &coverage() { static std::atomic<std::uint64_t> v{0}; return v; }
inline VerifySummary &summary() { static VerifySummary v{"Effect particle frame delete_event_tree_recursive"}; return v; }

inline constexpr std::uint32_t sites[]{
    0x177020u, 0x177025u, 0x17702au, 0x177044u,
    0x177050u, 0x177056u, 0x177069u, 0x17707fu,
    0x177083u, 0x17708bu, 0x17708fu, 0x177098u,
    0x1770a8u,
};
static_assert(sizeof(sites) / sizeof(sites[0]) == unsigned(Access::free_events_table_r) + 1u);

template<class State, class Child>
struct Adapter : Port<State> {
    Child &child;
    Adapter(State &s, std::uint32_t *c, Trace<State> *t, Child &ch) : Port<State>(s, c, t, {}), child(ch) {}
    std::uint32_t instruction(Access a, std::uint32_t) const { return sites[unsigned(a)]; }
    void loaded(Access a, std::uint32_t, std::uint32_t v) {
        switch (a) {
        case Access::events_table_r:
        case Access::owner_effect_r: this->gp[eax] = v; break;
        case Access::events_data_r: this->gp[ecx] = v; break;
        case Access::handle_arg_r:
        case Access::loop_events_data_r:
        case Access::child_next_r:
        case Access::handle_arg_reload_r: this->gp[ebp] = v; break;
        case Access::first_child_r: this->gp[esi] = v; break;
        case Access::loop_events_table_r:
        case Access::tag_instances_r:
        case Access::free_events_table_r: this->gp[edx] = v; break;
        case Access::tag_index_r: this->gp[ecx] = sx16(v); break;
        default: break;
        }
    }
    void stored(Access, std::uint32_t, std::uint32_t) {}
    void push_ebx_ebp() {
        this->push(0x177028u, this->gp[ebx]);
        this->push(0x177029u, this->gp[ebp]);
    }
    std::uint32_t handle_arg_addr_pre_esi() const { return this->gp[esp] + 0xcu; }
    std::uint32_t handle_arg_addr_full() const { return this->gp[esp] + 0x14u; }
    std::uint32_t event_ptr() const { return this->gp[edi]; }
    void push_esi_edi_and_clear_particles(std::uint32_t handle, std::uint32_t data) {
        this->push(0x17702eu, this->gp[esi]);
        this->push(0x17702fu, this->gp[edi]);
        this->gp[edi] = handle;
        this->gp[edi] = this->flags.logic(this->gp[edi] & 0xffffu, 4);
        this->gp[edi] = this->flags.product(this->gp[edi], logic::kEventDatumStride);
        this->gp[edi] = this->flags.plus(this->gp[edi], data, 4);
        this->gp[ebx] = this->gp[edi];
        this->call_routed(child, 0x17703fu, 0x177044u, logic::kClearParticlesTarget);
    }
    bool begin_children_check(std::uint32_t child_h, std::uint32_t ev) {
        this->flags.minus(child_h, logic::kInvalidHandle, 4);
        this->gp[ebx] = ev + offsetof(logic::EventDatum, child_head_handle);
        return !this->flags.zf;
    }
    std::uint32_t compute_child_ptr(std::uint32_t child_h, std::uint32_t ldata) {
        this->gp[ecx] = child_h;
        this->gp[ecx] = this->flags.logic(this->gp[ecx] & 0xffffu, 4);
        this->gp[ecx] = this->flags.product(this->gp[ecx], logic::kEventDatumStride);
        this->gp[eax] = this->gp[edi] + offsetof(logic::EventDatum, child_tail_handle);
        this->gp[ecx] = this->flags.plus(this->gp[ecx], ldata, 4);
        return this->gp[ecx];
    }
    void unlink_and_delete_child() {
        this->push(0x17706cu, this->gp[eax]);
        this->call_routed(child, 0x17706du, 0x177072u, logic::kUnlinkEventTarget);
        this->push(0x177072u, this->gp[esi]);
        this->call_routed(child, 0x177073u, 0x177078u, logic::kDeleteEventSelfTarget);
    }
    bool continue_children(std::uint32_t &child_h) {
        this->flags.minus(this->gp[ebp], logic::kInvalidHandle, 4);
        this->gp[esi] = this->gp[ebp];
        child_h = this->gp[esi];
        return !this->flags.zf;
    }
    bool has_owner_effect(std::uint32_t owner_h) {
        this->flags.minus(owner_h, logic::kInvalidHandle, 4);
        return !this->flags.zf;
    }
    std::uint32_t scale_tag_index(std::uint16_t) {
        this->gp[ecx] = this->flags.shift(this->gp[ecx], 4u, 4);
        return this->gp[ecx];
    }
    bool is_effect_tag(std::uint32_t group) {
        this->flags.minus(group, logic::kEffectTagGroup, 4);
        return this->flags.zf;
    }
    void call_clear_effect_slot() {
        this->gp[edx] = this->gp[ebp];
        this->call_routed(child, 0x1770a3u, 0x1770a8u, logic::kClearEffectSlotTarget);
    }
    void call_free_and_finish() {
        this->gp[eax] = this->gp[ebp];
        this->call_routed(child, 0x1770b0u, 0x1770b5u, logic::kFreeEventDatumTarget);
        this->gp[edi] = this->pop(0x1770b5u);
        this->gp[esi] = this->pop(0x1770b6u);
        this->gp[ebp] = this->pop(0x1770b7u);
        this->gp[ebx] = this->pop(0x1770b8u);
        this->ret(0x1770b9u, 4u);
        this->publish(0x1770b9u);
    }
    void run() {
        Memory<Adapter> memory{*this};
        this->reached(unsigned(logic::effect_particle_frame_delete_event_tree_recursive::run(memory, *this)));
    }
};

template<class State, class Reference, class Child>
bool bridge(State &s, Reference reference, Child child) {
    return run_owner(s, 0x177020u, 0x1770b9u, reference_mode(), verify_mode(), coverage(), summary(), reference,
        [&](State &v, std::uint32_t *c, Trace<State> *t) { return Adapter<State, Child>(v, c, t, child); });
}
} // namespace halo2::native_effect_particle_frame_delete_event_tree_recursive_detail
