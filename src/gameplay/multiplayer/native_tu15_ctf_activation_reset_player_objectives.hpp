#pragma once
// Boundary adapter for CTF per-player objective state reset, 160680
// (native_tu15_ctf_activation_reset_player_objectives_systems.hpp).
// ABI: void -> void, iterates players via 1A8E50, RET 0.
// HALO2_REFERENCE_CTF_ACTIVATION_RESET_PLAYER_OBJECTIVES=1 restores translated body.
// HALO2_VERIFY_CTF_ACTIVATION_RESET_PLAYER_OBJECTIVES=1 verifies against reference.
#include "gameplay/multiplayer/native_tu15_ctf_activation_reset_player_objectives_systems.hpp"
#include "gameplay/native_tu15_small_queries_common.hpp"

namespace halo2::native_ctf_activation_reset_player_objectives_detail {
using native_object_tick_detail::Trace;
using namespace native_object_tick_detail::boundary;
using native_small_queries_detail::flag;
using native_small_queries_detail::VerifySummary;
using native_small_queries_detail::run_owner;
namespace logic = halo2::native_ctf_activation_reset_player_objectives;
using Access = logic::ctf_activation_reset_player_objectives::Access;
using Outcome = logic::ctf_activation_reset_player_objectives::Outcome;

inline bool reference_mode() { static const bool v = flag("HALO2_REFERENCE_CTF_ACTIVATION_RESET_PLAYER_OBJECTIVES"); return v; }
inline bool verify_mode() { static const bool v = flag("HALO2_VERIFY_CTF_ACTIVATION_RESET_PLAYER_OBJECTIVES"); return v; }
enum Branch : unsigned { empty_players, reset_players, branch_count };
static_assert(unsigned(Outcome::reset_players) + 1u == Branch::branch_count);
inline std::atomic<std::uint64_t> &coverage() { static std::atomic<std::uint64_t> v{0}; return v; }
inline VerifySummary &summary() { static VerifySummary v{"CTF activation reset player objectives"}; return v; }

inline constexpr std::uint32_t sites[]{
    0x160683u, 0x160688u, 0x160694u, 0x160698u, 0x1606aau, 0x1606b0u,
    0x1606b4u, 0x1606bdu, 0x1606ceu, 0x1606d2u, 0x1606d8u, 0x1606e6u,
    0x1606efu, 0x1606f5u, 0x16070cu, 0x16070fu, 0x160720u, 0x16072eu,
    0x16072eu,
};
static_assert(sizeof(sites) / sizeof(sites[0]) == unsigned(Access::sim_dirty_w) + 1u);

template<class State, class Route>
struct Adapter : Port<State> {
    Route &route;
    Adapter(State &s, std::uint32_t *c, Trace<State> *t, Route &r)
        : Port<State>(s, c, t, {}), route(r) {}

    std::uint32_t instruction(Access a, std::uint32_t) const { return sites[unsigned(a)]; }
    std::uint32_t esp() const { return this->gp[Register::esp]; }
    void loaded(Access a, std::uint32_t, std::uint32_t v) {
        if (a == Access::players_array_r || a == Access::iter_datum_r ||
            a == Access::sim_role_r || a == Access::sim_world_r) {
            this->gp[eax] = v;
        } else if (a == Access::iter_current_r || a == Access::etype_r || a == Access::player_sim_datum_r) {
            this->gp[ecx] = v;
        } else if (a == Access::engine_ptr_r || a == Access::sim_state_r || a == Access::sim_entities_r) {
            this->gp[edx] = v;
        } else if (a == Access::engine_globals_r) {
            this->gp[edi] = v;
        }
    }
    void stored(Access, std::uint32_t, std::uint32_t) {}

