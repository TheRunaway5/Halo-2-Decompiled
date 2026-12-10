#pragma once
// Boundary adapter for CTF objective sound notification, B1A10
// (native_tu15_ctf_activation_notify_objective_sound_systems.hpp).
// ABI: stdcall(event_flags) -> void, dispatches B7E50(datum, flags), RET 4.
// HALO2_REFERENCE_CTF_ACTIVATION_NOTIFY_OBJECTIVE_SOUND=1 restores translated body.
// HALO2_VERIFY_CTF_ACTIVATION_NOTIFY_OBJECTIVE_SOUND=1 verifies against reference.
#include "gameplay/multiplayer/native_tu15_ctf_activation_notify_objective_sound_systems.hpp"
#include "gameplay/native_tu15_small_queries_common.hpp"

namespace halo2::native_ctf_activation_notify_objective_sound_detail {
using native_object_tick_detail::Trace;
using namespace native_object_tick_detail::boundary;
using native_small_queries_detail::flag;
using native_small_queries_detail::VerifySummary;
using native_small_queries_detail::run_owner;
namespace logic = halo2::native_ctf_activation_notify_objective_sound;
using Access = logic::ctf_activation_notify_objective_sound::Access;
using Outcome = logic::ctf_activation_notify_objective_sound::Outcome;

inline bool reference_mode() { static const bool v = flag("HALO2_REFERENCE_CTF_ACTIVATION_NOTIFY_OBJECTIVE_SOUND"); return v; }
inline bool verify_mode() { static const bool v = flag("HALO2_VERIFY_CTF_ACTIVATION_NOTIFY_OBJECTIVE_SOUND"); return v; }
enum Branch : unsigned { no_active_engine, invalid_sound_datum, notified, branch_count };
static_assert(unsigned(Outcome::notified) + 1u == Branch::branch_count);
inline std::atomic<std::uint64_t> &coverage() { static std::atomic<std::uint64_t> v{0}; return v; }
inline VerifySummary &summary() { static VerifySummary v{"CTF activation notify objective sound"}; return v; }

inline constexpr std::uint32_t sites[]{
    0xb1a10u, 0xb1a15u, 0xb1a1bu, 0xb1a26u, 0xb1a2eu,
};
static_assert(sizeof(sites) / sizeof(sites[0]) == unsigned(Access::flags_arg_r) + 1u);

template<class State, class Route>
struct Adapter : Port<State> {
    Route &route;
    Adapter(State &s, std::uint32_t *c, Trace<State> *t, Route &r)
        : Port<State>(s, c, t, {}), route(r) {}

    std::uint32_t instruction(Access a, std::uint32_t) const { return sites[unsigned(a)]; }
    std::uint32_t esp() const { return this->gp[Register::esp]; }
    void loaded(Access a, std::uint32_t, std::uint32_t v) {
        if (a == Access::globals_ptr_r || a == Access::sound_datum_r) this->gp[eax] = v;
        else if (a == Access::engine_type_r) this->gp[ecx] = v;
        else this->gp[edx] = v;
    }
    void stored(Access, std::uint32_t, std::uint32_t) {}

    bool is_engine_active(std::uint32_t engine) {
        this->flags.logic(engine & engine, 4);
        return !this->flags.zf;
    }
    bool has_valid_sound(std::uint32_t datum) {
        this->flags.minus(datum, logic::kInvalidDatum, 4);
        return !this->flags.zf;
    }
    void call_notify_sound(std::uint32_t datum, std::uint32_t flags_val) {
        this->push(0xb1a32u, flags_val);
        this->push(0xb1a33u, datum);
        this->call_routed(route, 0xb1a34u, 0xb1a39u, logic::kNotifySoundDatumTarget);
    }
    void finish() {
        this->ret(0xb1a39u, 4u);
        this->publish(0xb1a39u);
    }

    void run() {
        Memory<Adapter> memory{*this};
        const auto outcome = logic::ctf_activation_notify_objective_sound::run(memory, *this);
        this->reached(unsigned(outcome));
    }
};

template<class State, class Reference, class Route>
bool bridge(State &s, Reference reference, Route route) {
    return run_owner(s, 0xb1a10u, 0xb1a39u, reference_mode(), verify_mode(), coverage(), summary(), reference,
        [&](State &v, std::uint32_t *c, Trace<State> *t) { return Adapter<State, Route>(v, c, t, route); });
}
} // namespace halo2::native_ctf_activation_notify_objective_sound_detail
