#pragma once
// Boundary adapter for unlinking an event from an effect and tail-clearing its slot, 17DE10.
#include "rendering/effects/native_tu15_effect_particle_frame_unlink_effect_event_and_clear_systems.hpp"
#include "gameplay/native_tu15_small_queries_common.hpp"

namespace halo2::native_effect_particle_frame_unlink_effect_event_and_clear_detail {
using native_object_tick_detail::Trace;
using namespace native_object_tick_detail::boundary;
using native_small_queries_detail::flag;
using native_small_queries_detail::VerifySummary;
using native_small_queries_detail::run_owner;
namespace logic = halo2::native_effect_particle_frame_unlink_effect_event_and_clear;
using Access = logic::effect_particle_frame_unlink_effect_event_and_clear::Access;
using Outcome = logic::effect_particle_frame_unlink_effect_event_and_clear::Outcome;

inline bool reference_mode() { static const bool v = flag("HALO2_REFERENCE_EFFECT_PARTICLE_FRAME_UNLINK_EFFECT_EVENT_AND_CLEAR"); return v; }
inline bool verify_mode() { static const bool v = flag("HALO2_VERIFY_EFFECT_PARTICLE_FRAME_UNLINK_EFFECT_EVENT_AND_CLEAR"); return v; }
enum Branch : unsigned { unlinked_and_cleared, branch_count };
static_assert(unsigned(Outcome::unlinked_and_cleared) + 1u == Branch::branch_count);
inline std::atomic<std::uint64_t> &coverage() { static std::atomic<std::uint64_t> v{0}; return v; }
inline VerifySummary &summary() { static VerifySummary v{"Effect particle frame unlink_effect_event_and_clear"}; return v; }

inline constexpr std::uint32_t sites[]{
    0x17de10u, 0x17de16u, 0x17de40u, 0x17de46u,
};
static_assert(sizeof(sites) / sizeof(sites[0]) == unsigned(Access::events_data_r) + 1u);

template<class State, class Child>
struct Adapter : Port<State> {
    Child &child;
    Adapter(State &s, std::uint32_t *c, Trace<State> *t, Child &ch) : Port<State>(s, c, t, {}), child(ch) {}
    std::uint32_t instruction(Access a, std::uint32_t) const { return sites[unsigned(a)]; }
    void loaded(Access a, std::uint32_t, std::uint32_t v) {
        switch (a) {
        case Access::effects_table_r: this->gp[ecx] = v; break;
        case Access::effects_data_r: this->gp[edx] = v; break;
        case Access::events_table_r: this->gp[eax] = v; break;
        default: break;
        }
    }
    void stored(Access, std::uint32_t, std::uint32_t) {}
    std::uint32_t prepare_effect_and_event_offsets(std::uint32_t effects_data) {
        this->gp[eax] = this->gp[edi];
        this->gp[eax] = this->flags.logic(this->gp[eax] & 0xffffu, 4);
        this->gp[eax] = this->flags.product(this->gp[eax], logic::kEffectDatumStride);
        this->gp[ecx] = this->gp[esi];
        this->gp[ecx] = this->flags.logic(this->gp[ecx] & 0xffffu, 4);
        this->gp[ecx] = this->flags.product(this->gp[ecx], logic::kEventDatumStride);
        this->gp[eax] = this->flags.plus(this->gp[eax], effects_data, 4);
        this->push(0x17de33u, this->gp[ebx]);
        this->gp[edx] = this->gp[eax] + offsetof(logic::EffectDatum, event_list_tail);
        this->gp[ebx] = this->gp[eax] + offsetof(logic::EffectDatum, event_list_head);
        return this->gp[ecx];
    }
    void push_tail_ptr() { this->push(0x17de45u, this->gp[edx]); }
    void call_unlink(std::uint32_t event_offset, std::uint32_t events_data) {
        this->gp[ecx] = this->flags.plus(event_offset, events_data, 4);
        this->call_routed(child, 0x17de49u, 0x17de4eu, logic::kUnlinkTarget);
    }
    void tail_call_clear() {
        this->gp[edx] = this->gp[esi];
        this->gp[eax] = this->gp[edi];
        this->gp[ebx] = this->pop(0x17de52u);
        this->at(0x17de53u);
        this->enter(logic::kClearSlotTarget,
                    [&](State &v) { child(v, logic::kClearSlotTarget, 0x17de53u); });
        this->publish(0x17de53u);
    }
    void run() {
        Memory<Adapter> memory{*this};
        this->reached(unsigned(logic::effect_particle_frame_unlink_effect_event_and_clear::run(memory, *this)));
    }
};

template<class State, class Reference, class Child>
bool bridge(State &s, Reference reference, Child child) {
    return run_owner(s, 0x17de10u, 0x17de53u, reference_mode(), verify_mode(), coverage(), summary(), reference,
        [&](State &v, std::uint32_t *c, Trace<State> *t) { return Adapter<State, Child>(v, c, t, child); });
}
} // namespace halo2::native_effect_particle_frame_unlink_effect_event_and_clear_detail
