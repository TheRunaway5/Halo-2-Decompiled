#pragma once
// Boundary adapter for teleporter pair tick and teleport execution, 1A6A40
// (native_tu15_teleporter_pair_tick_systems.hpp).
// ABI: [ESP+4] = teleporter_pair_ptr -> RET 4.
// HALO2_REFERENCE_TELEPORTER_PAIR_TICK=1 restores the translated body.
// HALO2_VERIFY_TELEPORTER_PAIR_TICK=1 records the native run and replays
// the unmodified translated body against it.
#include "physics/runtime/native_tu15_frame_object_position.hpp"
#include "physics/runtime/native_tu15_frame_player_walk.hpp"
#include "gameplay/world/native_tu15_teleporter_pair_tick_systems.hpp"
#include "gameplay/native_tu15_small_queries_common.hpp"
#include "gameplay/native_tu15_x87_helpers.hpp"
#include <bit>
#include <xmmintrin.h>

namespace halo2::native_teleporter_pair_tick_detail {
using native_object_tick_detail::Trace;
using namespace native_object_tick_detail::boundary;
using native_small_queries_detail::flag;
using native_small_queries_detail::VerifySummary;
using native_small_queries_detail::run_owner;
namespace logic = halo2::native_teleporter_pair_tick;
using Access = logic::teleporter_pair_tick::Access;
using Outcome = logic::teleporter_pair_tick::Outcome;

inline bool reference_mode() { static const bool v = flag("HALO2_REFERENCE_TELEPORTER_PAIR_TICK"); return v; }
inline bool verify_mode() { static const bool v = flag("HALO2_VERIFY_TELEPORTER_PAIR_TICK"); return v; }
enum Branch : unsigned {
    cooldown_decremented,
    no_players,
    no_candidate_in_range,
    candidate_already_teleported,
    teleported_no_camera,
    teleported_with_camera,
    blocked_timer_decremented,
    blocked_notified_no_hud,
    blocked_notified_with_hud,
    branch_count,
};
static_assert(unsigned(Outcome::blocked_notified_with_hud) + 1u == Branch::branch_count);
inline std::atomic<std::uint64_t> &coverage() { static std::atomic<std::uint64_t> v{0}; return v; }
inline VerifySummary &summary() { static VerifySummary v{"Teleporter pair tick"}; return v; }

inline __m128 scalar(std::uint32_t bits) { return _mm_set_ss(std::bit_cast<float>(bits)); }
inline std::uint32_t scalar_bits(__m128 v) { return std::bit_cast<std::uint32_t>(_mm_cvtss_f32(v)); }
inline long double ext_f32(std::uint32_t bits) { return physics_step_detail::ext(std::bit_cast<float>(bits)); }
inline std::uint32_t sext16(std::uint16_t v) { return std::uint32_t(std::int32_t(std::bit_cast<std::int16_t>(v))); }

inline constexpr std::uint32_t sites[]{
    0x1a6a44u, 0x1a6a48u,
    0x1a6a53u, 0x1a6a56u, 0x1a6a5cu, 0x1a6a62u,
    0x1a6a71u, 0x1a6a74u,
    0x1a6a78u, 0x1a6a7bu,
    0x1a6a7fu, 0x1a6a85u, 0x1a6a8au,
    0x1a6a97u, 0x1a6a9bu, 0x1a6a9fu,
    0x1a6aa5u, 0x1a6aa9u, 0x1a6aadu,
    0x1a6abeu, 0x1a6ac4u, 0x1a6acau,
    0x1a6ad0u, 0x1a6ad4u,
    0x1a6ae2u, 0x1a6ae7u,
    0x1a6aeau, 0x1a6af0u, 0x1a6af6u,
    0x1a6b09u, 0x1a6b0du,
    0x1a6b35u, 0x1a6b40u, 0x1a6b44u,
    0x1a6b64u, 0x1a6b69u, 0x1a6b7cu,
    0x1a6b96u, 0x1a6b99u, 0x1a6ba7u, 0x1a6baau,
    0x1a6bb1u, 0x1a6bb3u, 0x1a6bb6u,
    0x1a6bb9u, 0x1a6bbdu, 0x1a6bc0u, 0x1a6bc4u,
    0x1a6bd5u, 0x1a6bd5u,
    0x1a6bdeu, 0x1a6be2u, 0x1a6beau,
    0x1a6bf2u, 0x1a6bf6u, 0x1a6bfau, 0x1a6bfeu,
    0x1a6c03u, 0x1a6c07u,
    0x1a6c10u, 0x1a6c14u, 0x1a6c21u,
    0x1a6c27u, 0x1a6c2bu,
    0x1a6c33u, 0x1a6c39u,
    0x1a6c42u,
    0x1a6c4au, 0x1a6c4du,
    0x1a6c65u,
    0x1a6c7au, 0x1a6c80u, 0x1a6c86u, 0x1a6c94u,
    0x1a6c98u, 0x1a6c9bu, 0x1a6ca1u, 0x1a6ca7u,
    0x1a6cafu, 0x1a6cb4u, 0x1a6cbau,
    0x1a6cbeu, 0x1a6cc2u, 0x1a6cc6u,
    0x1a6cccu,
    0x1a6cdau, 0x1a6ce0u, 0x1a6ce3u,
    0x1a6cf0u,
    0x1a6cfau, 0x1a6cffu, 0x1a6d06u,
    0x1a6d09u, 0x1a6d17u,
    0x1a6d2au,
};
static_assert(sizeof(sites) / sizeof(sites[0]) == unsigned(Access::pair_cooldown_dec_write) + 1u);

template<class State, class Route, class ExitProbe, class FlagPose, class BlockedHud, class BlockedNotify>
struct Adapter : Port<State> {
    Route &route;
    ExitProbe &exit_probe;
    FlagPose &flag_pose;
    BlockedHud &blocked_hud;
    BlockedNotify &blocked_notify;
    Adapter(State &s, std::uint32_t *c, Trace<State> *t, Route &r, ExitProbe &ep, FlagPose &fp, BlockedHud &bh, BlockedNotify &bn)
        : Port<State>(s, c, t, {}), route(r), exit_probe(ep), flag_pose(fp), blocked_hud(bh), blocked_notify(bn) {}

