#pragma once
// Boundary adapter for DirectSound MCPX voice list servicing, 388978
// (native_tu15_sound_frontend_dpc_service_voice_lists_systems.hpp).
// ABI: thiscall (ECX = mcpx_apu) -> void, RET 0.
#include "audio/native_tu15_sound_frontend_dpc_service_voice_lists_systems.hpp"
#include "gameplay/native_tu15_small_queries_common.hpp"

namespace halo2::native_sound_frontend_dpc_service_voice_lists_detail {
using native_object_tick_detail::Trace;
using namespace native_object_tick_detail::boundary;
using native_small_queries_detail::flag;
using native_small_queries_detail::VerifySummary;
using native_small_queries_detail::run_owner;
namespace logic = halo2::native_sound_frontend_dpc_service_voice_lists;
using Access = logic::sound_frontend_dpc_service_voice_lists::Access;
using Outcome = logic::sound_frontend_dpc_service_voice_lists::Outcome;

inline bool reference_mode() { static const bool v = flag("HALO2_REFERENCE_SOUND_FRONTEND_DPC_SERVICE_VOICE_LISTS"); return v; }
inline bool verify_mode() { static const bool v = flag("HALO2_VERIFY_SOUND_FRONTEND_DPC_SERVICE_VOICE_LISTS"); return v; }
enum Branch : unsigned { empty_lists, serviced_active_only, serviced_deferred_only, serviced_both, branch_count };
static_assert(unsigned(Outcome::serviced_both) + 1u == Branch::branch_count);
inline std::atomic<std::uint64_t> &coverage() { static std::atomic<std::uint64_t> v{0}; return v; }
inline VerifySummary &summary() { static VerifySummary v{"Sound frontend DPC service voice lists"}; return v; }

inline constexpr std::uint32_t sites[]{
    0x38898cu, 0x388993u, 0x38899au, 0x38899cu, 0x38899fu, 0x38899fu, 0x3889a6u,
    0x3889aeu, 0x3889b0u, 0x3889b0u, 0x3889beu, 0x3889beu, 0x3889c9u, 0x3889cbu,
    0x3889cbu, 0x3889d7u, 0x3889d7u, 0x3889e5u, 0x3889e7u,
};
static_assert(sizeof(sites) / sizeof(sites[0]) == unsigned(Access::deferred_service_fn_r) + 1u);

template<class State, class Route>
struct Adapter : Port<State> {
    Route &route;
    Adapter(State &s, std::uint32_t *c, Trace<State> *t, Route &r)
        : Port<State>(s, c, t, {}), route(r) {}

    std::uint32_t instruction(Access a, std::uint32_t) const { return sites[unsigned(a)]; }
    std::uint32_t apu_ptr() const { return this->gp[esi]; }
    void loaded(Access a, std::uint32_t, std::uint32_t v) {
        if (a == Access::list_head_first_r || a == Access::list_head_restart_r) this->gp[edi] = v;
        else if (a == Access::voice_vtbl_r || a == Access::node_next_r || a == Access::deferred_vtbl_r) this->gp[eax] = v;
    }
    void stored(Access, std::uint32_t, std::uint32_t) {}

    std::uint32_t prolog_and_wait_idle() {
        this->push(0x388978u, this->gp[ebp]);
        this->gp[ebp] = this->gp[esp];
        this->push(0x38897bu, this->gp[ecx]);
        this->push(0x38897cu, this->gp[ebx]);
        this->push(0x38897du, this->gp[esi]);
        this->push(0x38897eu, this->gp[edi]);
        this->gp[esi] = this->gp[ecx];
        this->call_routed(route, 0x388981u, 0x388986u, logic::kWaitDspIdleTarget);
        return this->gp[ebp];
    }
    std::uint32_t init_active_list_head(std::uint32_t apu) {
        this->gp[ebx] = apu + 0x488u;
        return this->gp[ebx];
    }
    bool equals32(std::uint32_t a, std::uint32_t b) {
        this->flags.minus(a, b, 4);
        return this->flags.zf;
    }
    std::uint32_t active_voice_from_node(std::uint32_t node) {
        this->gp[ecx] = node + 0xffffffb4u;
        return this->gp[ecx];
    }
    void call_active_service(std::uint32_t target) {
        this->call_routed(route, 0x38899cu, 0x38899fu, target);
    }
    std::uint32_t add1(std::uint32_t v) { return this->flags.plus(v, 1u, 4); }
    std::uint32_t sub1(std::uint32_t v) { return this->flags.minus(v, 1u, 4); }
    bool compare_and_set_edi(std::uint32_t next, std::uint32_t prev) {
        this->flags.minus(next, prev, 4);
        this->gp[edi] = next;
        return this->flags.zf;
    }
    std::uint32_t advance_list_head(std::uint32_t head) {
        this->gp[ebx] = this->flags.plus(head, 8u, 4);
        return this->gp[ebx];
    }
    std::uint32_t dec_rem(std::uint32_t v) { return this->flags.increment(v, 4, true); }
    bool last_zero() const { return this->flags.zf; }
    std::uint32_t set_deferred_head(std::uint32_t apu) {
        this->gp[edi] = apu + 0x4a0u;
        return this->gp[edi];
    }
    void push_deferred_node(std::uint32_t node) { this->push(0x3889c9u, node); }
    std::uint32_t call_remove_entry() {
        this->call_routed(route, 0x3889d2u, 0x3889d7u, logic::kRemoveListEntryTarget);
        return this->gp[eax];
    }
    std::uint32_t deferred_voice_from_node(std::uint32_t node) {
        this->gp[ecx] = node + 0xffffffacu;
        return this->gp[ecx];
    }
    void call_deferred_service(std::uint32_t target) {
        this->call_routed(route, 0x3889e7u, 0x3889eau, target);
    }
    void finish() {
        this->gp[edi] = this->pop(0x3889ecu);
        this->gp[esi] = this->pop(0x3889edu);
        this->gp[ebx] = this->pop(0x3889eeu);
        this->gp[esp] = this->gp[ebp];
        this->gp[ebp] = this->pop(0x3889efu);
        this->ret(0x3889f0u, 0u);
        this->publish(0x3889f0u);
    }

    void run() {
        Memory<Adapter> memory{*this};
        const auto outcome = logic::sound_frontend_dpc_service_voice_lists::run(memory, *this);
        this->reached(unsigned(outcome));
    }
};

template<class State, class Reference, class Route>
bool bridge(State &s, Reference reference, Route route) {
    return run_owner(s, 0x388978u, 0x3889f0u, reference_mode(), verify_mode(), coverage(), summary(), reference,
        [&](State &v, std::uint32_t *c, Trace<State> *t) { return Adapter<State, Route>(v, c, t, route); });
}
} // namespace halo2::native_sound_frontend_dpc_service_voice_lists_detail
