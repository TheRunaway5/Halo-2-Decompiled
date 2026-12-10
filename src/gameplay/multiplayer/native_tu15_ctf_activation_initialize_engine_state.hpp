#pragma once
// Boundary adapter for CTF game-engine state initialization, 15AFB0
// (native_tu15_ctf_activation_initialize_engine_state_systems.hpp).
// ABI: void -> direct tail-jump to 15B840 (or RET 0 if no engine).
// HALO2_REFERENCE_CTF_ACTIVATION_INITIALIZE_ENGINE_STATE=1 restores translated body.
// HALO2_VERIFY_CTF_ACTIVATION_INITIALIZE_ENGINE_STATE=1 verifies against reference.
#include "gameplay/multiplayer/native_tu15_ctf_activation_initialize_engine_state_systems.hpp"
#include "gameplay/native_tu15_small_queries_common.hpp"
#include <bit>
#include <immintrin.h>

namespace halo2::native_ctf_activation_initialize_engine_state_detail {
using native_object_tick_detail::Trace;
using namespace native_object_tick_detail::boundary;
using native_small_queries_detail::flag;
using native_small_queries_detail::VerifySummary;
using native_small_queries_detail::run_owner;
namespace logic = halo2::native_ctf_activation_initialize_engine_state;
using Access = logic::ctf_activation_initialize_engine_state::Access;
using Outcome = logic::ctf_activation_initialize_engine_state::Outcome;

inline bool reference_mode() { static const bool v = flag("HALO2_REFERENCE_CTF_ACTIVATION_INITIALIZE_ENGINE_STATE"); return v; }
inline bool verify_mode() { static const bool v = flag("HALO2_VERIFY_CTF_ACTIVATION_INITIALIZE_ENGINE_STATE"); return v; }
enum Branch : unsigned { no_active_engine, initialized_tail, branch_count };
static_assert(unsigned(Outcome::initialized_tail) + 1u == Branch::branch_count);
inline std::atomic<std::uint64_t> &coverage() { static std::atomic<std::uint64_t> v{0}; return v; }
inline VerifySummary &summary() { static VerifySummary v{"CTF activation initialize engine state"}; return v; }

inline constexpr std::uint32_t sites[]{
    0x15afb0u, 0x15afb5u, 0x15afbbu, 0x15afcau, 0x15afd0u, 0x15afdeu,
    0x15aff0u, 0x15b00cu, 0x15b014u, 0x15b01au, 0x15b020u, 0x15b02du,
    0x15b02du, 0x15b050u, 0x15b069u, 0x15b06fu, 0x15b073u, 0x15b079u,
    0x15b07fu, 0x15b08au, 0x15b090u, 0x15b096u, 0x15b0a1u, 0x15b0a3u,
    0x15b0bbu, 0x15b0c1u, 0x15b0c4u, 0x15b0d0u, 0x15b0d8u, 0x15b0deu,
    0x15b0f5u, 0x15b116u, 0x15b11eu, 0x15b124u, 0x15b127u, 0x15b133u,
    0x15b140u, 0x15b146u, 0x15b15du, 0x15b181u, 0x15b189u, 0x15b18bu,
    0x15b19au, 0x15b1a9u, 0x15b1aeu, 0x15b1b4u, 0x15b1bbu, 0x15b1bdu,
};
static_assert(sizeof(sites) / sizeof(sites[0]) == unsigned(Access::vtbl_end_fn_r) + 1u);

template<class State, class Route>
struct Adapter : Port<State> {
    Route &route;
    Adapter(State &s, std::uint32_t *c, Trace<State> *t, Route &r)
        : Port<State>(s, c, t, {}), route(r) {}

    std::uint32_t instruction(Access a, std::uint32_t) const { return sites[unsigned(a)]; }
    void loaded(Access a, std::uint32_t, std::uint32_t v) {
        switch (a) {
        case Access::globals_r0:
        case Access::engine_r0:
        case Access::etype_snd_r:
        case Access::sim_role_g_r:
        case Access::sim_role_p_r:
        case Access::globals_end_r:
            this->gp[eax] = v;
            break;
        case Access::etype_r0:
        case Access::globals_mark_r:
        case Access::game_globals_r1:
        case Access::engine_snd_r:
        case Access::sim_state_snd_r:
        case Access::sim_world_snd_r:
        case Access::sim_state_g_r:
        case Access::sim_world_g2_r:
        case Access::sim_world_p2_r:
        case Access::etype_end_r:
        case Access::engine_end_r:
            this->gp[ecx] = v;
            break;
        case Access::game_globals_r0:
        case Access::globals_loop_w_r:
        case Access::globals_snd_r:
        case Access::vtable_snd_r:
        case Access::globals_snd_w_r:
        case Access::sim_state_g2_r:
        case Access::globals_g_r:
        case Access::vtable_end_r:
            this->gp[edx] = v;
            break;
        case Access::globals_loop_m_r:
        case Access::sim_world_g_r:
        case Access::sim_world_p_r:
        case Access::globals_p_r:
            this->gp[esi] = v;
            break;
        case Access::local_players_r:
        case Access::sim_state_p_r:
            this->gp[edi] = v;
            break;
        default:
            break;
        }
    }
    void stored(Access, std::uint32_t, std::uint32_t) {}