    std::uint32_t instruction(Access a, std::uint32_t) const { return sites[unsigned(a)]; }
    std::uint32_t esp_off(std::uint32_t d) const { return this->gp[esp] + d; }
    std::uint32_t ebx_val() const { return this->gp[ebx]; }
    std::uint32_t xmm0_bits() const { return scalar_bits(this->s.xmm[0]); }

    void alloc_frame_and_push_ebp(std::uint32_t bytes) {
        this->gp[esp] = this->flags.minus(this->gp[esp], bytes, 4);
        this->push(0x1a6a43u, this->gp[ebp]);
    }
    bool is_nonzero(std::uint32_t v) {
        this->flags.logic(v & v, 4);
        return !this->flags.zf;
    }
    std::uint32_t dec_eax(std::uint32_t v) {
        this->gp[eax] = this->flags.increment(v, 4, true);
        return this->gp[eax];
    }
    std::uint32_t compute_flag_ptr_and_xmm0(std::uint32_t ent_idx, std::uint32_t flags_base, std::uint32_t rsq, std::uint32_t shift) {
        this->s.xmm[0] = scalar(rsq);
        this->gp[eax] = this->flags.shift(ent_idx, shift, 4);
        this->gp[eax] = this->flags.plus(this->gp[eax], flags_base, 4);
        this->gp[edx] = this->gp[eax];
        return this->gp[eax];
    }
    void push_ebx() { this->push(0x1a6a73u, this->gp[ebx]); }
    void push_esi() { this->push(0x1a6a7eu, this->gp[esi]); }
    void init_iter_regs(std::uint32_t ent_facing) {
        this->s.xmm[0] = scalar(ent_facing);
        this->gp[ebx] = this->flags.logic(this->gp[ebx] | 0xffffffffu, 4);
        this->push(0x1a6a92u, this->gp[edi]);
        this->gp[esi] = this->gp[esp] + 0x20u;
    }
    bool call_iter_first(std::uint32_t target) {
        if (!native_frame_player_walk::advance(*this, 0x1a6ab1u, target))
            this->call_routed(route, 0x1a6ab1u, 0x1a6ab6u, target);
        const std::uint8_t al = std::uint8_t(this->gp[eax] & 0xffu);
        this->flags.logic(al & al, 1);
        return !this->flags.zf;
    }
    void load_ent_pos_xmms(std::uint32_t pz, std::uint32_t py, std::uint32_t px) {
        this->s.xmm[5] = scalar(pz);
        this->s.xmm[6] = scalar(py);
        this->s.xmm[7] = scalar(px);
    }
    void call_object_center(std::uint32_t uh, std::uint32_t target) {
        this->gp[esi] = this->gp[esp] + 0x14u;
        this->gp[eax] = uh;
        if (target != 0xbbe00u ||
            !native_frame_object_position::transfer_port(*this, 0x1a6addu, 0x1a6ae2u, this->gp[eax], this->gp[esi]))
            this->call_routed(route, 0x1a6addu, 0x1a6ae2u, target);
    }
    std::uint32_t compute_center_y_and_obj_off(std::uint32_t cy, std::uint32_t cx, std::uint32_t cz, std::uint32_t uh, std::uint32_t mask) {
        this->s.xmm[2] = scalar(cy);
        this->s.xmm[1] = scalar(cx);
        this->s.xmm[0] = scalar(cz);
        this->gp[edi] = this->flags.logic(uh & mask, 4);
        this->s.xmm[2] = _mm_sub_ss(this->s.xmm[2], this->s.xmm[6]);
        this->gp[edx] = this->gp[edi] + this->gp[edi] * 2u;
        return this->gp[edx] * 4u;
    }
    bool finish_dist_sq_and_is_unmounted(std::uint32_t par, std::uint32_t inv) {
        this->flags.minus(par, inv, 4);
        this->s.xmm[3] = this->s.xmm[2];
        this->s.xmm[0] = _mm_sub_ss(this->s.xmm[0], this->s.xmm[5]);
        this->s.xmm[3] = _mm_mul_ss(this->s.xmm[3], this->s.xmm[2]);
        this->s.xmm[1] = _mm_sub_ss(this->s.xmm[1], this->s.xmm[7]);
        this->s.xmm[0] = _mm_mul_ss(this->s.xmm[0], this->s.xmm[0]);
        this->s.xmm[2] = this->s.xmm[1];
        this->s.xmm[0] = _mm_add_ss(this->s.xmm[0], this->s.xmm[3]);
        this->s.xmm[2] = _mm_mul_ss(this->s.xmm[2], this->s.xmm[1]);
        this->s.xmm[0] = _mm_add_ss(this->s.xmm[0], this->s.xmm[2]);
        return this->flags.zf;
    }
    bool is_closer(std::uint32_t best_d) {
        this->s.xmm[1] = scalar(best_d);
        this->flags.scalar_compare(this->s.xmm[1], this->s.xmm[0], false);
        return !this->flags.cf && !this->flags.zf;
    }
    bool call_iter_next(std::uint32_t target) {
        this->gp[esi] = this->gp[esp] + 0x20u;
        if (!native_frame_player_walk::advance(*this, 0x1a6b4eu, target))
            this->call_routed(route, 0x1a6b4eu, 0x1a6b53u, target);
        const std::uint8_t al = std::uint8_t(this->gp[eax] & 0xffu);
        this->flags.logic(al & al, 1);
        return !this->flags.zf;
    }
    bool is_ebx_invalid(std::uint32_t inv) {
        this->flags.minus(this->gp[ebx], inv, 4);
        return this->flags.zf;
    }
    std::uint32_t resolve_selected_player(std::uint32_t pdata, std::uint32_t mask, std::uint32_t stride) {
        this->gp[edi] = this->flags.logic(this->gp[ebx] & mask, 4);
        this->gp[edi] = this->flags.product(this->gp[edi], stride);
        this->gp[esi] = this->flags.plus(pdata, this->gp[edi], 4);
        return this->gp[esi];
    }
    bool is_already_teleported(std::uint8_t f3, std::uint8_t bit) {
        this->flags.logic(f3 & bit, 1);
        return !this->flags.zf;
    }
    bool call_exit_probe(std::uint32_t pair) {
        this->push(0x1a6b86u, this->gp[ebx]);
        this->gp[edx] = pair;
        this->call(0x1a6b89u, 0x1a6b8eu, 0x1a66b0u, exit_probe);
        const std::uint8_t al = std::uint8_t(this->gp[eax] & 0xffu);
        this->flags.logic(al & al, 1);
        return !this->flags.zf;
    }
    std::uint32_t add_edi_to_pdata(std::uint32_t pdata) {
        this->gp[esi] = this->flags.plus(pdata, this->gp[edi], 4);
        return this->gp[esi];
    }
    bool is_signed_gt_zero(std::uint32_t v) {
        this->flags.logic(v & v, 4);
        return !this->flags.zf && (this->flags.sf == this->flags.of);
    }
    std::uint32_t pop_edi_esi_dec_pop_ebx(std::uint32_t v) {
        this->gp[edi] = this->pop(0x1a6cecu);
        this->gp[esi] = this->pop(0x1a6cedu);
        this->gp[eax] = this->flags.increment(v, 4, true);
        this->gp[ebx] = this->pop(0x1a6cefu);
        return this->gp[eax];
    }
    std::uint32_t shift_tick_rate(std::uint16_t tr, std::uint32_t shift) {
        this->gp[ecx] = sext16(tr);
        this->gp[ecx] = this->flags.shift(this->gp[ecx], shift, 4);
        return this->gp[ecx];
    }
    bool is_u16_invalid(std::uint16_t v) {
        this->flags.minus(v, 0xffffu, 2);
        return this->flags.zf;
    }
    void call_blocked_hud() {
        this->gp[eax] = this->gp[ebx];
        this->call(0x1a6d12u, 0x1a6d17u, 0x1a6530u, blocked_hud);
    }
    void call_blocked_notify(std::uint32_t uh) {
        this->gp[ecx] = uh;
        this->call(0x1a6d1au, 0x1a6d1fu, 0xb2cd0u, blocked_notify);
    }
    std::uint32_t compute_obj_off_eax(std::uint32_t uh, std::uint32_t mask) {
        this->gp[eax] = this->flags.logic(uh & mask, 4);
        this->gp[ecx] = this->gp[eax] + this->gp[eax] * 2u;
        return this->gp[ecx] * 4u;
    }
    std::uint32_t add_fwd_offset(std::uint32_t obj, std::uint32_t off) {
        this->gp[eax] = this->flags.plus(obj, off, 4);
        return this->gp[eax];
    }
    void call_flag_pose(std::uint32_t exit_idx) {
        this->gp[eax] = exit_idx;
        this->gp[edx] = this->gp[esp] + 0x58u;
        this->gp[ecx] = this->gp[esp] + 0x20u;
        this->call(0x1a6bd0u, 0x1a6bd5u, 0x11ef30u, flag_pose);
    }
    std::uint8_t or_flag(std::uint8_t cur, std::uint8_t bit) {
        return std::uint8_t(this->flags.logic(cur | bit, 1));
    }
    void prep_telemetry_regs() {
        this->gp[eax] = this->flags.logic(this->gp[eax] ^ this->gp[eax], 4);
        this->gp[edi] = this->flags.logic(this->gp[edi] | 0xffffffffu, 4);
    }
    void set_eax_telemetry_buf() { this->gp[eax] = this->gp[esp] + 0x30u; }
    void call_telemetry(std::uint32_t target) { this->call_routed(route, 0x1a6c0bu, 0x1a6c10u, target); }
    void x87_atan2_and_zero_xmm0(std::uint32_t rfy, std::uint32_t rfx) {
        this->s.fp.push(ext_f32(rfy));
        this->s.fp.status &= ~0x200u;
        this->s.fp.push(ext_f32(rfx));
        this->s.fp.status &= ~0x200u;
        this->s.xmm[0] = _mm_xor_ps(this->s.xmm[0], this->s.xmm[0]);
        this->s.fp.st(1) = native_tu15_x87::fpatan(this->s.fp.st(1), this->s.fp.st(0));
        this->s.fp.pop();
        this->gp[eax] = this->gp[esp] + 0x14u;
    }
    std::uint32_t x87_rotate_cos(std::uint32_t ex_fac, std::uint32_t en_fac) {
        this->s.fp.st(0) = physics_step_detail::add(this->s.fp.st(0), ext_f32(ex_fac));
        this->s.fp.st(0) = physics_step_detail::sub(this->s.fp.st(0), ext_f32(en_fac));
        this->s.fp.push(this->s.fp.st(0));
        this->s.fp.status &= ~0x200u;
        std::uint16_t status{};
        this->s.fp.st(0) = native_tu15_x87::fcos(this->s.fp.st(0), status);
        this->s.fp.status = std::uint16_t((this->s.fp.status & ~0x600u) | (status & 0x600u));
        const std::uint32_t out = native_tu15_x87::single_spill(this->s.fp.st(0), this->s.fp.status);
        this->s.fp.pop();
        return out;
    }
    std::uint32_t x87_rotate_sin() {
        std::uint16_t status{};
        this->s.fp.st(0) = native_tu15_x87::fsin(this->s.fp.st(0), status);
        this->s.fp.status = std::uint16_t((this->s.fp.status & ~0x600u) | (status & 0x600u));
        const std::uint32_t out = native_tu15_x87::single_spill(this->s.fp.st(0), this->s.fp.status);
        this->s.fp.pop();
        return out;
    }
    void call_normalize(std::uint32_t target) { this->call_routed(route, 0x1a6c3du, 0x1a6c42u, target); }
    void call_physics_reset(std::uint32_t uh, std::uint32_t target) {
        this->gp[eax] = uh;
        this->call_routed(route, 0x1a6c45u, 0x1a6c4au, target);
    }
    void call_object_teleport(std::uint32_t uh, std::uint32_t param, std::uint32_t target) {
        this->gp[ecx] = uh;
        this->gp[edx] = param;
        this->push(0x1a6c53u, 0u);
        this->push(0x1a6c55u, 0u);
        this->push(0x1a6c57u, this->gp[ecx]);
        this->gp[ecx] = this->gp[esp] + 0x20u;
        this->gp[eax] = this->gp[esp] + 0x2cu;
        this->call_routed(route, 0x1a6c60u, 0x1a6c65u, target);
    }
    bool check_camera_snap(std::uint16_t cam_uidx) {
        this->gp[esi] = (this->gp[esi] & ~0xffffu) | cam_uidx;
        this->flags.minus(cam_uidx, std::uint16_t(this->gp[edi] & 0xffffu), 2);
        return !this->flags.zf;
    }
    void call_camera_snap(std::uint16_t cam_uidx, std::uint32_t target) {
        this->gp[ecx] = sext16(cam_uidx);
        this->gp[eax] = this->gp[esp] + 0x14u;
        this->call_routed(route, 0x1a6c75u, 0x1a6c7au, target);
    }
    std::uint32_t compute_tag_off(std::uint32_t datum, std::uint32_t mask, std::uint32_t shift) {
        this->gp[eax] = this->flags.logic(datum & mask, 4);
        this->gp[eax] = this->flags.shift(this->gp[eax], shift, 4);
        return this->gp[eax];
    }
    void compute_cooldown_float(std::uint16_t tr_cd, std::uint32_t cd_secs) {
        this->gp[eax] = sext16(tr_cd);
        this->s.xmm[0] = _mm_cvtsi32_ss(this->s.xmm[0], std::int32_t(this->gp[eax]));
        this->s.xmm[0] = _mm_mul_ss(this->s.xmm[0], scalar(cd_secs));
    }
    std::uint32_t x87_cooldown_int(std::uint32_t cd_fb) {
        this->s.fp.push(ext_f32(cd_fb));
        this->s.fp.status &= ~0x200u;
        const std::uint32_t out = native_tu15_x87::integer_spill(this->s.fp.st(0), this->s.fp.status);
        this->s.fp.pop();
        return out;
    }