    void alloc_frame() {
        this->gp[Register::esp] = this->flags.minus(this->gp[Register::esp], 0x10u, 4);
    }
    std::uint32_t init_iter() {
        this->gp[eax] = this->flags.logic(this->gp[eax] | 0xffffffffu, 4);
        this->push(0x16068fu, this->gp[esi]);
        this->gp[esi] = this->gp[Register::esp] + 4u;
        return this->gp[esi];
    }
    bool advance_initial() {
        this->call_routed(route, 0x16069cu, 0x1606a1u, logic::kDataIteratorNextTarget);
        this->flags.logic(this->gp[eax] & 0xffu, 1);
        return !this->flags.zf;
    }
    void push_edi() { this->push(0x1606a9u, this->gp[edi]); }
    std::uint32_t mask_u16_eax(std::uint32_t v) {
        this->gp[eax] = this->flags.logic(v & 0xffffu, 4);
        return this->gp[eax];
    }
    std::uint32_t compute_flag_slot_index(std::uint32_t idx) {
        this->gp[edx] = 0xabu + idx + idx * 2u;
        return this->gp[edx];
    }
    bool test_nonnull(std::uint32_t v) {
        this->flags.logic(v & v, 4);
        return !this->flags.zf;
    }
    std::uint32_t sext_ax_to_edx(std::uint32_t idx) {
        this->gp[edx] = std::uint32_t(std::int32_t(std::int16_t(idx & 0xffffu)));
        return this->gp[edx];
    }
    bool is_invalid(std::uint32_t d) {
        this->flags.minus(d, logic::kInvalidDatum, 4);
        return this->flags.zf;
    }
    bool is_sim_authority(std::uint32_t role) {
        this->flags.minus(role, 4u, 4);
        if (!this->flags.zf) {
            this->flags.minus(role, 5u, 4);
            if (!this->flags.zf) return false;
        }
        this->flags.minus(role, 3u, 4);
        if (this->flags.zf) return false;
        this->flags.minus(role, 5u, 4);
        return !this->flags.zf;
    }
    std::uint32_t add_eax_2098(std::uint32_t sw) {
        this->gp[eax] = this->flags.plus(sw, 0x2098u, 4);
        return this->gp[eax];
    }
    std::uint32_t mask_sim_ecx(std::uint32_t d) {
        this->gp[ecx] = this->flags.logic(d & 0x3ffu, 4);
        return this->gp[ecx];
    }
    bool test_bit4(std::uint8_t b) {
        this->flags.logic(b & 4u, 1);
        return !this->flags.zf;
    }
    std::uint32_t compute_dirty_entry(std::uint32_t sim_tbl, std::uint32_t eidx) {
        const std::uint32_t e9 = eidx + eidx * 8u;
        this->gp[ecx] = e9;
        this->gp[eax] = 0x14u + sim_tbl + e9 * 4u;
        return this->gp[eax];
    }
    std::uint32_t or_dirty_bit1(std::uint32_t cur) {
        return this->flags.logic(cur | 1u, 4);
    }
    bool advance_loop() {
        this->gp[esi] = this->gp[Register::esp] + 8u;
        this->call_routed(route, 0x160736u, 0x16073bu, logic::kDataIteratorNextTarget);
        this->flags.logic(this->gp[eax] & 0xffu, 1);
        return !this->flags.zf;
    }
    void finish_empty() {
        this->gp[esi] = this->pop(0x160744u);
        this->gp[Register::esp] = this->flags.plus(this->gp[Register::esp], 0x10u, 4);
        this->ret(0x160748u, 0u);
        this->publish(0x160748u);
    }
    void finish_pop_edi() {
        this->gp[edi] = this->pop(0x160743u);
        finish_empty();
    }

    void run() {
        Memory<Adapter> memory{*this};
        const auto outcome = logic::ctf_activation_reset_player_objectives::run(memory, *this);
        this->reached(unsigned(outcome));
    }
};

template<class State, class Reference, class Route>
bool bridge(State &s, Reference reference, Route route) {
    return run_owner(s, 0x160680u, 0x160748u, reference_mode(), verify_mode(), coverage(), summary(), reference,
        [&](State &v, std::uint32_t *c, Trace<State> *t) { return Adapter<State, Route>(v, c, t, route); });
}
} // namespace halo2::native_ctf_activation_reset_player_objectives_detail
