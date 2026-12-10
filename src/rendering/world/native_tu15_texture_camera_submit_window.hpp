#pragma once
// Boundary adapter for texture camera submit window (2B770).
#include "gameplay/native_tu15_small_queries_common.hpp"
#include "rendering/world/native_tu15_texture_camera_submit_window_systems.hpp"
#include <atomic>
#include <bit>
#include <cstdint>
#include <xmmintrin.h>

namespace halo2::native_texture_camera_submit_window_detail {
using native_object_tick_detail::Trace;
using namespace native_object_tick_detail::boundary;
using native_small_queries_detail::flag;
using native_small_queries_detail::run_owner;
using native_small_queries_detail::VerifySummary;
namespace logic = halo2::native_texture_camera_submit_window;
using Access = logic::Access;

inline bool reference_mode() { static const bool v = flag("HALO2_REFERENCE_TEXTURE_CAMERA_SUBMIT_WINDOW"); return v; }
inline bool verify_mode() { static const bool v = flag("HALO2_VERIFY_TEXTURE_CAMERA_SUBMIT_WINDOW"); return v; }

enum Branch : unsigned {
    cluster_resolved,
    cluster_fallback,
    clip_copied,
    clip_skipped,
    sky_invalid,
    zfar_unchanged,
    zfar_below_near,
    zfar_clamped,
    unit_vis_applied,
    unit_vis_skipped,
    scene_submitted,
    scene_skipped,
    branch_count,
};

inline std::atomic<std::uint64_t> &coverage() { static std::atomic<std::uint64_t> v{0}; return v; }
inline VerifySummary &summary() { static VerifySummary v{"Texture camera submit window"}; return v; }

inline constexpr std::uint32_t sites[]{
    0x2b776u, 0x2b77bu, 0x2b77du, 0x2b785u, 0x2b78cu, 0x2b790u, 0x2b793u, 0x2b797u,
    0x2b79au, 0x2b79du, 0x2b7a2u, 0x2b7a9u, 0x2b7adu, 0x2b7b3u, 0x2b7b7u, 0x2b7c2u,
    0x2b7d0u, 0x2b7d8u, 0x2b7deu, 0x2b7e2u, 0x2b7edu, 0x2b7f3u, 0x2b7f6u, 0x2b7fau,
    0x2b801u, 0x2b804u, 0x2b80bu, 0x2b811u, 0x2b816u, 0x2b81fu, 0x2b821u, 0x2b824u,
    0x2b827u, 0x2b82bu, 0x2b82fu, 0x2b841u, 0x2b84au, 0x2b84eu, 0x2b868u, 0x2b870u,
    0x2b874u, 0x2b878u, 0x2b87cu, 0x2b880u, 0x2b884u, 0x2b888u, 0x2b890u, 0x2b895u,
    0x2b8a0u, 0x2b8a6u, 0x2b8b9u, 0x2b8c1u, 0x2b8c7u, 0x2b8cbu, 0x2b8d1u, 0x2b8e0u,
    0x2b8e8u, 0x2b8f1u, 0x2b8f6u, 0x2b904u, 0x2b911u, 0x2b91eu, 0x2b924u, 0x2b929u,
    0x2b934u, 0x2b93du, 0x2b941u,
};
static_assert(sizeof(sites) / sizeof(sites[0]) == unsigned(Access::arg_extra_read) + 1u);

template<class State, class SceneChild, class Dispatch>
struct Adapter : Port<State> {
    SceneChild &scene_child;
    Dispatch &dispatch;
    Adapter(State &s, std::uint32_t *c, Trace<State> *t, SceneChild &sc, Dispatch &d)
        : Port<State>(s, c, t, {}), scene_child(sc), dispatch(d) {}

