#pragma once
// Boundary adapter for teleporter exit probe and blocking-player mark, 1A66B0
// (native_tu15_teleporter_exit_probe_systems.hpp).
// ABI: EDX = teleporter_pair_ptr, [ESP+4] = player_handle -> AL = blocked, RET 4.
// HALO2_REFERENCE_TELEPORTER_EXIT_PROBE=1 restores the translated body.
// HALO2_VERIFY_TELEPORTER_EXIT_PROBE=1 records the native run and replays
// the unmodified translated body against it.
#include "gameplay/world/native_tu15_teleporter_exit_probe_systems.hpp"
#include "gameplay/native_tu15_small_queries_common.hpp"
#include <bit>
#include <xmmintrin.h>

namespace halo2::native_teleporter_exit_probe_detail {
using native_object_tick_detail::Trace;
using namespace native_object_tick_detail::boundary;
using native_small_queries_detail::flag;
using native_small_queries_detail::VerifySummary;
using native_small_queries_detail::run_owner;
namespace logic = halo2::native_teleporter_exit_probe;
using Access = logic::teleporter_exit_probe::Access;
using Outcome = logic::teleporter_exit_probe::Outcome;

inline bool reference_mode() { static const bool v = flag("HALO2_REFERENCE_TELEPORTER_EXIT_PROBE"); return v; }
inline bool verify_mode() { static const bool v = flag("HALO2_VERIFY_TELEPORTER_EXIT_PROBE"); return v; }
enum Branch : unsigned {
    sphere_probe_clear,
    shape_probe_clear,
    blocked_no_object,
    blocked_non_unit_type,
    blocked_no_player,
    blocked_player_marked,
    branch_count,
};
static_assert(unsigned(Outcome::blocked_player_marked) + 1u == Branch::branch_count);
inline std::atomic<std::uint64_t> &coverage() { static std::atomic<std::uint64_t> v{0}; return v; }
inline VerifySummary &summary() { static VerifySummary v{"Teleporter exit probe"}; return v; }

inline __m128 scalar(std::uint32_t bits) { return _mm_set_ss(std::bit_cast<float>(bits)); }
inline std::uint32_t scalar_bits(__m128 v) { return std::bit_cast<std::uint32_t>(_mm_cvtss_f32(v)); }

inline constexpr std::uint32_t sites[]{
    0x1a66bau, // arg_player_handle_read
    0x1a66c1u, // players_table_read
    0x1a66d3u, // players_data_read
    0x1a66d6u, // scenario_ptr_read
    0x1a66e2u, // exit_flag_index_read
    0x1a66e5u, // netgame_flags_read
    0x1a66eeu, // flag_pos_y_read
    0x1a66f2u, // flag_pos_z_read
    0x1a66f9u, // flag_pos_x_read
    0x1a6705u, // player_unit_handle_read
    0x1a6711u, // dims_height_read
    0x1a6717u, // half_float_read
    0x1a671fu, // dims_radius_add_read
    0x1a6725u, // dims_radius_eax_read
    0x1a6729u, // local_probe_z_tmp_write
    0x1a672du, // local_probe_z_reload_read
    0x1a6738u, // dims_extra_read
    0x1a6742u, // local_sphere_x_write
    0x1a6746u, // local_sphere_y_write
    0x1a674au, // local_sphere_z_write
    0x1a6750u, // player_unit_handle2_read
    0x1a6755u, // local_probe_r_write
    0x1a675bu, // local_probe_r_reload_read
    0x1a6781u, // local_pt_z_tmp_write
    0x1a6785u, // local_pt_z_reload_read
    0x1a678bu, // dims_height2_read
    0x1a6797u, // local_pt_x_write
    0x1a679bu, // local_pt_y_write
    0x1a679fu, // local_pt_z_write
    0x1a67aeu, // hit_object_handle_read
    0x1a67b7u, // object_table_read
    0x1a67c5u, // object_data_read
    0x1a67c8u, // object_ptr_read
    0x1a67ccu, // object_type_read
    0x1a67ddu, // blocking_player_handle_read
    0x1a67e8u, // players_table2_read
    0x1a67eeu, // players_data2_read
    0x1a67fcu, // blocking_flags_read
    0x1a67fcu, // blocking_flags_write
    0x1a6801u, // blocking_player_idx_read
};
static_assert(sizeof(sites) / sizeof(sites[0]) == unsigned(Access::blocking_player_idx_read) + 1u);

template<class State, class Route, class ShapeQuery> struct Adapter : Port<State> {
    Route &route;
    ShapeQuery &shape_query;
    Adapter(State &s, std::uint32_t *c, Trace<State> *t, Route &r, ShapeQuery &sq)
        : Port<State>(s, c, t, {}), route(r), shape_query(sq) {}

    std::uint32_t instruction(Access a, std::uint32_t) const { return sites[unsigned(a)]; }
    std::uint32_t esp_off(std::uint32_t d) const { return this->gp[esp] + d; }
    std::uint32_t edx_val() const { return this->gp[edx]; }
    std::uint32_t xmm0_bits() const { return scalar_bits(this->s.xmm[0]); }
    std::uint32_t xmm1_bits() const { return scalar_bits(this->s.xmm[1]); }

    void call_chkstk(std::uint32_t frame_bytes, std::uint32_t target) {
        this->gp[eax] = frame_bytes;
        this->call_routed(route, 0x1a66b5u, 0x1a66bau, target);
    }
    std::uint32_t compute_player_offset(std::uint32_t h, std::uint32_t mask, std::uint32_t stride) {
        std::uint32_t idx = this->flags.logic(h & mask, 4);
        this->gp[eax] = this->flags.product(idx, stride);
        return this->gp[eax];
    }
    void push_ebx() { this->push(0x1a66d2u, this->gp[ebx]); }
    std::uint32_t finish_player_ptr_and_push_ebp_esi(std::uint32_t off, std::uint32_t pdata) {
        this->gp[eax] = this->flags.plus(off, pdata, 4);
        this->push(0x1a66deu, this->gp[ebp]);
        this->push(0x1a66dfu, this->gp[esi]);
        this->gp[esi] = this->gp[eax];
        return this->gp[esi];
    }
    std::uint32_t shift_flag_index(std::uint32_t idx, std::uint32_t shift) {
        this->gp[eax] = this->flags.shift(idx, shift, 4);
        return this->gp[eax];
    }
    std::uint32_t finish_flag_ptr_and_push_edi(std::uint32_t off, std::uint32_t base) {
        this->gp[eax] = this->flags.plus(off, base, 4);
        this->push(0x1a66f8u, this->gp[edi]);
        return this->gp[eax];
    }
    void push_unit_dims_args() {
        this->gp[edx] = this->gp[esp] + 0x10u;
        this->push(0x1a66ffu, this->gp[edx]);
        this->gp[eax] = this->gp[esp] + 0x18u;
        this->push(0x1a6704u, this->gp[eax]);
    }
    void call_unit_dims(std::uint32_t unit_h, std::uint32_t target) {
        this->gp[eax] = unit_h;
        this->gp[ecx] = this->gp[esp] + 0x20u;
        this->call_routed(route, 0x1a670cu, 0x1a6711u, target);
    }
    void compute_probe_extent(std::uint32_t h_bits, std::uint32_t half_b, std::uint32_t r_bits) {
        this->s.xmm[0] = scalar(h_bits);
        this->s.xmm[0] = _mm_mul_ss(this->s.xmm[0], scalar(half_b));
        this->s.xmm[0] = _mm_add_ss(this->s.xmm[0], scalar(r_bits));
    }
    void set_xmm1_and_push_result_buf(std::uint32_t z_tmp) {
        this->s.xmm[1] = scalar(z_tmp);
        this->gp[ecx] = this->gp[esp] + 0x64u;
        this->push(0x1a6737u, this->gp[ecx]);
    }
    void push_invalid_and_add_z(std::uint32_t inv) {
        this->push(0x1a673cu, inv);
        this->s.xmm[1] = _mm_add_ss(this->s.xmm[1], this->s.xmm[0]);
    }
    void push_unit_and_radius(std::uint32_t unit_h, std::uint32_t r_eax) {
        this->push(0x1a6753u, unit_h);
        this->push(0x1a6754u, r_eax);
    }
    bool call_sphere_probe(std::uint32_t extra, std::uint32_t probe_r, std::uint32_t filter, std::uint32_t target) {
        this->push(0x1a675fu, extra);
        this->push(0x1a6760u, probe_r);
        this->gp[eax] = this->gp[esp] + 0x3cu;
        this->push(0x1a6765u, this->gp[eax]);
        this->push(0x1a6766u, filter);
        this->call_routed(route, 0x1a676bu, 0x1a6770u, target);
        const std::uint8_t al = std::uint8_t(this->gp[eax] & 0xffu);
        this->flags.logic(al & al, 1);
        return !this->flags.zf;
    }
    void push_shape_hit_buf() {
        this->gp[ecx] = this->gp[esp] + 0x34u;
        this->push(0x1a677cu, this->gp[ecx]);
        this->gp[edx] = this->gp[esp] + 0x1cu;
    }
    void compute_shape_pt_z_and_push_args(std::uint32_t pz_tmp, std::uint32_t h_bits2) {
        this->s.xmm[0] = scalar(pz_tmp);
        this->s.xmm[0] = _mm_add_ss(this->s.xmm[0], scalar(h_bits2));
        this->push(0x1a6791u, this->gp[edx]);
        this->gp[eax] = this->gp[esp] + 0x6cu;
        this->push(0x1a6796u, this->gp[eax]);
    }
    bool call_shape_query() {
        this->call(0x1a67a5u, 0x1a67aau, 0x24f200u, shape_query);
        const std::uint8_t al = std::uint8_t(this->gp[eax] & 0xffu);
        this->flags.logic(al & al, 1);
        return !this->flags.zf;
    }
    bool is_invalid(std::uint32_t v, std::uint32_t inv) {
        this->flags.minus(v, inv, 4);
        return this->flags.zf;
    }
    std::uint32_t compute_object_offset(std::uint32_t h, std::uint32_t mask) {
        this->gp[eax] = this->flags.logic(h & mask, 4);
        this->gp[ecx] = this->gp[eax] + this->gp[eax] * 2u;
        return this->gp[ecx] * 4u;
    }
    bool is_blocking_unit_type(std::uint8_t otype, std::uint8_t mask) {
        this->gp[ecx] = (this->gp[ecx] & ~0xffu) | otype;
        this->gp[eax] = 1u;
        this->gp[eax] = this->flags.shift(this->gp[eax], otype, 4);
        this->flags.logic(std::uint8_t(this->gp[eax] & 0xffu) & mask, 1);
        return !this->flags.zf;
    }
    std::uint8_t or_flag(std::uint8_t cur, std::uint8_t bit) {
        return std::uint8_t(this->flags.logic(cur | bit, 1));
    }
    void call_blocking_notify(std::uint16_t pidx, std::uint32_t poff, std::uint32_t pdata, std::uint32_t code, std::uint32_t target) {
        this->gp[edx] = std::uint32_t(std::int32_t(std::bit_cast<std::int16_t>(pidx)));
        this->gp[eax] = this->flags.plus(poff, pdata, 4);
        this->push(0x1a680au, code);
        this->push(0x1a680cu, this->gp[edx]);
        this->call_routed(route, 0x1a680du, 0x1a6812u, target);
    }
    void finish_true(std::uint32_t frame_bytes, std::uint32_t ret_pop) {
        this->gp[edi] = this->pop(0x1a6812u);
        this->gp[esi] = this->pop(0x1a6813u);
        this->gp[ebp] = this->pop(0x1a6814u);
        this->gp[eax] = (this->gp[eax] & ~0xffu) | 1u;
        this->gp[ebx] = this->pop(0x1a6817u);
        this->gp[esp] = this->flags.plus(this->gp[esp], frame_bytes, 4);
        this->ret(0x1a681eu, ret_pop);
        this->publish(0x1a681eu);
    }
    void finish_false(std::uint32_t frame_bytes, std::uint32_t ret_pop) {
        this->gp[edi] = this->pop(0x1a6821u);
        this->gp[esi] = this->pop(0x1a6822u);
        this->gp[ebp] = this->pop(0x1a6823u);
        const std::uint8_t al = std::uint8_t(this->gp[eax] & 0xffu);
        const std::uint8_t z = std::uint8_t(this->flags.logic(al ^ al, 1));
        this->gp[eax] = (this->gp[eax] & ~0xffu) | z;
        this->gp[ebx] = this->pop(0x1a6826u);
        this->gp[esp] = this->flags.plus(this->gp[esp], frame_bytes, 4);
        this->ret(0x1a682du, ret_pop);
        this->publish(0x1a682du);
    }

    void loaded(Access a, std::uint32_t, std::uint32_t value) {
        using enum Access;
        if (a == arg_player_handle_read || a == exit_flag_index_read || a == player_unit_handle_read ||
            a == dims_radius_eax_read || a == hit_object_handle_read || a == object_data_read ||
            a == blocking_player_handle_read)
            this->gp[eax] = value;
        else if (a == players_table_read || a == scenario_ptr_read || a == dims_extra_read || a == players_table2_read)
            this->gp[ecx] = value;
        else if (a == players_data_read || a == flag_pos_z_read)
            this->gp[ebx] = value;
        else if (a == netgame_flags_read || a == player_unit_handle2_read || a == local_probe_r_reload_read ||
                 a == object_table_read || a == object_ptr_read)
            this->gp[edx] = value;
        else if (a == flag_pos_y_read)
            this->gp[ebp] = value;
        else if (a == flag_pos_x_read || a == players_data2_read)
            this->gp[edi] = value;
        else if (a == object_type_read)
            this->gp[ecx] = (this->gp[ecx] & ~0xffu) | (value & 0xffu);
        else if (a == blocking_player_idx_read)
            this->gp[edx] = std::uint32_t(std::int32_t(std::bit_cast<std::int16_t>(std::uint16_t(value))));
    }
    void stored(Access, std::uint32_t, std::uint32_t) {}

    void run() {
        Memory<Adapter> memory{*this};
        const auto outcome = logic::teleporter_exit_probe::run(memory, *this);
        this->reached(unsigned(outcome));
    }
};

template<class State, class Reference, class Route, class ShapeQuery>
bool bridge(State &s, Reference reference, Route route, ShapeQuery shape_query) {
    return run_owner(s, 0x1a66b0u, 0x1a682du, reference_mode(), verify_mode(), coverage(), summary(), reference,
        [&](State &v, std::uint32_t *c, Trace<State> *t) { return Adapter<State, Route, ShapeQuery>(v, c, t, route, shape_query); });
}
} // namespace halo2::native_teleporter_exit_probe_detail
