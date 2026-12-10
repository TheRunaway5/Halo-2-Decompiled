#pragma once
// Boundary adapter for vehicle evasion event notify, B3350
// (native_tu15_vehicle_evasion_systems.hpp).
// ABI: [ESP+4] = arg0, [ESP+8] = arg1; RET 8. Dispatches B1900, B18B0, B8050.
// HALO2_REFERENCE_VEHICLE_EVASION=1 restores the translated body.
// HALO2_VERIFY_VEHICLE_EVASION=1 records the native run and replays the
// unmodified translated body against it.
#include "gameplay/native_tu15_small_queries_common.hpp"
#include "gameplay/vehicles/native_tu15_vehicle_evasion_systems.hpp"

namespace halo2::native_vehicle_evasion_detail {
using native_object_tick_detail::Trace;
using namespace native_object_tick_detail::boundary;
using native_small_queries_detail::flag;
using native_small_queries_detail::VerifySummary;
using native_small_queries_detail::run_owner;
namespace logic = halo2::native_vehicle_evasion;
using Access = logic::vehicle_evasion::Access;
using Outcome = logic::vehicle_evasion::Outcome;

inline bool reference_mode() { static const bool v = flag("HALO2_REFERENCE_VEHICLE_EVASION"); return v; }
inline bool verify_mode() { static const bool v = flag("HALO2_VERIFY_VEHICLE_EVASION"); return v; }
enum Branch : unsigned { non_mode4_sent, mode4_rejected, mode4_sent, branch_count };
static_assert(unsigned(Outcome::mode4_sent) == Branch::mode4_sent);
inline std::atomic<std::uint64_t> &coverage() { static std::atomic<std::uint64_t> v{0}; return v; }
inline VerifySummary &summary() { static VerifySummary v{"Vehicle evasion"}; return v; }

inline constexpr std::uint32_t sites[]{
    0xb3351u, 0xb3356u, 0xb335au, 0xb335eu, 0xb3372u, 0xb3386u, 0xb338au, 0xb3391u,
};
static_assert(sizeof(sites) / sizeof(sites[0]) == unsigned(Access::payload_slot_store) + 1u);

template<class State, class Dispatch> struct Adapter : Port<State> {
    Dispatch &dispatch;
    Adapter(State &s, std::uint32_t *c, Trace<State> *t, Dispatch &d)
        : Port<State>(s, c, t, {}), dispatch(d) {}

    std::uint32_t instruction(Access a, std::uint32_t) { return sites[unsigned(a)]; }

    void push_local_slot() { this->push(0xb3350u, this->gp[ecx]); }
    std::uint32_t local_slot_addr() const { return this->gp[esp]; }
    std::uint32_t arg0_addr() const { return this->gp[esp] + 0x8u; }
    std::uint32_t arg1_addr() const { return this->gp[esp] + 0xcu; }
    std::uint32_t payload_slot_addr() const { return this->gp[esp] + 0x10u; }

    void call_resolve_target() {
        auto &gp = this->gp;
        gp[edx] = gp[esp];
        this->push(0xb336au, gp[edx]);
        this->push(0xb336bu, 0u);
        auto child = [&](State &v) { dispatch(v, logic::resolve_target_call, 0xb336du, false); };
        this->call(0xb336du, 0xb3372u, logic::resolve_target_call, child);
    }

    bool call_client_gate(std::uint32_t arg0) {
        auto &gp = this->gp;
        this->push(0xb3377u, arg0);
        gp[edx] = this->flags.logic(0u, 4);
        auto child = [&](State &v) { dispatch(v, logic::client_gate_call, 0xb337au, false); };
        this->call(0xb337au, 0xb337fu, logic::client_gate_call, child);
        gp[ecx] = this->flags.logic(gp[ecx] | logic::invalid_handle, 4);
        this->flags.logic(gp[eax] & 0xffu, 1);
        return !this->flags.zf;
    }

    void push_event_context(std::uint32_t ctx) { this->push(0xb3390u, ctx); }

    void call_send_event() {
        auto &gp = this->gp;
        gp[eax] = gp[esp] + 0x10u;
        this->push(0xb3399u, gp[eax]);
        this->push(0xb339au, 4u);
        gp[edx] = gp[esp] + 0x14u;
        this->push(0xb33a0u, gp[edx]);
        this->push(0xb33a1u, 1u);
        this->push(0xb33a3u, 0x14u);
        gp[eax] = gp[ecx];
        auto child = [&](State &v) { dispatch(v, logic::send_event_call, 0xb33a7u, false); };
        this->call(0xb33a7u, 0xb33acu, logic::send_event_call, child);
    }

    void loaded(Access a, std::uint32_t, std::uint32_t v) {
        auto &gp = this->gp;
        using enum Access;
        switch (a) {
        case mode_globals_ptr:
        case arg1_load:
            gp[eax] = v;
            break;
        case mode_byte:
            this->flags.minus(v & 0xffu, logic::mode_client_check, 1);
            break;
        case arg0_load:
        case local_reload:
            gp[ecx] = v;
            break;
        case event_context_load:
            gp[edx] = v;
            break;
        default:
            break;
        }
    }

    void stored(Access, std::uint32_t, std::uint32_t) {}

    void run() {
        Memory<Adapter> memory{*this};
        const auto outcome = logic::vehicle_evasion::notify(memory, *this);
        this->reached(unsigned(outcome));
        this->gp[ecx] = this->pop(0xb33acu);
        this->ret(0xb33adu, 8u);
        this->publish(0xb33adu);
    }
};

template<class State, class Reference, class Dispatch>
bool bridge(State &s, Reference reference, Dispatch dispatch) {
    return run_owner(s, 0xb3350u, 0xb33adu, reference_mode(), verify_mode(), coverage(), summary(), reference,
        [&](State &v, std::uint32_t *c, Trace<State> *t) { return Adapter<State, Dispatch>(v, c, t, dispatch); });
}
} // namespace halo2::native_vehicle_evasion_detail
