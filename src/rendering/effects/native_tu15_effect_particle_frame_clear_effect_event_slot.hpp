#pragma once
// Boundary adapter for clearing a matching event slot on an effect datum, 17BA10.
#include "rendering/effects/native_tu15_effect_particle_frame_clear_effect_event_slot_systems.hpp"
#include "gameplay/native_tu15_small_queries_common.hpp"

namespace halo2::native_effect_particle_frame_clear_effect_event_slot_detail {
using native_object_tick_detail::Trace;
using namespace native_object_tick_detail::boundary;
using native_small_queries_detail::flag;
using native_small_queries_detail::VerifySummary;
using native_small_queries_detail::run_owner;
namespace logic = halo2::native_effect_particle_frame_clear_effect_event_slot;
using Access = logic::effect_particle_frame_clear_effect_event_slot::Access;
using Outcome = logic::effect_particle_frame_clear_effect_event_slot::Outcome;

inline bool reference_mode() { static const bool v = flag("HALO2_REFERENCE_EFFECT_PARTICLE_FRAME_CLEAR_EFFECT_EVENT_SLOT"); return v; }
inline bool verify_mode() { static const bool v = flag("HALO2_VERIFY_EFFECT_PARTICLE_FRAME_CLEAR_EFFECT_EVENT_SLOT"); return v; }
enum Branch : unsigned { cleared, not_found, branch_count };
static_assert(unsigned(Outcome::not_found) + 1u == Branch::branch_count);
inline std::atomic<std::uint64_t> &coverage() { static std::atomic<std::uint64_t> v{0}; return v; }
inline VerifySummary &summary() { static VerifySummary v{"Effect particle frame clear_effect_event_slot"}; return v; }

inline constexpr std::uint32_t sites[]{
    0x17ba10u, 0x17ba21u, 0x17ba30u, 0x17ba3fu, 0x17ba46u,
};
static_assert(sizeof(sites) / sizeof(sites[0]) == unsigned(Access::slot_state_w) + 1u);

template<class State>
struct Adapter : Port<State> {
    Adapter(State &s, std::uint32_t *c, Trace<State> *t) : Port<State>(s, c, t, {}) {}
    std::uint32_t instruction(Access a, std::uint32_t) const { return sites[unsigned(a)]; }
    void loaded(Access a, std::uint32_t, std::uint32_t v) {
        if (a == Access::table_ptr_r) this->gp[ecx] = v;
    }
    void stored(Access, std::uint32_t, std::uint32_t) {}
    std::uint32_t target_handle() const { return this->gp[edx]; }
    std::uint32_t compute_datum_offset() {
        this->gp[eax] = this->flags.logic(this->gp[eax] & 0xffffu, 4);
        this->gp[eax] = this->flags.product(this->gp[eax], logic::kEffectDatumStride);
        return this->gp[eax];
    }
    std::uint32_t init_slot_scan(std::uint32_t offset, std::uint32_t data) {
        this->gp[eax] = this->flags.plus(offset, data, 4);
        this->gp[ecx] = this->flags.logic(this->gp[ecx] ^ this->gp[ecx], 4);
        this->gp[eax] = this->flags.plus(this->gp[eax], offsetof(logic::EffectDatum, slots), 4);
        return this->gp[eax];
    }
    bool compare_slot_handle(std::uint32_t cur, std::uint32_t target) {
        this->flags.minus(cur, target, 4);
        return this->flags.zf;
    }
    bool advance_slot(std::uint32_t &idx, std::uint32_t &slot_ptr) {
        this->gp[ecx] = this->flags.increment(this->gp[ecx], 4, false);
        this->gp[eax] = this->flags.plus(this->gp[eax], sizeof(logic::EffectEventSlot), 4);
        this->flags.minus(this->gp[ecx], logic::kEventSlotCount, 4);
        idx = this->gp[ecx];
        slot_ptr = this->gp[eax];
        return this->flags.cf;
    }
    void finish_cleared() {
        this->ret(0x17ba4cu, 0u);
        this->publish(0x17ba4cu);
    }
    void finish_not_found() {
        this->ret(0x17ba3eu, 0u);
        this->publish(0x17ba3eu);
    }
    void run() {
        Memory<Adapter> memory{*this};
        this->reached(unsigned(logic::effect_particle_frame_clear_effect_event_slot::run(memory, *this)));
    }
};

template<class State, class Reference>
bool bridge(State &s, Reference reference) {
    return run_owner(s, 0x17ba10u, 0x17ba4cu, reference_mode(), verify_mode(), coverage(), summary(), reference,
        [&](State &v, std::uint32_t *c, Trace<State> *t) { return Adapter<State>(v, c, t); });
}
} // namespace halo2::native_effect_particle_frame_clear_effect_event_slot_detail