    void pop_edi_esi_ebx_and_clear_blocked_pre() {
        this->gp[edi] = this->pop(0x1a6cc9u);
        this->gp[esi] = this->pop(0x1a6ccau);
        this->gp[ebx] = this->pop(0x1a6ccbu);
    }
    void finish_cleared(std::uint32_t bytes, std::uint32_t ret_pop) {
        this->gp[ebp] = this->pop(0x1a6cd3u);
        this->gp[esp] = this->flags.plus(this->gp[esp], bytes, 4);
        this->ret(0x1a6cd7u, ret_pop);
        this->publish(0x1a6cd7u);
    }
    void finish_blocked_dec(std::uint32_t bytes, std::uint32_t ret_pop) {
        this->gp[ebp] = this->pop(0x1a6cf3u);
        this->gp[esp] = this->flags.plus(this->gp[esp], bytes, 4);
        this->ret(0x1a6cf7u, ret_pop);
        this->publish(0x1a6cf7u);
    }
    void finish_blocked_notified(std::uint32_t bytes, std::uint32_t ret_pop) {
        this->gp[edi] = this->pop(0x1a6d1fu);
        this->gp[esi] = this->pop(0x1a6d20u);
        this->gp[ebx] = this->pop(0x1a6d21u);
        this->gp[ebp] = this->pop(0x1a6d22u);
        this->gp[esp] = this->flags.plus(this->gp[esp], bytes, 4);
        this->ret(0x1a6d26u, ret_pop);
        this->publish(0x1a6d26u);
    }
    void finish_cooldown(std::uint32_t bytes, std::uint32_t ret_pop) {
        this->gp[ebp] = this->pop(0x1a6d2du);
        this->gp[esp] = this->flags.plus(this->gp[esp], bytes, 4);
        this->ret(0x1a6d31u, ret_pop);
        this->publish(0x1a6d31u);
    }

