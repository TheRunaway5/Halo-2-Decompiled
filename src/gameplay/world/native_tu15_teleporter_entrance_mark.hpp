#pragma once
// Boundary adapter for teleporter entrance proximity mark, 1A6930
// (native_tu15_teleporter_entrance_mark_systems.hpp).
// ABI: EAX = teleporter_pair_ptr -> RET 0.
// HALO2_REFERENCE_TELEPORTER_ENTRANCE_MARK=1 restores the translated body.
// HALO2_VERIFY_TELEPORTER_ENTRANCE_MARK=1 records the native run and replays
// the unmodified translated body against it.
#include "physics/runtime/native_tu15_frame_object_position.hpp"
#include "physics/runtime/native_tu15_frame_player_walk.hpp"
#include "gameplay/world/native_tu15_teleporter_entrance_mark_systems.hpp"
#include "gameplay/native_tu15_small_queries_common.hpp"
#include <bit>
#include <xmmintrin.h>

namespace halo2::native_teleporter_entrance_mark_detail {
using native_object_tick_detail::Trace;
using namespace native_object_tick_detail::boundary;
using native_small_queries_detail::flag;
using native_small_queries_detail::VerifySummary;
using native_small_queries_detail::run_owner;
namespace logic = halo2::native_teleporter_entrance_mark;
using Access = logic::teleporter_entrance_mark::Access;
using Outcome = logic::teleporter_entrance_mark::Outcome;

inline bool reference_mode() { static const bool v = flag("HALO2_REFERENCE_TELEPORTER_ENTRANCE_MARK"); return v; }
inline bool verify_mode() { static const bool v = flag("HALO2_VERIFY_TELEPORTER_ENTRANCE_MARK"); return v; }
enum Branch : unsigned {
    cooldown_active,
    no_players,
    scanned_none_marked,
    scanned_and_marked,
    branch_count,
};
static_assert(unsigned(Outcome::scanned_and_marked) + 1u == Branch::branch_count);
inline std::atomic<std::uint64_t> &coverage() { static std::atomic<std::uint64_t> v{0}; return v; }
inline VerifySummary &summary() { static VerifySummary v{"Teleporter entrance mark"}; return v; }

inline __m128 scalar(std::uint32_t bits) { return _mm_set_ss(std::bit_cast<float>(bits)); }

inline constexpr std::uint32_t sites[]{
    0x1a6930u, // cooldown_read
    0x1a693eu, // entrance_flag_idx_read
    0x1a6940u, // scenario_ptr_read
    0x1a6946u, // netgame_flags_read
    0x1a694fu, // flag_pos_y_read
    0x1a6955u, // flag_pos_x_read
    0x1a6957u, // local_pos_x_write
    0x1a695au, // flag_pos_z_read
    0x1a695du, // players_table_read
    0x1a6962u, // iter_table_write
    0x1a696eu, // local_pos_y_write
    0x1a6972u, // local_pos_z_write
    0x1a6976u, // iter_slot_init_write
    0x1a697au, // iter_handle_init_write
    0x1a698bu, // local_pos_z_reload_read
    0x1a6991u, // local_pos_y_reload_read
    0x1a6997u, // local_pos_x_reload_read
    0x1a699fu, // object_table_read
    0x1a69b0u, // iter_player_ptr_read
    0x1a69b4u, // player_unit_handle_read
    0x1a69c2u, // object_data_read
    0x1a69c5u, // center_x_read
    0x1a69cbu, // center_y_read
    0x1a69d1u, // center_z_read
    0x1a69e0u, // object_ptr_read
    0x1a69e4u, // parent_handle_read
    0x1a6a13u, // radius_sq_read
    0x1a6a20u, // player_flags_read
    0x1a6a20u, // player_flags_write
};
static_assert(sizeof(sites) / sizeof(sites[0]) == unsigned(Access::player_flags_write) + 1u);

template<class State, class Route> struct Adapter : Port<State> {
    Route &route;
    Adapter(State &s, std::uint32_t *c, Trace<State> *t, Route &r) : Port<State>(s, c, t, {}), route(r) {}

    std::uint32_t instruction(Access a, std::uint32_t) const { return sites[unsigned(a)]; }
    std::uint32_t esp_off(std::uint32_t d) const { return this->gp[esp] + d; }
    std::uint32_t eax_val() const { return this->gp[eax]; }

    void alloc_frame(std::uint32_t bytes) { this->gp[esp] = this->flags.minus(this->gp[esp], bytes, 4); }
    bool is_nonzero(std::uint32_t v) {
        this->flags.logic(v & v, 4);
        return !this->flags.zf;
    }
    std::uint32_t shift_flag_index(std::uint32_t idx, std::uint32_t shift) {
        this->gp[eax] = this->flags.shift(idx, shift, 4);
        return this->gp[eax];
    }
    std::uint32_t add_flag_ptr(std::uint32_t off, std::uint32_t base) {
        this->gp[eax] = this->flags.plus(off, base, 4);
        return this->gp[eax];
    }
    void set_minus_one_and_push_esi() {
        this->gp[eax] = this->flags.logic(this->gp[eax] | 0xffffffffu, 4);
        this->push(0x1a6969u, this->gp[esi]);
        this->gp[esi] = this->gp[esp] + 0x10u;
    }
    bool call_iter_first(std::uint32_t target) {
        if (!native_frame_player_walk::advance(*this, 0x1a697eu, target))
            this->call_routed(route, 0x1a697eu, 0x1a6983u, target);
        const std::uint8_t al = std::uint8_t(this->gp[eax] & 0xffu);
        this->flags.logic(al & al, 1);
        return !this->flags.zf;
    }
    void load_entrance_pos_xmms(std::uint32_t z, std::uint32_t y, std::uint32_t x) {
        this->s.xmm[5] = scalar(z);
        this->s.xmm[6] = scalar(y);
        this->s.xmm[7] = scalar(x);
    }
    void push_ebx_ebp() {
        this->push(0x1a699du, this->gp[ebx]);
        this->push(0x1a699eu, this->gp[ebp]);
    }
    void push_edi() { this->push(0x1a69a5u, this->gp[edi]); }
    void call_object_center(std::uint32_t unit_h, std::uint32_t target) {
        this->gp[esi] = this->gp[esp] + 0x10u;
        this->gp[eax] = unit_h;
        if (target != 0xbbe00u ||
            !native_frame_object_position::transfer_port(*this, 0x1a69bdu, 0x1a69c2u, this->gp[eax], this->gp[esi]))
            this->call_routed(route, 0x1a69bdu, 0x1a69c2u, target);
    }
    std::uint32_t load_center_and_obj_offset(std::uint32_t cx, std::uint32_t cy, std::uint32_t cz, std::uint32_t unit_h, std::uint32_t mask) {
        this->s.xmm[0] = scalar(cx);
        this->s.xmm[1] = scalar(cy);
        this->s.xmm[2] = scalar(cz);
        this->gp[edi] = this->flags.logic(unit_h & mask, 4);
        this->gp[ecx] = this->gp[edi] + this->gp[edi] * 2u;
        return this->gp[ecx] * 4u;
    }
    bool diff_and_is_unmounted(std::uint32_t parent_h, std::uint32_t invalid) {
        this->flags.minus(parent_h, invalid, 4);
        this->s.xmm[0] = _mm_sub_ss(this->s.xmm[0], this->s.xmm[7]);
        this->s.xmm[1] = _mm_sub_ss(this->s.xmm[1], this->s.xmm[6]);
        this->s.xmm[2] = _mm_sub_ss(this->s.xmm[2], this->s.xmm[5]);
        return this->flags.zf;
    }
    void compute_dist_sq() {
        this->s.xmm[3] = _mm_mul_ss(this->s.xmm[2], this->s.xmm[2]);
        this->s.xmm[2] = _mm_mul_ss(this->s.xmm[0], this->s.xmm[0]);
        this->s.xmm[0] = _mm_mul_ss(this->s.xmm[1], this->s.xmm[1]);
        this->s.xmm[3] = _mm_add_ss(this->s.xmm[3], this->s.xmm[2]);
        this->s.xmm[3] = _mm_add_ss(this->s.xmm[3], this->s.xmm[0]);
    }
    bool is_within_radius(std::uint32_t rsq) {
        this->s.xmm[0] = scalar(rsq);
        this->flags.scalar_compare(this->s.xmm[0], this->s.xmm[3], false);
        return !this->flags.cf && !this->flags.zf;
    }
    std::uint8_t or_flag(std::uint8_t cur, std::uint8_t bit) {
        return std::uint8_t(this->flags.logic(cur | bit, 1));
    }
    bool call_iter_next(std::uint32_t target) {
        this->gp[esi] = this->gp[esp] + 0x1cu;
        if (!native_frame_player_walk::advance(*this, 0x1a6a28u, target))
            this->call_routed(route, 0x1a6a28u, 0x1a6a2du, target);
        const std::uint8_t al = std::uint8_t(this->gp[eax] & 0xffu);
        this->flags.logic(al & al, 1);
        return !this->flags.zf;
    }
    void finish_early(std::uint32_t bytes) {
        this->gp[esp] = this->flags.plus(this->gp[esp], bytes, 4);
        this->ret(0x1a6a3cu, 0u);
        this->publish(0x1a6a3cu);
    }
    void finish_esi(std::uint32_t bytes) {
        this->gp[esi] = this->pop(0x1a6a38u);
        finish_early(bytes);
    }
    void finish_all(std::uint32_t bytes) {
        this->gp[edi] = this->pop(0x1a6a35u);
        this->gp[ebp] = this->pop(0x1a6a36u);
        this->gp[ebx] = this->pop(0x1a6a37u);
        finish_esi(bytes);
    }

    void loaded(Access a, std::uint32_t, std::uint32_t value) {
        using enum Access;
        if (a == cooldown_read || a == scenario_ptr_read || a == flag_pos_y_read)
            this->gp[ecx] = value;
        else if (a == entrance_flag_idx_read || a == players_table_read || a == object_ptr_read)
            this->gp[eax] = value;
        else if (a == netgame_flags_read || a == flag_pos_x_read || a == flag_pos_z_read || a == object_data_read)
            this->gp[edx] = value;
        else if (a == object_table_read)
            this->gp[ebp] = value;
        else if (a == iter_player_ptr_read)
            this->gp[ebx] = value;
        else if (a == player_unit_handle_read)
            this->gp[edi] = value;
    }
    void stored(Access, std::uint32_t, std::uint32_t) {}

    void run() {
        Memory<Adapter> memory{*this};
        const auto outcome = logic::teleporter_entrance_mark::run(memory, *this);
        this->reached(unsigned(outcome));
    }
};

template<class State, class Reference, class Route>
bool bridge(State &s, Reference reference, Route route) {
    return run_owner(s, 0x1a6930u, 0x1a6a3cu, reference_mode(), verify_mode(), coverage(), summary(), reference,
        [&](State &v, std::uint32_t *c, Trace<State> *t) { return Adapter<State, Route>(v, c, t, route); });
}
} // namespace halo2::native_teleporter_entrance_mark_detail
