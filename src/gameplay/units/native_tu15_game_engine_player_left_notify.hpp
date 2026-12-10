#pragma once
// Boundary adapter for game-engine player-left notification, 15A860
// (native_tu15_game_engine_player_left_notify_systems.hpp).
// ABI: ESI = player_handle -> notifies engine vtable, posts event, calls 19AE70, RET 0.
// HALO2_REFERENCE_GAME_ENGINE_PLAYER_LEFT_NOTIFY=1 restores the translated body.
// HALO2_VERIFY_GAME_ENGINE_PLAYER_LEFT_NOTIFY=1 records the native run and replays
// the unmodified translated body against it.
#include "gameplay/units/native_tu15_game_engine_player_left_notify_systems.hpp"
#include "gameplay/native_tu15_small_queries_common.hpp"
#include <bit>

namespace halo2::native_game_engine_player_left_notify_detail {
using native_object_tick_detail::Trace;
using namespace native_object_tick_detail::boundary;
using native_small_queries_detail::flag;
using native_small_queries_detail::VerifySummary;
using native_small_queries_detail::run_owner;
namespace logic = halo2::native_game_engine_player_left_notify;
using Access = logic::game_engine_player_left_notify::Access;
using Outcome = logic::game_engine_player_left_notify::Outcome;

inline bool reference_mode() { static const bool v = flag("HALO2_REFERENCE_GAME_ENGINE_PLAYER_LEFT_NOTIFY"); return v; }
inline bool verify_mode() { static const bool v = flag("HALO2_VERIFY_GAME_ENGINE_PLAYER_LEFT_NOTIFY"); return v; }
enum Branch : unsigned {
    no_game_engine,
    notified_no_object_clear,
    notified_with_pre_hook,
    notified_and_cleared_object,
    branch_count,
};
static_assert(unsigned(Outcome::notified_and_cleared_object) + 1u == Branch::branch_count);
inline std::atomic<std::uint64_t> &coverage() { static std::atomic<std::uint64_t> v{0}; return v; }
inline VerifySummary &summary() { static VerifySummary v{"Game engine player left notify"}; return v; }

inline constexpr std::uint32_t sites[]{
    0x15a864u, 0x15a86au, 0x15a870u, 0x15a87fu, 0x15a884u, 0x15a88au, 0x15a893u,
    0x15a89eu, 0x15a8a4u, 0x15a8abu, 0x15a8afu, 0x15a8b2u, 0x15a8b8u,
    0x15a8ccu, 0x15a8d0u, 0x15a8d8u, 0x15a8e0u, 0x15a8e4u, 0x15a8e8u, 0x15a8ecu, 0x15a8f4u, 0x15a8f9u,
    0x15a8fdu, 0x15a909u, 0x15a917u, 0x15a91cu, 0x15a922u, 0x15a930u,
};
static_assert(sizeof(sites) / sizeof(sites[0]) == unsigned(Access::player_object_handle_read) + 1u);

template<class State, class Route, class RemapChild> struct Adapter : Port<State> {
    Route &route;
    RemapChild &remap_child;
    Adapter(State &s, std::uint32_t *c, Trace<State> *t, Route &r, RemapChild &rc)
        : Port<State>(s, c, t, {}), route(r), remap_child(rc) {}

    std::uint32_t instruction(Access a, std::uint32_t) const { return sites[unsigned(a)]; }
    std::uint32_t esp_val() const { return this->gp[esp]; }
    std::uint32_t esi_val() const { return this->gp[esi]; }
    bool last_zf() const { return this->flags.zf; }

    void prologue(std::uint32_t frame) {
        this->gp[esp] = this->flags.minus(this->gp[esp], frame, 4);
        this->push(0x15a863u, this->gp[edi]);
    }
    bool is_nonzero32(std::uint32_t v) {
        this->flags.logic(v & v, 4);
        return !this->flags.zf;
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
        this->call_routed(route, 0x15a899u, 0x15a89eu, target);
    }
    void push_ebx_and_player() {
        this->push(0x15a8adu, this->gp[ebx]);
        this->push(0x15a8aeu, this->gp[esi]);
    }
    void call_vtable_on_left(std::uint32_t target) {
        this->call_routed(route, 0x15a8afu, 0x15a8b2u, target);
    }
    std::uint32_t compute_player_offset(std::uint32_t mask, std::uint32_t stride) {
        this->gp[ecx] = this->gp[esi];
        this->gp[ecx] = this->flags.logic(this->gp[ecx] & mask, 4);
        this->gp[ecx] = this->flags.product(this->gp[ecx], stride);
        this->gp[ebx] = this->flags.logic(this->gp[ebx] | 0xffffffffu, 4);
        return this->gp[ecx];
    }
    std::uint32_t sext_team_and_set_event_ptr(std::uint8_t team_raw, std::uint32_t ev) {
        this->gp[ecx] = std::uint32_t(std::int32_t(std::bit_cast<std::int8_t>(team_raw)));
        this->gp[edi] = ev;
        return this->gp[ecx];
    }
    void post_event_and_remap(std::uint32_t ev_target, std::uint32_t remap_target) {
        this->call_routed(route, 0x15a90du, 0x15a912u, ev_target);
        this->call(0x15a912u, 0x15a917u, remap_target, remap_child);
    }
    std::uint32_t sext_player_low16() {
        this->gp[ecx] = std::uint32_t(std::int32_t(std::bit_cast<std::int16_t>(std::uint16_t(this->gp[esi] & 0xffffu))));
        return this->gp[ecx];
    }
    bool is_invalid_handle(std::uint32_t h) {
        this->flags.minus(h, this->gp[ebx], 4);
        return this->flags.zf;
    }
    void clear_object_flag(std::uint32_t obj_h, std::uint32_t flag_val, std::uint32_t target) {
        this->push(0x15a938u, flag_val);
        this->push(0x15a93du, obj_h);
        this->call_routed(route, 0x15a93eu, 0x15a943u, target);
    }
    void finish_no_ebx(std::uint32_t frame) {
        this->gp[edi] = this->pop(0x15a944u);
        this->gp[esp] = this->flags.plus(this->gp[esp], frame, 4);
        this->ret(0x15a948u, 0u);
        this->publish(0x15a948u);
    }
    void finish_with_ebx(std::uint32_t frame) {
        this->gp[ebx] = this->pop(0x15a943u);
        finish_no_ebx(frame);
    }

    void loaded(Access a, std::uint32_t, std::uint32_t v) {
        using enum Access;
        switch (a) {
        case engine_globals_init_read: this->gp[edi] = v; break;
        case engine_type_init_read:
        case game_mode_ptr_read:
        case engine_vtable_ptr_read:
        case players_data_read:
        case engine_globals_post_read:
        case player_object_handle_read: this->gp[eax] = v; break;
        case engine_obj_init_read:
        case engine_obj_vcall_read:
        case engine_obj_post_read: this->gp[ecx] = v; break;
        case game_mode_flags_read: this->gp[ecx] = (this->gp[ecx] & ~0xffu) | (v & 0xffu); break;
        case engine_type_vcall_read:
        case players_table_read:
        case engine_type_post_read: this->gp[edx] = v; break;
        default: break;
        }
    }
    void stored(Access, std::uint32_t, std::uint32_t) {}

    void run() {
        Memory<Adapter> memory{*this};
        const auto outcome = logic::game_engine_player_left_notify::run(memory, *this);
        this->reached(unsigned(outcome));
    }
};

template<class State, class Reference, class Route, class RemapChild>
bool bridge(State &s, Reference reference, Route route, RemapChild remap_child) {
    return run_owner(s, 0x15a860u, 0x15a948u, reference_mode(), verify_mode(), coverage(), summary(), reference,
        [&](State &v, std::uint32_t *c, Trace<State> *t) {
            return Adapter<State, Route, RemapChild>(v, c, t, route, remap_child);
        });
}
} // namespace halo2::native_game_engine_player_left_notify_detail