    void loaded(Access a, std::uint32_t, std::uint32_t value) {
        using enum Access;
        if (a == arg_pair_ptr_read) this->gp[ebp] = value;
        else if (a == cooldown_read || a == entrance_flag_read || a == players_table_init_read ||
                 a == object_table_loop_read || a == players_table_sel_read || a == sel_unit_handle_read ||
                 a == object_data_fwd_read || a == object_ptr_fwd_read || a == fwd_z_read ||
                 a == exit_flag_read || a == unit_handle_reset_read || a == matg_datum_read ||
                 a == mp_info_read || a == pair_blocked_read || a == game_time_blk_read)
            this->gp[eax] = value;
        else if (a == scenario_ptr_read || a == flag_pos_x_read || a == flag_pos_y_read ||
                 a == iter_player_ptr_read || a == object_data_loop_read || a == fwd_x_read ||
                 a == unit_handle_tp_read || a == tag_instances_read || a == mp_runtime_read ||
                 a == local_cd_int_read || a == unit_handle_blk_read)
            this->gp[ecx] = value;
        else if (a == netgame_flags_read || a == flag_pos_z_read || a == object_ptr_loop_read ||
                 a == object_table_fwd_read || a == fwd_y_read || a == tp_param_read ||
                 a == game_globals_read || a == matg_def_read || a == game_time_cd_read ||
                 a == players_table_blk_read)
            this->gp[edx] = value;
        else if (a == iter_unit_handle_read)
            this->gp[edi] = value;
        else if (a == iter_handle_win_read)
            this->gp[ebx] = value;
        else if (a == players_data_sel_read || a == players_data_blk_read)
            this->gp[esi] = value;
        else if (a == player_user_idx_cam_read)
            this->gp[esi] = (this->gp[esi] & ~0xffffu) | (value & 0xffffu);
        else if (a == tick_rate_cd_read)
            this->gp[eax] = sext16(std::uint16_t(value));
        else if (a == tick_rate_blk_read)
            this->gp[ecx] = sext16(std::uint16_t(value));
    }
    void stored(Access, std::uint32_t, std::uint32_t) {}

    void run() {
        Memory<Adapter> memory{*this};
        const auto outcome = logic::teleporter_pair_tick::run(memory, *this);
        this->reached(unsigned(outcome));
    }
};

template<class State, class Reference, class Route, class ExitProbe, class FlagPose, class BlockedHud, class BlockedNotify>
bool bridge(State &s, Reference reference, Route route, ExitProbe exit_probe, FlagPose flag_pose, BlockedHud blocked_hud, BlockedNotify blocked_notify) {
    return run_owner(s, 0x1a6a40u, 0x1a6d31u, reference_mode(), verify_mode(), coverage(), summary(), reference,
        [&](State &v, std::uint32_t *c, Trace<State> *t) {
            return Adapter<State, Route, ExitProbe, FlagPose, BlockedHud, BlockedNotify>(v, c, t, route, exit_probe, flag_pose, blocked_hud, blocked_notify);
        });
}
} // namespace halo2::native_teleporter_pair_tick_detail