    std::uint32_t instruction(Access a, std::uint32_t) const { return sites[unsigned(a)]; }
    void loaded(Access a, std::uint32_t, unsigned, std::uint32_t v) {
        auto &gp = this->gp;
        switch (a) {
        case Access::default_plane_ptr_read:
        case Access::win_slot_read:
        case Access::win_slot_reload:
        case Access::resolved_leaf_read:
        case Access::vec_y_read:
        case Access::clip_x_read:
        case Access::win_object_read:
        case Access::arg_clip_z_read:
        case Access::arg_cluster_read:
            gp[Register::eax] = v; break;
        case Access::plane_w0_read:
        case Access::plane_w2_read:
        case Access::slot_cluster_read:
        case Access::win_slot_store_cluster_read:
        case Access::default_vec_ptr_read:
        case Access::vec_z_read:
        case Access::clip_y_read:
        case Access::obj_table_read:
        case Access::obj_entry_read:
        case Access::unit_vis_read:
        case Access::arg_win_obj_read:
        case Access::arg_leaf_read:
        case Access::arg_win_slot_read:
            gp[Register::ecx] = v; break;
        case Access::plane_w1_read:
        case Access::plane_w3_read:
        case Access::slot_leaf_read:
        case Access::win_slot_store_leaf_read:
        case Access::vec_x_read:
        case Access::clip_z_read:
        case Access::unit_table_ptr_read:
        case Access::unit_table_data_read:
        case Access::arg_portal_read:
        case Access::arg_flags2_read:
        case Access::arg_extra_read:
            gp[Register::edx] = v; break;
        case Access::win_arg_read:
            gp[Register::ebp] = v; break;
        case Access::resolved_cluster_read:
            gp[Register::esi] = v; break;
        case Access::portal_flag_dword_read:
            gp[Register::ebx] = v; break;
        case Access::clip_flag_read:
        case Access::sky_valid_read:
            set_low_byte(gp[Register::eax], v); break;
        default: break;
        }
    }

    std::uint32_t esp_off(std::uint32_t off) const { return this->gp[Register::esp] + off; }
    std::uint32_t xmm0_bits() const { return std::bit_cast<std::uint32_t>(_mm_cvtss_f32(this->s.xmm[0])); }

