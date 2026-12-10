#pragma once
// Boundary adapter for CTF player round flag reset, 15A500
// (native_tu15_ctf_activation_reset_player_round_flags_systems.hpp).
// ABI: void -> void, iterates players via 1A8E50, RET 0.
// HALO2_REFERENCE_CTF_ACTIVATION_RESET_PLAYER_ROUND_FLAGS=1 restores translated body.
// HALO2_VERIFY_CTF_ACTIVATION_RESET_PLAYER_ROUND_FLAGS=1 verifies against reference.
#include "gameplay/multiplayer/native_tu15_ctf_activation_reset_player_round_flags_systems.hpp"
#include "gameplay/native_tu15_small_queries_common.hpp"

namespace halo2::native_ctf_activation_reset_player_round_flags_detail {
using native_object_tick_detail::Trace;
using namespace native_object_tick_detail::boundary;
using native_small_queries_detail::flag;
using native_small_queries_detail::VerifySummary;
using native_small_queries_detail::run_owner;
namespace logic = halo2::native_ctf_activation_reset_player_round_flags;
using Access = logic::ctf_activation_reset_player_round_flags::Access;
using Outcome = logic::ctf_activation_reset_player_round_flags::Outcome;

inline bool reference_mode() { static const bool v = flag("HALO2_REFERENCE_CTF_ACTIVATION_RESET_PLAYER_ROUND_FLAGS"); return v; }
inline bool verify_mode() { static const bool v = flag("HALO2_VERIFY_CTF_ACTIVATION_RESET_PLAYER_ROUND_FLAGS"); return v; }
enum Branch : unsigned { empty_players, reset_players, branch_count };
static_assert(unsigned(Outcome::reset_players) + 1u == Branch::branch_count);
inline std::atomic<std::uint64_t> &coverage() { static std::atomic<std::uint64_t> v{0}; return v; }
inline VerifySummary &summary() { static VerifySummary v{"CTF activation reset player round flags"}; return v; }

inline constexpr std::uint32_t sites[]{
    0x15a503u, 0x15a511u, 0x15a515u, 0x15a519u, 0x15a530u, 0x15a534u, 0x15a53fu,
};
static_assert(sizeof(sites) / sizeof(sites[0]) == unsigned(Access::player_flag1_w) + 1u);

template<class State, class Route>
struct Adapter : Port<State> {
    Route &route;
    Adapter(State &s, std::uint32_t *c, Trace<State> *t, Route &r)
        : Port<State>(s, c, t, {}), route(r) {}

    std::uint32_t instruction(Access a, std::uint32_t) const { return sites[unsigned(a)]; }
    std::uint32_t esp() const { return this->gp[Register::esp]; }
    void loaded(Access a, std::uint32_t, std::uint32_t v) {
        if (a == Access::players_array_r || a == Access::iter_current_r) this->gp[eax] = v;
    }
    void stored(Access, std::uint32_t, std::uint32_t) {}

    void alloc_frame() {
        this->gp[Register::esp] = this->flags.minus(this->gp[Register::esp], 0x10u, 4);
    }
    std::uint32_t prolog_and_init_iter() {
        this->push(0x15a508u, this->gp[ebx]);
        this->push(0x15a509u, this->gp[esi]);
        this->gp[ebx] = this->flags.logic(this->gp[ebx] | 0xffffffffu, 4);
        this->gp[esi] = this->gp[Register::esp] + 8u;
        return this->gp[esi];
    }
    bool advance_initial() {
        this->call_routed(route, 0x15a51du, 0x15a522u, logic::kDataIteratorNextTarget);
        this->flags.logic(this->gp[eax] & 0xffu, 1);
        return !this->flags.zf;
    }
    void reload_iter_ptr() {
        this->gp[esi] = this->gp[Register::esp] + 8u;
    }
    bool advance_loop() {
        this->call_routed(route, 0x15a545u, 0x15a54au, logic::kDataIteratorNextTarget);
        this->flags.logic(this->gp[eax] & 0xffu, 1);
        return !this->flags.zf;
    }
    void finish() {
        this->gp[esi] = this->pop(0x15a54eu);
        this->gp[ebx] = this->pop(0x15a54fu);
        this->gp[Register::esp] = this->flags.plus(this->gp[Register::esp], 0x10u, 4);
        this->ret(0x15a553u, 0u);
        this->publish(0x15a553u);
    }

    void run() {
        Memory<Adapter> memory{*this};
        const auto outcome = logic::ctf_activation_reset_player_round_flags::run(memory, *this);
        this->reached(unsigned(outcome));
    }
};

template<class State, class Reference, class Route>
bool bridge(State &s, Reference reference, Route route) {
    return run_owner(s, 0x15a500u, 0x15a553u, reference_mode(), verify_mode(), coverage(), summary(), reference,
        [&](State &v, std::uint32_t *c, Trace<State> *t) { return Adapter<State, Route>(v, c, t, route); });
}
} // namespace halo2::native_ctf_activation_reset_player_round_flags_detail
