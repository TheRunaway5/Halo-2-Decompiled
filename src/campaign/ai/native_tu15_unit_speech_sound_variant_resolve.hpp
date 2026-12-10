#pragma once
// Boundary adapter for unit speech sound variant resolver, 1D4400
// (native_tu15_unit_speech_sound_variant_resolve_systems.hpp).
// ABI: EAX = speech_request_ptr, ESI = out_variant_ptr -> EAX = out_variant_ptr (RET 0).
// HALO2_REFERENCE_UNIT_SPEECH_SOUND_VARIANT_RESOLVE=1 restores the translated body.
// HALO2_VERIFY_UNIT_SPEECH_SOUND_VARIANT_RESOLVE=1 records the native run and replays
// the unmodified translated body against it.
#include "campaign/ai/native_tu15_unit_speech_sound_variant_resolve_systems.hpp"
#include "gameplay/native_tu15_small_queries_common.hpp"

namespace halo2::native_unit_speech_sound_variant_resolve_detail {
using native_object_tick_detail::Trace;
using namespace native_object_tick_detail::boundary;
using native_small_queries_detail::flag;
using native_small_queries_detail::VerifySummary;
using native_small_queries_detail::run_owner;
namespace logic = halo2::native_unit_speech_sound_variant_resolve;
using Access = logic::unit_speech_sound_variant_resolve::Access;
using Outcome = logic::unit_speech_sound_variant_resolve::Outcome;

inline bool reference_mode() { static const bool v = flag("HALO2_REFERENCE_UNIT_SPEECH_SOUND_VARIANT_RESOLVE"); return v; }
inline bool verify_mode() { static const bool v = flag("HALO2_VERIFY_UNIT_SPEECH_SOUND_VARIANT_RESOLVE"); return v; }
enum Branch : unsigned { resolved, branch_count };
static_assert(unsigned(Outcome::resolved) + 1u == Branch::branch_count);
inline std::atomic<std::uint64_t> &coverage() { static std::atomic<std::uint64_t> v{0}; return v; }
inline VerifySummary &summary() { static VerifySummary v{"Unit speech sound variant resolve"}; return v; }

inline constexpr std::uint32_t sites[]{
    0x1d4401u, // filter_c_read
    0x1d4404u, // filter_b_read
    0x1d440eu, // filter_a_read
    0x1d4411u, // dialogue_datum_read
    0x1d4416u, // tag_instances_read
    0x1d4429u, // tag_definition_read
    0x1d4438u, // local_result_read
    0x1d443bu, // out_variant_write
};
static_assert(sizeof(sites) / sizeof(sites[0]) == unsigned(Access::out_variant_write) + 1u);

template<class State, class Route> struct Adapter : Port<State> {
    Route &route;
    Adapter(State &s, std::uint32_t *c, Trace<State> *t, Route &r) : Port<State>(s, c, t, {}), route(r) {}

    std::uint32_t instruction(Access a, std::uint32_t) const { return sites[unsigned(a)]; }
    std::uint32_t esp_off(std::uint32_t d) const { return this->gp[esp] + d; }
    std::uint32_t out_ptr() const { return this->gp[esi]; }

    std::uint32_t push_local_slot() {
        this->push(0x1d4400u, this->gp[ecx]);
        return this->gp[eax];
    }

    void push_zeros_and_filter_c(std::uint32_t filter_c) {
        this->push(0x1d4407u, 0u);
        this->push(0x1d4409u, 0u);
        this->push(0x1d440bu, 0u);
        this->push(0x1d440du, filter_c);
    }

    void push_filters_b_a(std::uint32_t filter_b, std::uint32_t filter_a) {
        this->push(0x1d4414u, filter_b);
        this->push(0x1d4415u, filter_a);
    }

    std::uint32_t push_out_slot_and_tag_offset(std::uint32_t datum, std::uint32_t mask, std::uint32_t shift) {
        std::uint32_t slot = this->flags.logic(datum & mask, 4);
        this->gp[edx] = this->gp[esp] + 0x18u;
        slot = this->flags.shift(slot, shift, 4);
        this->gp[eax] = slot;
        this->push(0x1d4428u, this->gp[edx]);
        return slot;
    }

    void call_variant_lookup(std::uint32_t def_ptr, std::uint32_t flags_val, std::uint32_t target) {
        this->push(0x1d442du, def_ptr);
        this->gp[eax] = flags_val;
        this->call_routed(route, 0x1d4433u, 0x1d4438u, target);
    }

    void finish() {
        this->gp[eax] = this->gp[esi];
        this->gp[ecx] = this->pop(0x1d443fu);
        this->ret(0x1d4440u, 0u);
        this->publish(0x1d4440u);
    }

    void loaded(Access a, std::uint32_t, std::uint32_t value) {
        using enum Access;
        if (a == filter_c_read || a == filter_a_read || a == tag_instances_read) this->gp[ecx] = value;
        else if (a == filter_b_read || a == tag_definition_read) this->gp[edx] = value;
        else if (a == dialogue_datum_read || a == local_result_read) this->gp[eax] = value;
    }

    void stored(Access, std::uint32_t, std::uint32_t) {}

    void run() {
        Memory<Adapter> memory{*this};
        const auto outcome = logic::unit_speech_sound_variant_resolve::run(memory, *this);
        this->reached(unsigned(outcome));
    }
};

template<class State, class Reference, class Route>
bool bridge(State &s, Reference reference, Route route) {
    return run_owner(s, 0x1d4400u, 0x1d4440u, reference_mode(), verify_mode(), coverage(), summary(), reference,
        [&](State &v, std::uint32_t *c, Trace<State> *t) { return Adapter<State, Route>(v, c, t, route); });
}
} // namespace halo2::native_unit_speech_sound_variant_resolve_detail