    void alloc_frame(std::uint32_t bytes) {
        this->gp[Register::esp] = this->flags.minus(this->gp[Register::esp], bytes, 4);
    }
    void zero_xmm0_push_ebx_ebp() {
        this->s.xmm[0] = _mm_xor_ps(this->s.xmm[0], this->s.xmm[0]);
        this->push(0x2b783u, this->gp[Register::ebx]);
        this->push(0x2b784u, this->gp[Register::ebp]);
    }
    std::uint32_t shift_slot_and_push_esi(std::uint32_t slot) {
        this->gp[Register::eax] = this->flags.shift(slot, 2u, 4);
        this->push(0x2b7a8u, this->gp[Register::esi]);
        return this->gp[Register::eax];
    }
    void push_edi_prepare_cluster_call() {
        this->push(0x2b7bdu, this->gp[Register::edi]);
        this->gp[Register::eax] = this->gp[Register::esp] + 0x18u;
    }
    void prepare_cluster_args(std::uint32_t win) {
        auto &gp = this->gp;
        gp[Register::ebx] = this->flags.logic(gp[Register::ebx] ^ gp[Register::ebx], 4);
        gp[Register::edx] = win + 0xcu;
        this->push(0x2b7cbu, gp[Register::eax]);
        gp[Register::edi] = gp[Register::esp] + 0x20u;
    }
    bool call_resolve_cluster() {
        this->call(0x2b7e6u, 0x2b7ebu, logic::resolve_cluster_target,
                   [&](State &v) { v.required(0x2b7e6u, logic::resolve_cluster_target, false); });
        this->flags.logic((this->gp[Register::eax] & 0xffu) & (this->gp[Register::eax] & 0xffu), 1);
        return !this->flags.zf;
    }
    std::uint32_t add_four(std::uint32_t v) {
        this->gp[Register::ecx] = this->flags.plus(v, 4u, 4);
        return this->gp[Register::ecx];
    }
    void setup_portal_clip_regs(std::uint32_t cluster) {
        auto &gp = this->gp;
        gp[Register::ebx] = gp[Register::esp] + 0x17u;
        gp[Register::edi] = gp[Register::esp] + 0x28u;
        gp[Register::edx] = gp[Register::esp] + 0x38u;
        gp[Register::ecx] = cluster;
    }
    std::uint32_t call_portal_clip() {
        this->call(0x2b845u, 0x2b84au, logic::query_portal_clip_target,
                   [&](State &v) { dispatch(v, logic::query_portal_clip_target, 0x2b845u, false); });
        return this->gp[Register::eax];
    }
    void call_sky_clip(std::uint32_t portal_dw, std::uint32_t win, std::uint32_t cluster) {
        auto &gp = this->gp;
        this->push(0x2b852u, 1u);
        this->push(0x2b854u, portal_dw);
        gp[Register::edx] = win + 0x18u;
        this->push(0x2b858u, gp[Register::edx]);
        gp[Register::eax] = win + 0xcu;
        this->push(0x2b85cu, gp[Register::eax]);
        gp[Register::eax] = gp[Register::esp] + 0x68u;
        gp[Register::ecx] = cluster;
        this->call(0x2b863u, 0x2b868u, logic::query_sky_clip_target,
                   [&](State &v) { dispatch(v, logic::query_sky_clip_target, 0x2b863u, false); });
    }
    bool byte_is_zero(std::uint32_t b) {
        this->flags.logic((b & 0xffu) & (b & 0xffu), 1);
        return this->flags.zf;
    }
    bool zfar_gt_sky(std::uint32_t win_zf, std::uint32_t sky_zf) {
        this->s.xmm[1] = _mm_set_ss(std::bit_cast<float>(win_zf));
        this->s.xmm[0] = _mm_set_ss(std::bit_cast<float>(sky_zf));
        this->flags.scalar_compare(this->s.xmm[1], this->s.xmm[0], false);
        return !(this->flags.cf || this->flags.zf);
    }
    bool sky_gt_znear(std::uint32_t win_zn) {
        this->flags.scalar_compare(this->s.xmm[0], _mm_set_ss(std::bit_cast<float>(win_zn)), false);
        return !(this->flags.cf || this->flags.zf);
    }
    void call_compute_frustum(std::uint32_t win) {
        auto &gp = this->gp;
        gp[Register::edi] = win + 0xcu;
        gp[Register::esi] = gp[Register::esp] + 0x28u;
        gp[Register::eax] = gp[Register::edi];
        this->call(0x2b8b4u, 0x2b8b9u, logic::compute_frustum_target,
                   [&](State &v) { v.required(0x2b8b4u, logic::compute_frustum_target, false); });
    }
    bool is_invalid_datum(std::uint32_t v) {
        this->flags.minus(v, 0xffffffffu, 4);
        return this->flags.zf;
    }
    std::uint32_t unit_slot_offset(std::uint32_t oent) {
        auto &gp = this->gp;
        gp[Register::ecx] = this->flags.logic(oent & 0xffffu, 4);
        gp[Register::ecx] = this->flags.product(gp[Register::ecx], 0x21cu);
        return gp[Register::ecx];
    }
    void prepare_unit_vis() { this->gp[Register::esi] = this->gp[Register::esp] + 0x40u; }
    void call_apply_unit_vis() {
        this->call(0x2b8ecu, 0x2b8f1u, logic::apply_unit_vis_target,
                   [&](State &v) { dispatch(v, logic::apply_unit_vis_target, 0x2b8ecu, false); });
    }
    bool fov_gt_threshold(std::uint32_t fov, std::uint32_t thresh) {
        this->s.xmm[0] = _mm_set_ss(std::bit_cast<float>(fov));
        this->flags.scalar_compare(this->s.xmm[0], _mm_set_ss(std::bit_cast<float>(thresh)), false);
        return !(this->flags.cf || this->flags.zf);
    }
    void push_scene_arg0() {
        auto &gp = this->gp;
        gp[Register::edx] = gp[Register::esp] + 0x40u;
        this->push(0x2b903u, gp[Register::edx]);
    }
    void push_scene_args_1_2(std::uint32_t win) {
        this->push(0x2b908u, 0u);
        this->gp[Register::eax] = win + 0xf4u;
        this->push(0x2b910u, this->gp[Register::eax]);
    }
    void push_scene_args_3_4_5() {
        this->push(0x2b915u, 0xffffffffu);
        this->push(0x2b917u, 0u);
        this->gp[Register::ecx] = this->gp[Register::esp] + 0x6cu;
        this->push(0x2b91du, this->gp[Register::ecx]);
    }
    void push_scene_args_6_7_8(std::uint32_t p_arg, std::uint32_t cz_arg) {
        this->push(0x2b921u, p_arg);
        this->push(0x2b922u, this->gp[Register::ebx]);
        this->push(0x2b923u, cz_arg);
    }
    void push_scene_arg_9(std::uint32_t wobj_arg) { this->push(0x2b928u, wobj_arg); }
    void push_scene_args_10_11() {
        this->push(0x2b92du, 0u);
        this->gp[Register::edx] = this->gp[Register::esp] + 0x54u;
        this->push(0x2b933u, this->gp[Register::edx]);
    }
    void push_scene_args_12_13(std::uint32_t cl_arg, std::uint32_t lf_arg) {
        this->push(0x2b93bu, cl_arg);
        this->push(0x2b93cu, lf_arg);
    }
    void push_scene_arg_14(std::uint32_t f2_arg) { this->push(0x2b940u, f2_arg); }
    void push_scene_args_15_16_and_call(std::uint32_t win, std::uint32_t wslot_arg, std::uint32_t) {
        auto &gp = this->gp;
        gp[Register::eax] = win + 0x80u;
        this->push(0x2b94bu, gp[Register::eax]);
        this->push(0x2b94cu, wslot_arg);
        gp[Register::eax] = gp[Register::edi];
        this->call(0x2b94fu, 0x2b954u, logic::render_scene_target, scene_child);
    }
    void epilogue_and_return() {
        auto &gp = this->gp;
        gp[Register::edi] = this->pop(0x2b954u);
        gp[Register::esi] = this->pop(0x2b955u);
        gp[Register::ebp] = this->pop(0x2b956u);
        gp[Register::ebx] = this->pop(0x2b957u);
        gp[Register::esp] = this->flags.plus(gp[Register::esp], logic::frame_bytes, 4);
        this->ret(0x2b95eu, 8u);
        this->publish(0x2b95eu);
    }
    void mark_cluster_resolved() { this->reached(Branch::cluster_resolved); }
    void mark_cluster_fallback() { this->reached(Branch::cluster_fallback); }
    void mark_clip_copied() { this->reached(Branch::clip_copied); }
    void mark_clip_skipped() { this->reached(Branch::clip_skipped); }
    void mark_sky_invalid() { this->reached(Branch::sky_invalid); }
    void mark_zfar_unchanged() { this->reached(Branch::zfar_unchanged); }
    void mark_zfar_below_near() { this->reached(Branch::zfar_below_near); }
    void mark_zfar_clamped() { this->reached(Branch::zfar_clamped); }
    void mark_unit_vis_applied() { this->reached(Branch::unit_vis_applied); }
    void mark_unit_vis_skipped() { this->reached(Branch::unit_vis_skipped); }
    void mark_scene_submitted() { this->reached(Branch::scene_submitted); }
    void mark_scene_skipped() { this->reached(Branch::scene_skipped); }
    using Port<State>::read;
    template<unsigned N, class A>
    std::uint32_t read(A a, std::uint32_t addr) {
        const auto v = Port<State>::read(this->instruction(a, addr), addr, N);
        if constexpr (requires(Adapter &self) { self.loaded(a, addr, N, v); }) this->loaded(a, addr, N, v);
        return v;
    }
    template<unsigned N, class A>
    void write(A a, std::uint32_t addr, std::uint32_t val) {
        Port<State>::store(this->instruction(a, addr), addr, N, val);
    }
    void run() {
        logic::Runtime::run(*this);
    }
};

template<class State, class Reference, class SceneChild, class Dispatch>
bool bridge(State &s, Reference reference, SceneChild scene_child, Dispatch dispatch) {
    return run_owner(s, 0x2b770u, 0x2b95eu, reference_mode(), verify_mode(), coverage(), summary(), reference,
                     [&](State &v, std::uint32_t *c, Trace<State> *t) {
                         return Adapter<State, SceneChild, Dispatch>(v, c, t, scene_child, dispatch);
                     });
}

} // namespace halo2::native_texture_camera_submit_window_detail
