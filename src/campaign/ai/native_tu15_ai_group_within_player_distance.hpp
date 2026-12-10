#pragma once
// Boundary adapter for AI group within-player-distance check, 2802F0
// (native_tu15_ai_group_within_player_distance_systems.hpp).
// ABI: XMM3 = max_distance (+ group context in regs for 0x27CAA0) -> AL = within (RET 0).
// HALO2_REFERENCE_AI_GROUP_WITHIN_PLAYER_DISTANCE=1 restores the translated body.
// HALO2_VERIFY_AI_GROUP_WITHIN_PLAYER_DISTANCE=1 records the native run and replays
// the unmodified translated body against it.
#include "campaign/ai/native_tu15_ai_group_within_player_distance_systems.hpp"
#include "gameplay/native_tu15_small_queries_common.hpp"
#include <bit>
#include <xmmintrin.h>

namespace halo2::native_ai_group_within_player_distance_detail {
using native_object_tick_detail::Trace;
using namespace native_object_tick_detail::boundary;
using native_small_queries_detail::flag;
using native_small_queries_detail::VerifySummary;
using native_small_queries_detail::run_owner;
namespace logic = halo2::native_ai_group_within_player_distance;
using Access = logic::ai_group_within_player_distance::Access;
using Outcome = logic::ai_group_within_player_distance::Outcome;

inline bool reference_mode() { static const bool v = flag("HALO2_REFERENCE_AI_GROUP_WITHIN_PLAYER_DISTANCE"); return v; }
inline bool verify_mode() { static const bool v = flag("HALO2_VERIFY_AI_GROUP_WITHIN_PLAYER_DISTANCE"); return v; }
enum Branch : unsigned {
    no_actors,
    none_within_distance_empty_players,
    none_within_distance_far_or_no_unit,
    within_distance,
    branch_count,
};
static_assert(unsigned(Outcome::within_distance) + 1u == Branch::branch_count);
inline std::atomic<std::uint64_t> &coverage() { static std::atomic<std::uint64_t> v{0}; return v; }
inline VerifySummary &summary() { static VerifySummary v{"AI group within player distance"}; return v; }

inline __m128 scalar(std::uint32_t bits) { return _mm_set_ss(std::bit_cast<float>(bits)); }

inline constexpr std::uint32_t sites[]{
    0x280312u, // players_table_read
    0x280326u, // players_count_read
    0x28032du, // players_bitset_ptr_read
    0x280341u, // players_bitset_word_read
    0x280367u, // players_stride_read
    0x28036au, // players_data_read
    0x280374u, // player_unit_handle_read
    0x28037cu, // obj_table_ptr_read
    0x280382u, // obj_table_data_read
    0x28038eu, // obj_header_ptr_read
    0x280392u, // obj_pos_z_read
    0x280397u, // actor_pos_z_read
    0x28039fu, // obj_pos_x_read
    0x2803a4u, // actor_pos_x_read
    0x2803acu, // obj_pos_y_read
    0x2803b1u, // actor_pos_y_read
};
static_assert(sizeof(sites) / sizeof(sites[0]) == unsigned(Access::actor_pos_y_read) + 1u);

template<class State, class Route> struct Adapter : Port<State> {
    Route route;
    Adapter(State &s, std::uint32_t *c, Trace<State> *t, Route r)
        : Port<State>(s, c, t, {}), route(r) {}

    std::uint32_t instruction(Access a, std::uint32_t) const { return sites[unsigned(a)]; }
    std::uint32_t eax_reg() const { return this->gp[eax]; }
    bool was_zero_flag() const { return this->flags.zf; }

    void prologue_and_init_iterator(std::uint32_t init_target, std::uint32_t next_target) {
        this->gp[esp] = this->flags.minus(this->gp[esp], logic::stack_frame_bytes, 4);
        this->push(0x2802f3u, this->gp[ebx]);
        this->push(0x2802f4u, this->gp[esi]);
        this->gp[esi] = this->gp[esp] + 0x8u;
        this->s.xmm[3] = _mm_mul_ss(this->s.xmm[3], this->s.xmm[3]);
        const std::uint32_t bl = this->gp[ebx] & 0xffu;
        const std::uint32_t zero_bl = this->flags.logic(bl ^ bl, 1);
        this->gp[ebx] = (this->gp[ebx] & ~0xffu) | (zero_bl & 0xffu);
        this->call_routed(route, 0x2802ffu, 0x280304u, init_target);
        this->call_routed(route, 0x280304u, 0x280309u, next_target);
    }

    bool is_null_actor(std::uint32_t actor_ptr) {
        this->flags.logic(actor_ptr & actor_ptr, 4);
        return this->flags.zf;
    }

    void finish_no_actors() {
        this->gp[esi] = this->pop(0x2803ecu);
        this->gp[eax] = (this->gp[eax] & ~0xffu) | (this->gp[ebx] & 0xffu);
        this->gp[ebx] = this->pop(0x2803efu);
        this->gp[esp] = this->flags.plus(this->gp[esp], logic::stack_frame_bytes, 4);
        this->ret(0x2803f3u, 0u);
        this->publish(0x2803f3u);
    }

    void push_ebp() { this->push(0x280311u, this->gp[ebp]); }
    void push_edi() { this->push(0x280318u, this->gp[edi]); }

    std::uint32_t init_player_index() {
        this->gp[edx] = this->flags.logic(this->gp[edx] | logic::invalid_handle, 4);
        return this->gp[edx];
    }

    bool increment_player_index_nonneg(std::uint32_t &player_idx) {
        player_idx = this->flags.increment(player_idx, 4, false);
        this->gp[edx] = player_idx;
        return !this->flags.sf;
    }

    bool is_player_in_range(std::uint32_t player_idx, std::uint32_t count) {
        this->flags.minus(player_idx, count, 4);
        return this->flags.sf != this->flags.of;
    }

    std::uint32_t compute_bitset_word_and_mask(std::uint32_t player_idx) {
        const std::uint32_t bit = this->flags.logic(player_idx & 0x1fu, 4);
        this->gp[ebx] = this->flags.shift(1u, bit & 0xffu, 4);
        const std::uint32_t word_idx = this->flags.right(player_idx, 5u, 4, true);
        this->gp[ecx] = word_idx;
        return word_idx * 4u;
    }

    bool test_bitset_word(std::uint32_t word) {
        this->flags.logic(word & this->gp[ebx], 4);
        return !this->flags.zf;
    }

    bool advance_bitset_index(std::uint32_t &player_idx, std::uint32_t count) {
        player_idx = this->flags.increment(player_idx, 4, false);
        this->gp[edx] = player_idx;
        this->flags.minus(player_idx, count, 4);
        return this->flags.sf != this->flags.of;
    }

    bool is_invalid_handle(std::uint32_t handle) {
        this->flags.minus(handle, logic::invalid_handle, 4);
        return this->flags.zf;
    }

    std::uint32_t compute_player_ptr(std::uint32_t stride, std::uint32_t player_idx, std::uint32_t data) {
        std::uint32_t off = this->flags.product(stride, player_idx);
        this->gp[ecx] = this->flags.plus(off, data, 4);
        return this->gp[ecx];
    }

    std::uint32_t compute_object_index3(std::uint32_t unit_handle) {
        const std::uint32_t idx = this->flags.logic(unit_handle & logic::handle_index_mask, 4);
        const std::uint32_t idx3 = idx + idx * 2u;
        this->gp[ecx] = idx3;
        return idx3;
    }

    void load_dz_obj(std::uint32_t bits) { this->s.xmm[2] = scalar(bits); }
    void sub_dz_actor(std::uint32_t bits) { this->s.xmm[2] = _mm_sub_ss(this->s.xmm[2], scalar(bits)); }
    void load_dx_obj(std::uint32_t bits) { this->s.xmm[0] = scalar(bits); }
    void sub_dx_actor(std::uint32_t bits) { this->s.xmm[0] = _mm_sub_ss(this->s.xmm[0], scalar(bits)); }
    void load_dy_obj(std::uint32_t bits) { this->s.xmm[1] = scalar(bits); }

    bool sub_dy_and_check_within(std::uint32_t obj_ptr, std::uint32_t ay_bits) {
        this->s.xmm[1] = _mm_sub_ss(this->s.xmm[1], scalar(ay_bits));
        this->gp[ecx] = this->flags.plus(obj_ptr, 0x30u, 4);
        this->s.xmm[4] = _mm_mul_ss(this->s.xmm[2], this->s.xmm[2]);
        this->s.xmm[2] = _mm_mul_ss(this->s.xmm[0], this->s.xmm[0]);
        this->s.xmm[0] = this->s.xmm[1];
        this->s.xmm[4] = _mm_add_ss(this->s.xmm[4], this->s.xmm[2]);
        this->s.xmm[0] = _mm_mul_ss(this->s.xmm[0], this->s.xmm[1]);
        this->s.xmm[4] = _mm_add_ss(this->s.xmm[4], this->s.xmm[0]);
        this->flags.scalar_compare(this->s.xmm[3], this->s.xmm[4], false);
        return !this->flags.cf && !this->flags.zf;
    }

    std::uint32_t call_next_actor(std::uint32_t next_target) {
        this->gp[esi] = this->gp[esp] + 0x10u;
        this->call_routed(route, 0x28034fu, 0x280354u, next_target);
        return this->gp[eax];
    }

    void finish_found() {
        this->gp[edi] = this->pop(0x2803e2u);
        this->gp[ebp] = this->pop(0x2803e3u);
        this->gp[esi] = this->pop(0x2803e4u);
        this->gp[eax] = (this->gp[eax] & ~0xffu) | 1u;
        this->gp[ebx] = this->pop(0x2803e7u);
        this->gp[esp] = this->flags.plus(this->gp[esp], logic::stack_frame_bytes, 4);
        this->ret(0x2803ebu, 0u);
        this->publish(0x2803ebu);
    }

    void finish_not_found() {
        this->gp[edi] = this->pop(0x280358u);
        this->gp[ebp] = this->pop(0x280359u);
        this->gp[esi] = this->pop(0x28035au);
        const std::uint32_t al = this->gp[eax] & 0xffu;
        const std::uint32_t zero_al = this->flags.logic(al ^ al, 1);
        this->gp[eax] = (this->gp[eax] & ~0xffu) | (zero_al & 0xffu);
        this->gp[ebx] = this->pop(0x28035du);
        this->gp[esp] = this->flags.plus(this->gp[esp], logic::stack_frame_bytes, 4);
        this->ret(0x280361u, 0u);
        this->publish(0x280361u);
    }

    void loaded(Access a, std::uint32_t, std::uint32_t value) {
        using enum Access;
        if (a == players_table_read) this->gp[ebp] = value;
        else if (a == players_count_read) this->gp[edi] = value;
        else if (a == players_bitset_ptr_read || a == players_data_read || a == obj_table_ptr_read || a == obj_table_data_read)
            this->gp[esi] = value;
        else if (a == players_stride_read || a == player_unit_handle_read || a == obj_header_ptr_read)
            this->gp[ecx] = value;
    }

    void stored(Access, std::uint32_t, std::uint32_t) {}

    void run() {
        Memory<Adapter> memory{*this};
        const auto outcome = logic::ai_group_within_player_distance::run(memory, *this);
        this->reached(unsigned(outcome));
    }
};

template<class State, class Reference, class Route>
bool bridge(State &s, Reference reference, Route route) {
    return run_owner(s, 0x2802f0u, 0x2803f3u, reference_mode(), verify_mode(), coverage(), summary(), reference,
        [&](State &v, std::uint32_t *c, Trace<State> *t) {
            return Adapter<State, Route>(v, c, t, route);
        });
}
} // namespace halo2::native_ai_group_within_player_distance_detail
