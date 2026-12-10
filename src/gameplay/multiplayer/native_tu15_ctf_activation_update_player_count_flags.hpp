#pragma once
// Boundary adapter for CTF active player count threshold flags, 15B840
// (native_tu15_ctf_activation_update_player_count_flags_systems.hpp).
// ABI: void -> void, iterates players via 1A8E50, RET 0.
// HALO2_REFERENCE_CTF_ACTIVATION_UPDATE_PLAYER_COUNT_FLAGS=1 restores translated body.
// HALO2_VERIFY_CTF_ACTIVATION_UPDATE_PLAYER_COUNT_FLAGS=1 verifies against reference.
#include "gameplay/multiplayer/native_tu15_ctf_activation_update_player_count_flags_systems.hpp"
#include "gameplay/native_tu15_small_queries_common.hpp"

namespace halo2::native_ctf_activation_update_player_count_flags_detail {
using native_object_tick_detail::Trace;
using namespace native_object_tick_detail::boundary;
using native_small_queries_detail::flag;
using native_small_queries_detail::VerifySummary;
using native_small_queries_detail::run_owner;
namespace logic = halo2::native_ctf_activation_update_player_count_flags;
using Access = logic::ctf_activation_update_player_count_flags::Access;
using Outcome = logic::ctf_activation_update_player_count_flags::Outcome;

inline bool reference_mode() { static const bool v = flag("HALO2_REFERENCE_CTF_ACTIVATION_UPDATE_PLAYER_COUNT_FLAGS"); return v; }
inline bool verify_mode() { static const bool v = flag("HALO2_VERIFY_CTF_ACTIVATION_UPDATE_PLAYER_COUNT_FLAGS"); return v; }
enum Branch : unsigned { empty_players, counted_players, branch_count };
static_assert(unsigned(Outcome::counted_players) + 1u == Branch::branch_count);
inline std::atomic<std::uint64_t> &coverage() { static std::atomic<std::uint64_t> v{0}; return v; }
inline VerifySummary &summary() { static VerifySummary v{"CTF activation update player count flags"}; return v; }

inline constexpr std::uint32_t sites[]{
    0x15b843u, 0x15b849u, 0x15b857u, 0x15b85bu, 0x15b881u,
    0x15b888u, 0x15b888u, 0x15b890u, 0x15b890u, 0x15b898u, 0x15b898u,
};
static_assert(sizeof(sites) / sizeof(sites[0]) == unsigned(Access::flags_w2) + 1u);

template<class State, class Route>
struct Adapter : Port<State> {
    Route &route;
    Adapter(State &s, std::uint32_t *c, Trace<State> *t, Route &r)
        : Port<State>(s, c, t, {}), route(r) {}

    std::uint32_t instruction(Access a, std::uint32_t) const { return sites[unsigned(a)]; }
    std::uint32_t esp() const { return this->gp[Register::esp]; }
    void loaded(Access a, std::uint32_t, std::uint32_t v) {
        if (a == Access::players_array_r || a == Access::globals_r) this->gp[eax] = v;
    }
    void stored(Access, std::uint32_t, std::uint32_t) {}

    void alloc_frame() {
        this->gp[Register::esp] = this->flags.minus(this->gp[Register::esp], 0x10u, 4);
    }
    void push_esi() {
        this->push(0x15b848u, this->gp[esi]);
    }
    std::uint32_t init_iter() {
        this->gp[eax] = this->flags.logic(this->gp[eax] | 0xffffffffu, 4);
        this->push(0x15b850u, this->gp[edi]);
        this->gp[esi] = this->gp[Register::esp] + 8u;
        this->gp[edi] = this->flags.logic(0u, 4);
        return this->gp[esi];
    }
    bool advance_initial() {
        this->call_routed(route, 0x15b85fu, 0x15b864u, logic::kDataIteratorNextTarget);
        this->flags.logic(this->gp[eax] & 0xffu, 1);
        return !this->flags.zf;
    }
    std::uint32_t step_count(std::uint32_t count) {
        this->gp[esi] = this->gp[Register::esp] + 8u;
        this->gp[edi] = this->flags.increment(count, 4, false);
        return this->gp[edi];
    }
    bool advance_loop() {
        this->call_routed(route, 0x15b875u, 0x15b87au, logic::kDataIteratorNextTarget);
        this->flags.logic(this->gp[eax] & 0xffu, 1);
        return !this->flags.zf;
    }
    bool cmp_gt6(std::uint32_t count) {
        this->flags.minus(count, 6u, 4);
        return !(this->flags.zf || (this->flags.sf != this->flags.of));
    }
    bool cmp_ge5(std::uint32_t count) {
        this->flags.minus(count, 5u, 4);
        return this->flags.sf == this->flags.of;
    }
    bool cmp_ge9(std::uint32_t count) {
        this->flags.minus(count, 9u, 4);
        return this->flags.sf == this->flags.of;
    }
    std::uint32_t or_flag(std::uint32_t cur, std::uint32_t bit) {
        return this->flags.logic(cur | bit, 4);
    }
    void finish() {
        this->gp[edi] = this->pop(0x15b89bu);
        this->gp[esi] = this->pop(0x15b89cu);
        this->gp[Register::esp] = this->flags.plus(this->gp[Register::esp], 0x10u, 4);
        this->ret(0x15b8a0u, 0u);
        this->publish(0x15b8a0u);
    }

    void run() {
        Memory<Adapter> memory{*this};
        const auto outcome = logic::ctf_activation_update_player_count_flags::run(memory, *this);
        this->reached(unsigned(outcome));
    }
};

template<class State, class Reference, class Route>
bool bridge(State &s, Reference reference, Route route) {
    return run_owner(s, 0x15b840u, 0x15b8a0u, reference_mode(), verify_mode(), coverage(), summary(), reference,
        [&](State &v, std::uint32_t *c, Trace<State> *t) { return Adapter<State, Route>(v, c, t, route); });
}
} // namespace halo2::native_ctf_activation_update_player_count_flags_detail
