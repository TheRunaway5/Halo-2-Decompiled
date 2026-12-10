#pragma once
// Boundary adapter for teleporter blocked HUD message dispatch, 1A6530
// (native_tu15_teleporter_blocked_hud_message_systems.hpp).
// ABI: EAX = player_handle -> RET 0.
// HALO2_REFERENCE_TELEPORTER_BLOCKED_HUD_MESSAGE=1 restores the translated body.
// HALO2_VERIFY_TELEPORTER_BLOCKED_HUD_MESSAGE=1 records the native run and replays
// the unmodified translated body against it.
#include "gameplay/world/native_tu15_teleporter_blocked_hud_message_systems.hpp"
#include "gameplay/native_tu15_small_queries_common.hpp"
#include <bit>

namespace halo2::native_teleporter_blocked_hud_message_detail {
using native_object_tick_detail::Trace;
using namespace native_object_tick_detail::boundary;
using native_small_queries_detail::flag;
using native_small_queries_detail::VerifySummary;
using native_small_queries_detail::run_owner;
namespace logic = halo2::native_teleporter_blocked_hud_message;
using Access = logic::teleporter_blocked_hud_message::Access;
using Outcome = logic::teleporter_blocked_hud_message::Outcome;

inline bool reference_mode() { static const bool v = flag("HALO2_REFERENCE_TELEPORTER_BLOCKED_HUD_MESSAGE"); return v; }
inline bool verify_mode() { static const bool v = flag("HALO2_VERIFY_TELEPORTER_BLOCKED_HUD_MESSAGE"); return v; }
enum Branch : unsigned {
    no_mp_info,
    no_hud_globals,
    invalid_hud_string_tag,
    localized_and_sent,
    branch_count,
};
static_assert(unsigned(Outcome::localized_and_sent) + 1u == Branch::branch_count);
inline std::atomic<std::uint64_t> &coverage() { static std::atomic<std::uint64_t> v{0}; return v; }
inline VerifySummary &summary() { static VerifySummary v{"Teleporter blocked HUD message"}; return v; }

inline constexpr std::uint32_t sites[]{
    0x1a6536u, // players_table_read
    0x1a6548u, // players_data_read
    0x1a655cu, // buf_head_zero_write
    0x1a656au, // game_globals_read
    0x1a656fu, // tag_instances_read
    0x1a6575u, // buf_tail_zero_write
    0x1a657fu, // matg_datum_read
    0x1a658eu, // matg_def_read
    0x1a6592u, // mp_info_count_read
    0x1a659cu, // mp_info_ptr_read
    0x1a659fu, // mp_runtime_ptr_read
    0x1a65a5u, // hud_globals_read
    0x1a65adu, // blocked_string_id_read
    0x1a65b3u, // buf_reset_zero_write
    0x1a65bcu, // hud_string_tag_read
    0x1a65d7u, // player_user_index_read
};
static_assert(sizeof(sites) / sizeof(sites[0]) == unsigned(Access::player_user_index_read) + 1u);

template<class State, class Route> struct Adapter : Port<State> {
    Route &route;
    Adapter(State &s, std::uint32_t *c, Trace<State> *t, Route &r) : Port<State>(s, c, t, {}), route(r) {}

    std::uint32_t instruction(Access a, std::uint32_t) const { return sites[unsigned(a)]; }
    std::uint32_t esp_off(std::uint32_t d) const { return this->gp[esp] + d; }

    void alloc_frame(std::uint32_t bytes) { this->gp[esp] = this->flags.minus(this->gp[esp], bytes, 4); }
    std::uint32_t compute_player_offset(std::uint32_t mask, std::uint32_t stride) {
        std::uint32_t idx = this->flags.logic(this->gp[eax] & mask, 4);
        this->gp[eax] = this->flags.product(idx, stride);
        return this->gp[eax];
    }
    void push_ebx() { this->push(0x1a6547u, this->gp[ebx]); }
    std::uint32_t prepare_format_call(std::uint32_t pdata, std::uint32_t off, std::uint32_t cap, std::uint32_t fmt_global) {
        this->push(0x1a654bu, cap);
        this->gp[edx] = this->gp[esp] + 8u;
        this->gp[eax] = this->flags.plus(off, pdata, 4);
        this->push(0x1a6556u, fmt_global);
        this->push(0x1a655bu, this->gp[edx]);
        return this->gp[eax];
    }
    void set_ebx_and_call_format(std::uint32_t player, std::uint32_t target) {
        this->gp[ebx] = player;
        this->call_routed(route, 0x1a6565u, 0x1a656au, target);
    }
    std::uint32_t compute_tag_offset(std::uint32_t datum, std::uint32_t mask, std::uint32_t shift) {
        std::uint32_t idx = this->flags.logic(datum & mask, 4);
        this->gp[ecx] = this->flags.shift(idx, shift, 4);
        return this->gp[ecx];
    }
    void pop_cdecl_format_args() { this->gp[esp] = this->flags.plus(this->gp[esp], 0xcu, 4); }
    bool is_nonzero(std::uint32_t v) {
        this->flags.logic(v & v, 4);
        return !this->flags.zf;
    }
    bool test_hud_globals(std::uint32_t hud_g) {
        this->flags.logic(hud_g & hud_g, 4);
        return !this->flags.zf;
    }
    void push_edi() { this->push(0x1a65acu, this->gp[edi]); }
    bool is_invalid_tag(std::uint32_t tag, std::uint32_t invalid) {
        this->flags.minus(tag, invalid, 4);
        return this->flags.zf;
    }
    void call_string_lookup(std::uint32_t target) {
        this->gp[edx] = this->gp[esp] + 8u;
        this->push(0x1a65cbu, this->gp[edx]);
        this->call_routed(route, 0x1a65ccu, 0x1a65d1u, target);
    }
    void pop_edi() { this->gp[edi] = this->pop(0x1a65d1u); }
    void push_buf_for_hud_send() {
        this->gp[eax] = this->gp[esp] + 4u;
        this->push(0x1a65d6u, this->gp[eax]);
    }
    void call_hud_message(std::uint16_t user_idx, std::uint32_t target) {
        this->gp[eax] = std::uint32_t(std::int32_t(std::bit_cast<std::int16_t>(user_idx)));
        this->call_routed(route, 0x1a65dbu, 0x1a65e0u, target);
    }
    void finish(std::uint32_t bytes) {
        this->gp[ebx] = this->pop(0x1a65e0u);
        this->gp[esp] = this->flags.plus(this->gp[esp], bytes, 4);
        this->ret(0x1a65e7u, 0u);
        this->publish(0x1a65e7u);
    }

    void loaded(Access a, std::uint32_t, std::uint32_t value) {
        using enum Access;
        if (a == players_table_read || a == matg_datum_read || a == mp_info_count_read || a == mp_runtime_ptr_read)
            this->gp[ecx] = value;
        else if (a == players_data_read)
            this->gp[ebx] = value;
        else if (a == game_globals_read || a == matg_def_read || a == mp_info_ptr_read ||
                 a == hud_globals_read || a == hud_string_tag_read)
            this->gp[eax] = value;
        else if (a == tag_instances_read)
            this->gp[edx] = value;
        else if (a == blocked_string_id_read)
            this->gp[edi] = value;
        else if (a == player_user_index_read)
            this->gp[eax] = std::uint32_t(std::int32_t(std::bit_cast<std::int16_t>(std::uint16_t(value))));
    }
    void stored(Access, std::uint32_t, std::uint32_t) {}

    void run() {
        Memory<Adapter> memory{*this};
        const auto outcome = logic::teleporter_blocked_hud_message::run(memory, *this);
        this->reached(unsigned(outcome));
    }
};

template<class State, class Reference, class Route>
bool bridge(State &s, Reference reference, Route route) {
    return run_owner(s, 0x1a6530u, 0x1a65e7u, reference_mode(), verify_mode(), coverage(), summary(), reference,
        [&](State &v, std::uint32_t *c, Trace<State> *t) { return Adapter<State, Route>(v, c, t, route); });
}
} // namespace halo2::native_teleporter_blocked_hud_message_detail