    bool test_nonnull(std::uint32_t v) {
        this->flags.logic(v & v, 4);
        return !this->flags.zf;
    }
    void finish_early() {
        this->ret(0x15b1c8u, 0u);
        this->publish(0x15b1c8u);
    }
    bool is_mode_four(std::uint8_t m) {
        this->flags.minus(m, 4u, 1);
        return this->flags.zf;
    }
    void call_reset_round_state() {
        this->push(0x15afd6u, 0x15afdbu);
        this->enter(logic::kResetRoundStateTarget, [&](State &v) {
            route(v, logic::kResetRoundStateTarget, 0x15afd6u, false);
        });
    }
    void push_callee_saved() {
        this->push(0x15afdbu, this->gp[ebp]);
        this->push(0x15afdcu, this->gp[esi]);
        this->push(0x15afddu, this->gp[edi]);
    }
    std::uint32_t init_local_scan(std::uint32_t ptr) {
        this->gp[ecx] = this->flags.logic(this->gp[ecx] | 0xffffffffu, 4);
        this->gp[eax] = this->flags.logic(0u, 4);
        this->gp[edx] = ptr;
        return this->gp[ecx];
    }
    bool is_invalid(std::uint32_t d) {
        this->flags.minus(d, logic::kInvalidDatum, 4);
        return this->flags.zf;
    }
    std::uint32_t select_initial_slot(std::uint32_t idx) {
        this->gp[ecx] = idx;
        return idx;
    }
    std::uint32_t inc_eax(std::uint32_t v) {
        this->gp[eax] = this->flags.increment(v, 4, false);
        return this->gp[eax];
    }
    std::uint32_t inc_ecx(std::uint32_t v) {
        this->gp[ecx] = this->flags.increment(v, 4, false);
        return this->gp[ecx];
    }
    std::uint32_t add_edx4(std::uint32_t v) {
        this->gp[edx] = this->flags.plus(v, 4u, 4);
        return this->gp[edx];
    }
    bool lt_four(std::uint32_t v) {
        this->flags.minus(v, 4u, 4);
        return this->flags.sf != this->flags.of;
    }
    bool check_slot_and_set_one(std::uint32_t slot) {
        this->flags.minus(slot, logic::kInvalidDatum, 4);
        this->gp[eax] = 1u;
        return !this->flags.zf;
    }
    void load_weight_xmm0(std::uint32_t bits) {
        this->s.xmm[0] = _mm_set_ss(std::bit_cast<float>(bits));
    }
    std::uint32_t weight_xmm0_bits() const {
        return std::bit_cast<std::uint32_t>(_mm_cvtss_f32(this->s.xmm[0]));
    }
    std::uint8_t shift_one_byte(std::uint32_t slot) {
        std::uint8_t dl = std::uint8_t(this->gp[eax] & 0xffu);
        dl = std::uint8_t(this->flags.shift(dl, std::uint8_t(slot & 0xffu), 1));
        this->gp[edx] = (this->gp[edx] & 0xffffff00u) | dl;
        return dl;
    }
    std::uint8_t or_mask_byte(std::uint8_t cur, std::uint8_t bit) {
        return std::uint8_t(this->flags.logic(cur | bit, 1));
    }
    std::uint32_t advance_local_slot(std::uint32_t slot) {
        this->gp[esi] = this->flags.logic(this->gp[esi] | 0xffffffffu, 4);
        this->flags.minus(slot, logic::kInvalidDatum, 4);
        if (this->flags.zf) {
            this->gp[ecx] = this->flags.logic(0u, 4);
        } else {
            this->gp[ecx] = this->flags.increment(slot, 4, false);
        }
        return this->gp[ecx];
    }
    std::uint32_t set_edx_slot_ptr(std::uint32_t p) {
        this->gp[edx] = p;
        return p;
    }
    std::uint32_t select_next_slot(std::uint32_t idx) {
        this->gp[esi] = idx;
        return idx;
    }
    bool commit_next_slot(std::uint32_t found) {
        this->flags.minus(found, logic::kInvalidDatum, 4);
        this->gp[ecx] = found;
        return !this->flags.zf;
    }
    void call_handle_engine_event() {
        this->push(0x15b085u, 0x15b08au);
        this->enter(logic::kHandleEngineEventTarget, [&](State &v) {
            route(v, logic::kHandleEngineEventTarget, 0x15b085u, false);
        });
    }
    std::uint32_t call_vtable_sound_tag(std::uint32_t fn) {
        this->push(0x15b0a3u, 0x15b0a9u);
        this->enter(fn, [&](State &v) { route(v, fn, 0x15b0a3u, false); });
        return this->gp[eax];
    }
    std::uint32_t call_create_sound(std::uint32_t tag_datum) {
        this->push(0x15b0aeu, logic::kInvalidDatum);
        this->push(0x15b0b0u, tag_datum);
        this->push(0x15b0b1u, 0x15b0b6u);
        this->enter(logic::kCreateSoundTarget, [&](State &v) {
            route(v, logic::kCreateSoundTarget, 0x15b0b1u, false);
        });
        return this->gp[eax];
    }
    void add_ecx_2098(std::uint32_t sw) {
        this->gp[ecx] = this->flags.plus(sw, 0x2098u, 4);
    }
    void call_commit_sim_entity(std::uint32_t pc, std::uint32_t ret_pc) {
        this->push(pc, ret_pc);
        this->enter(logic::kCommitSimEntityTarget, [&](State &v) {
            route(v, logic::kCommitSimEntityTarget, pc, false);
        });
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
    std::uint32_t advance_edi_by_4(std::uint32_t ss) {
        this->gp[edi] = this->flags.plus(ss, 4u, 4);
        return this->gp[edi];
    }
    std::uint32_t prep_alloc_sim(std::uint32_t sw, std::uint32_t type_id, std::uint32_t pc0, std::uint32_t pc1) {
        this->push(pc0, type_id);
        this->gp[esi] = this->flags.plus(sw, 0x2098u, 4);
        this->push(pc1, this->gp[esi]);
        return this->gp[esi];
    }
    std::uint32_t call_alloc_sim(std::uint32_t pc, std::uint32_t ret_pc) {
        this->push(pc, ret_pc);
        this->enter(logic::kAllocSimEntityTarget, [&](State &v) {
            route(v, logic::kAllocSimEntityTarget, pc, false);
        });
        return this->gp[eax];
    }
    std::uint32_t scale_sim_index(std::uint32_t sim_id) {
        const std::uint32_t idx = this->flags.logic(sim_id & 0x3ffu, 4);
        this->gp[ecx] = idx + idx * 8u;
        return this->gp[ecx];
    }
    std::uint32_t zero_ebp() {
        this->gp[ebp] = this->flags.logic(0u, 4);
        return 0u;
    }
    std::uint32_t sext_bp_and_add_ecx_2098(std::uint32_t bp_val, std::uint32_t sw2) {
        const std::uint32_t se = std::uint32_t(std::int32_t(std::int16_t(bp_val & 0xffffu)));
        this->gp[edx] = se;
        this->gp[ecx] = this->flags.plus(sw2, 0x2098u, 4);
        return se;
    }
    std::uint32_t inc_ebp(std::uint32_t v) {
        this->gp[ebp] = this->flags.increment(v, 4, false);
        return this->gp[ebp];
    }
    bool lt_sixteen(std::uint32_t v) {
        this->flags.minus(v, 0x10u, 4);
        return this->flags.sf != this->flags.of;
    }
    void call_vtable_init(std::uint32_t fn) {
        this->push(0x15b1bdu, 0x15b1c0u);
        this->enter(fn, [&](State &v) { route(v, fn, 0x15b1bdu, false); });
    }
    void pop_callee_saved_and_tail() {
        this->gp[edi] = this->pop(0x15b1c0u);
        this->gp[esi] = this->pop(0x15b1c1u);
        this->gp[ebp] = this->pop(0x15b1c2u);
        this->at(0x15b1c3u);
        this->enter(logic::kUpdatePlayerCountFlagsTarget, [&](State &v) {
            route(v, logic::kUpdatePlayerCountFlagsTarget, 0x15b1c3u, true);
        });
    }

    void run() {
        Memory<Adapter> memory{*this};
        const auto outcome = logic::ctf_activation_initialize_engine_state::run(memory, *this);
        this->reached(unsigned(outcome));
    }
};

template<class State, class Reference, class Route>
bool bridge(State &s, Reference reference, Route route) {
    return run_owner(s, 0x15afb0u, 0x15b1c8u, reference_mode(), verify_mode(), coverage(), summary(), reference,
        [&](State &v, std::uint32_t *c, Trace<State> *t) { return Adapter<State, Route>(v, c, t, route); });
}
} // namespace halo2::native_ctf_activation_initialize_engine_state_detail
