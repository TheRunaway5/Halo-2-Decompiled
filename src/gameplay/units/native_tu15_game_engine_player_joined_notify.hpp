#pragma once
// Boundary adapter for game-engine player-joined notification, 15A950
// (native_tu15_game_engine_player_joined_notify_systems.hpp).
// ABI: EAX = player_handle -> notifies engine vtable, posts event, calls 19AE70, updates stats, RET 0.
// HALO2_REFERENCE_GAME_ENGINE_PLAYER_JOINED_NOTIFY=1 restores the translated body.
// HALO2_VERIFY_GAME_ENGINE_PLAYER_JOINED_NOTIFY=1 records the native run and replays
// the unmodified translated body against it.
#include "gameplay/units/native_tu15_game_engine_player_joined_notify_systems.hpp"
#include "gameplay/native_tu15_small_queries_common.hpp"
#include <bit>

namespace halo2::native_game_engine_player_joined_notify_detail {
using native_object_tick_detail::Trace;
using namespace native_object_tick_detail::boundary;
using native_small_queries_detail::flag;
using native_small_queries_detail::VerifySummary;
using native_small_queries_detail::run_owner;
namespace logic = halo2::native_game_engine_player_joined_notify;
using Access = logic::game_engine_player_joined_notify::Access;
using Outcome = logic::game_engine_player_joined_notify::Outcome;

inline bool reference_mode() { static const bool v = flag("HALO2_REFERENCE_GAME_ENGINE_PLAYER_JOINED_NOTIFY"); return v; }
inline bool verify_mode() { static const bool v = flag("HALO2_VERIFY_GAME_ENGINE_PLAYER_JOINED_NOTIFY"); return v; }
enum Branch : unsigned {
    no_game_engine,
    notified_sp_no_stats,
    notified_mp_no_stats,
    notified_stats_primary_round,
    notified_stats_secondary_round,
    notified_stats_clamped_one,
    branch_count,
};
static_assert(unsigned(Outcome::notified_stats_clamped_one) + 1u == Branch::branch_count);
inline std::atomic<std::uint64_t> &coverage() { static std::atomic<std::uint64_t> v{0}; return v; }
inline VerifySummary &summary() { static VerifySummary v{"Game engine player joined notify"}; return v; }

inline constexpr std::uint32_t sites[]{
    0x15a954u, 0x15a95du, 0x15a963u, 0x15a972u, 0x15a977u, 0x15a988u, 0x15a991u,
    0x15a99cu, 0x15a9a2u, 0x15a9a9u, 0x15a9acu, 0x15a9afu,
    0x15a9c2u, 0x15a9c6u, 0x15a9cau, 0x15a9cdu,
    0x15a9d3u, 0x15a9d7u, 0x15a9dfu, 0x15a9e3u, 0x15a9e7u, 0x15a9ebu, 0x15a9f0u,
    0x15a9f4u, 0x15a9fcu, 0x15aa00u,
    0x15aa1du, 0x15aa26u, 0x15aa31u, 0x15aa38u, 0x15aa60u,
};
static_assert(sizeof(sites) / sizeof(sites[0]) == unsigned(Access::stat_word_read) + 1u);

template<class State, class Route, class RemapChild> struct Adapter : Port<State> {
    Route &route;
    RemapChild &remap_child;
    Adapter(State &s, std::uint32_t *c, Trace<State> *t, Route &r, RemapChild &rc)
        : Port<State>(s, c, t, {}), route(r), remap_child(rc) {}

    std::uint32_t instruction(Access a, std::uint32_t) const { return sites[unsigned(a)]; }
    std::uint32_t esp_val() const { return this->gp[esp]; }
    bool last_zf() const { return this->flags.zf; }

    void prologue_push_ebp(std::uint32_t frame) {
        this->gp[esp] = this->flags.minus(this->gp[esp], frame, 4);
        this->push(0x15a953u, this->gp[ebp]);
    }
    std::uint32_t push_edi_save_handle() {
        this->push(0x15a95au, this->gp[edi]);
        this->gp[edi] = this->gp[eax];
        return this->gp[edi];
    }
    bool is_nonzero32(std::uint32_t v) {
        this->flags.logic(v & v, 4);
        return !this->flags.zf;
    }
    bool is_nonzero8(std::uint8_t v) {
        this->flags.logic(v & v, 1);
        return !this->flags.zf;
    }
    std::uint32_t push_esi_mask_index(std::uint32_t handle, std::uint32_t mask) {
        this->push(0x15a97au, this->gp[esi]);
        this->gp[esi] = handle;
        this->gp[esi] = this->flags.logic(this->gp[esi] & mask, 4);
        return this->gp[esi];
    }
    bool is_equal8(std::uint8_t a, std::uint8_t b) {
        this->flags.minus(a, b, 1);
        return this->flags.zf;
    }
    std::uint8_t mask_mode_flag(std::uint8_t fl, std::uint8_t mask) {
        const std::uint8_t m = std::uint8_t(this->flags.logic(fl & mask, 1) & 0xffu);
        this->gp[ecx] = (this->gp[ecx] & ~0xffu) | m;
        return m;
    }
    void call_pre_engine_hook(std::uint32_t target) {
        this->call_routed(route, 0x15a997u, 0x15a99cu, target);
    }
    void push_handle_for_vcall(std::uint32_t handle) {
        this->push(0x15a9abu, handle);
    }
    void call_vtable_on_joined(std::uint32_t target) {
        this->call_routed(route, 0x15a9acu, 0x15a9afu, target);
    }
    std::uint32_t prepare_event_init(std::uint32_t pidx, std::uint32_t stride) {
        this->gp[ecx] = pidx;
        this->gp[ecx] = this->flags.product(this->gp[ecx], stride);
        this->gp[eax] = this->flags.logic(this->gp[eax] ^ this->gp[eax], 4);
        this->gp[ebp] = this->flags.logic(this->gp[ebp] | 0xffffffffu, 4);
        return this->gp[ecx];
    }
    std::uint32_t sext_team(std::uint8_t team_raw) {
        this->gp[ecx] = std::uint32_t(std::int32_t(std::bit_cast<std::int8_t>(team_raw)));
        return this->gp[ecx];
    }
    void dispatch_joined_events(std::uint32_t ev, std::uint32_t audio_target, std::uint32_t post_target) {
        this->gp[edx] = ev;
        this->call_routed(route, 0x15aa0au, 0x15aa0fu, audio_target);
        this->gp[edi] = ev;
        this->call_routed(route, 0x15aa13u, 0x15aa18u, post_target);
    }
    void call_departure_remap(std::uint32_t target) {
        this->call(0x15aa18u, 0x15aa1du, target, remap_child);
    }
    bool compare_index_invalid(std::uint32_t pidx) {
        this->flags.minus(pidx, this->gp[ebp], 4);
        return this->flags.zf;
    }
    std::uint32_t compute_stat_entry_addr(std::uint32_t pidx, std::uint32_t stride, std::uint32_t base) {
        this->gp[esi] = this->flags.product(pidx, stride);
        this->gp[esi] = this->flags.plus(this->gp[esi], base, 4);
        return this->gp[esi];
    }
    bool is_signed_gt_one(std::uint32_t v) {
        this->flags.minus(v, 1u, 4);
        return !this->flags.zf && (this->flags.sf == this->flags.of);
    }
    bool select_secondary_or_one(std::uint32_t sec) {
        this->flags.minus(sec, 1u, 4);
        this->gp[eax] = sec;
        if (this->flags.sf != this->flags.of) return true;
        this->gp[eax] = 1u;
        return false;
    }
    void zero_ecx() {
        this->gp[ecx] = this->flags.logic(this->gp[ecx] ^ this->gp[ecx], 4);
    }
    void apply_low15_xor_rmw(std::uint32_t addr, std::uint16_t cur_word, std::uint32_t low15_mask) {
        const std::uint16_t x16 = std::uint16_t(this->flags.logic(cur_word ^ (this->gp[eax] & 0xffffu), 2) & 0xffffu);
        this->gp[ecx] = (this->gp[ecx] & ~0xffffu) | x16;
        this->gp[ecx] = this->flags.logic(this->gp[ecx] & low15_mask, 4);
        this->at(0x15aa6cu);
        const std::uint32_t oldv = this->read(0x15aa6cu, addr, 2);
        const std::uint32_t newv = this->flags.logic((oldv & 0xffffu) ^ (this->gp[ecx] & 0xffffu), 2);
        this->store(0x15aa6cu, addr, 2, newv);
    }
    void finish_no_esi(std::uint32_t frame) {
        this->gp[edi] = this->pop(0x15aa70u);
        this->gp[ebp] = this->pop(0x15aa71u);
        this->gp[esp] = this->flags.plus(this->gp[esp], frame, 4);
        this->ret(0x15aa75u, 0u);
        this->publish(0x15aa75u);
    }
    void finish_with_esi(std::uint32_t frame) {
        this->gp[esi] = this->pop(0x15aa6fu);
        finish_no_esi(frame);
    }

    void loaded(Access a, std::uint32_t, std::uint32_t v) {
        using enum Access;
        switch (a) {
        case engine_globals_init_read: this->gp[ebp] = v; break;
        case engine_type_init_read:
        case game_mode_ptr_init_read:
        case engine_vtable_ptr_read:
        case players_data_read:
        case primary_round_read: this->gp[eax] = v; break;
        case engine_obj_init_read:
        case engine_obj_vcall_read:
        case secondary_round_read: this->gp[ecx] = v; break;
        case game_mode_init_read:
        case game_mode_flags_read: this->gp[ecx] = (this->gp[ecx] & ~0xffu) | (v & 0xffu); break;
        case engine_type_vcall_read:
        case players_table_read:
        case game_mode_ptr_event_read: this->gp[edx] = v; break;
        case stats_active_read:
        case stats_locked_read: this->gp[eax] = (this->gp[eax] & ~0xffu) | (v & 0xffu); break;
        case stat_word_read: this->gp[ecx] = (this->gp[ecx] & ~0xffffu) | (v & 0xffffu); break;
        default: break;
        }
    }
    void stored(Access, std::uint32_t, std::uint32_t) {}

    void run() {
        Memory<Adapter> memory{*this};
        const auto outcome = logic::game_engine_player_joined_notify::run(memory, *this);
        this->reached(unsigned(outcome));
    }
};

template<class State, class Reference, class Route, class RemapChild>
bool bridge(State &s, Reference reference, Route route, RemapChild remap_child) {
    return run_owner(s, 0x15a950u, 0x15aa75u, reference_mode(), verify_mode(), coverage(), summary(), reference,
        [&](State &v, std::uint32_t *c, Trace<State> *t) {
            return Adapter<State, Route, RemapChild>(v, c, t, route, remap_child);
        });
}
} // namespace halo2::native_game_engine_player_joined_notify_detail
