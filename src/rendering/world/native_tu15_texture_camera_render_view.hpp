#pragma once
// Boundary adapter for texture camera render view (25800).
#include "gameplay/native_tu15_small_queries_common.hpp"
#include "physics/runtime/native_tu15_matrix_leaves.hpp"
#include "rendering/world/native_tu15_texture_camera_render_view_systems.hpp"
#include <atomic>
#include <bit>
#include <cstdint>
#include <xmmintrin.h>

namespace halo2::native_texture_camera_render_view_detail {
using native_object_tick_detail::Trace;
using namespace native_object_tick_detail::boundary;
using native_small_queries_detail::flag;
using native_small_queries_detail::run_owner;
using native_small_queries_detail::VerifySummary;
using native_tu15_leaves::ordered_mul_ss;
namespace logic = halo2::native_texture_camera_render_view;
using Access = logic::Access;

inline bool reference_mode() { static const bool v = flag("HALO2_REFERENCE_TEXTURE_CAMERA_RENDER_VIEW"); return v; }
inline bool verify_mode() { static const bool v = flag("HALO2_VERIFY_TEXTURE_CAMERA_RENDER_VIEW"); return v; }

enum Branch : unsigned {
    view_nonzero,
    marker_unresolved,
    window_initialized,
    window_reused,
    fov_scaled,
    fov_kept,
    already_active,
    target_invalid,
    target_copied,
    state_reset,
    state_kept,
    branch_count,
};

inline std::atomic<std::uint64_t> &coverage() { static std::atomic<std::uint64_t> v{0}; return v; }
inline VerifySummary &summary() { static VerifySummary v{"Texture camera render view"}; return v; }

inline constexpr std::uint32_t sites[]{
    0x25807u, 0x25826u, 0x25834u, 0x25845u, 0x2584cu, 0x25850u, 0x25854u, 0x25858u,
    0x25860u, 0x25867u, 0x2586cu, 0x25870u, 0x25875u, 0x25879u, 0x2587fu, 0x25883u,
    0x25889u, 0x2588du, 0x25896u, 0x2589cu, 0x258a0u, 0x258a6u, 0x258aau, 0x258b4u,
    0x258bau, 0x258c2u, 0x258cau, 0x258eeu, 0x25908u, 0x25911u, 0x25926u, 0x25930u,
};
static_assert(sizeof(sites) / sizeof(sites[0]) == unsigned(Access::reset_flag_write) + 1u);

template<class State, class ResolveChild, class Dispatch>
struct Adapter : Port<State> {
    ResolveChild &resolve_child;
    Dispatch &dispatch;
    Adapter(State &s, std::uint32_t *c, Trace<State> *t, ResolveChild &rc, Dispatch &d)
        : Port<State>(s, c, t, {}), resolve_child(rc), dispatch(d) {}

    std::uint32_t instruction(Access a, std::uint32_t) const { return sites[unsigned(a)]; }
    void loaded(Access a, std::uint32_t, unsigned, std::uint32_t v) {
        auto &gp = this->gp;
        switch (a) {
        case Access::view_flag_read:
        case Access::init_flag_dword_read:
        case Access::local_pos_z_read:
        case Access::local_fwd_z_read:
        case Access::local_up_z_read:
        case Access::debug_ptr_read:
            gp[Register::eax] = v; break;
        case Access::init_flag_byte_read:
        case Access::active_flag_read:
            set_low_byte(gp[Register::eax], v); break;
        case Access::local_pos_x_read:
        case Access::local_fwd_x_read:
        case Access::local_up_x_read:
            gp[Register::ecx] = v; break;
        case Access::local_pos_y_read:
        case Access::local_fwd_y_read:
        case Access::local_up_y_read:
            gp[Register::edx] = v; break;
        case Access::debug_keep_flag_read:
            set_low_byte(gp[Register::ecx], v); break;
        default: break;
        }
    }

    std::uint32_t esp_off(std::uint32_t off) const { return this->gp[Register::esp] + off; }
    std::uint32_t prologue() {
        auto &gp = this->gp;
        gp[Register::esp] = this->flags.minus(gp[Register::esp], logic::frame_bytes, 4);
        this->push(0x25803u, gp[Register::ebx]);
        this->push(0x25804u, gp[Register::esi]);
        gp[Register::esi] = gp[Register::eax];
        return gp[Register::esi];
    }
    void zero_bl_test_flag_push_edi(std::uint32_t flag_word) {
        auto &gp = this->gp;
        set_low_byte(gp[Register::ebx], this->flags.logic((gp[Register::ebx] & 0xffu) ^ (gp[Register::ebx] & 0xffu), 1));
        this->flags.logic(flag_word & flag_word, 4);
        this->push(0x2580du, gp[Register::edi]);
    }
    bool call_resolve_marker() {
        auto &gp = this->gp;
        gp[Register::eax] = gp[Register::esp] + 0x10u;
        this->push(0x25818u, gp[Register::eax]);
        this->call(0x25819u, 0x2581eu, logic::resolve_marker_target, resolve_child);
        this->flags.logic((gp[Register::eax] & 0xffu) & (gp[Register::eax] & 0xffu), 1);
        return !this->flags.zf;
    }
    void set_ebx_one() { this->gp[Register::ebx] = 1u; }
    bool bit0_clear(std::uint32_t b) {
        this->flags.logic((this->gp[Register::ebx] & 0xffu) & (b & 0xffu), 1);
        return this->flags.zf;
    }
    std::uint32_t or_ebx(std::uint32_t v) {
        this->gp[Register::eax] = this->flags.logic(v | this->gp[Register::ebx], 4);
        return this->gp[Register::eax];
    }
    void prepare_window_copy() {
        this->gp[Register::ecx] = 0x46u;
        this->gp[Register::edi] = logic::window_base_addr;
    }
    void rep_movsd(std::uint32_t pc) {
        auto &gp = this->gp;
        const std::uint32_t delta = (this->s.other_flags & 1024u) ? 4294967292u : 4u;
        while (gp[Register::ecx]) {
            const auto x = this->read(pc, gp[Register::esi], 4);
            this->store(pc, gp[Register::edi], 4, x);
            gp[Register::esi] += delta;
            gp[Register::edi] += delta;
            --gp[Register::ecx];
        }
    }
    void copy_window_template() { rep_movsd(0x2584au); }
    void load_xmm0(std::uint32_t bits) { this->s.xmm[0] = _mm_set_ss(std::bit_cast<float>(bits)); }
    void compare_fov_zero(std::uint32_t bits) {
        this->flags.scalar_compare(this->s.xmm[0], _mm_set_ss(std::bit_cast<float>(bits)), true);
    }
    void capture_fov_ah_test() {
        auto &gp = this->gp;
        const std::uint32_t ah = (this->flags.bits() | 2u) & 0xffu;
        gp[Register::eax] = (gp[Register::eax] & 0xffff00ffu) | (ah << 8u);
        this->flags.logic(ah & 0x44u, 1);
    }
    bool fov_update_enabled() const { return this->flags.pf; }
    std::uint32_t mul_fov(std::uint32_t scale_bits) {
        this->s.xmm[0] = ordered_mul_ss(this->s.xmm[0], _mm_set_ss(std::bit_cast<float>(scale_bits)));
        return std::bit_cast<std::uint32_t>(_mm_cvtss_f32(this->s.xmm[0]));
    }
    void copy_shadow_and_submit_window() {
        auto &gp = this->gp;
        this->push(0x258d2u, gp[Register::ebx]);
        gp[Register::ecx] = 0x1du;
        gp[Register::esi] = 0x56ebbcu;
        gp[Register::edi] = 0x56ec30u;
        this->push(0x258e2u, logic::window_base_addr);
        rep_movsd(0x258e7u);
        this->call(0x258e9u, 0x258eeu, logic::submit_window_target,
                   [&](State &v) { v.required(0x258e9u, logic::submit_window_target, false); });
    }
    bool byte_is_zero(std::uint32_t b) {
        this->flags.logic((b & 0xffu) & (b & 0xffu), 1);
        return this->flags.zf;
    }
    std::uint32_t call_get_target_index() {
        this->call(0x258f7u, 0x258fcu, logic::get_target_index_target,
                   [&](State &v) { v.required(0x258f7u, logic::get_target_index_target, false); });
        return this->gp[Register::eax];
    }
    bool is_invalid_datum(std::uint32_t v) {
        this->flags.minus(v, 0xffffffffu, 4);
        return this->flags.zf;
    }
    void call_copy_target(std::uint32_t idx) {
        this->push(0x25901u, this->gp[Register::ebx]);
        this->push(0x25902u, idx);
        this->call(0x25903u, 0x25908u, logic::copy_target_target,
                   [&](State &v) { dispatch(v, logic::copy_target_target, 0x25903u, false); });
    }
    bool ptr_nonzero(std::uint32_t p) {
        this->flags.logic(p & p, 4);
        return !this->flags.zf;
    }
    void zero_camera_state() {
        auto &gp = this->gp;
        gp[Register::eax] = this->flags.logic(gp[Register::eax] ^ gp[Register::eax], 4);
        gp[Register::ecx] = 0xcu;
        gp[Register::edi] = logic::camera_state_addr;
        const std::uint32_t delta = (this->s.other_flags & 1024u) ? 4294967292u : 4u;
        while (gp[Register::ecx]) {
            this->store(0x25924u, gp[Register::edi], 4, gp[Register::eax]);
            gp[Register::edi] += delta;
            --gp[Register::ecx];
        }
    }
    void epilogue_and_return() {
        auto &gp = this->gp;
        gp[Register::edi] = this->pop(0x25935u);
        gp[Register::esi] = this->pop(0x25936u);
        set_low_byte(gp[Register::eax], gp[Register::ebx]);
        gp[Register::ebx] = this->pop(0x25939u);
        gp[Register::esp] = this->flags.plus(gp[Register::esp], logic::frame_bytes, 4);
        this->ret(0x2593du, 0u);
        this->publish(0x2593du);
    }
    void mark_view_nonzero() { this->reached(Branch::view_nonzero); }
    void mark_marker_unresolved() { this->reached(Branch::marker_unresolved); }
    void mark_window_initialized() { this->reached(Branch::window_initialized); }
    void mark_window_reused() { this->reached(Branch::window_reused); }
    void mark_fov_scaled() { this->reached(Branch::fov_scaled); }
    void mark_fov_kept() { this->reached(Branch::fov_kept); }
    void mark_already_active() { this->reached(Branch::already_active); }
    void mark_target_invalid() { this->reached(Branch::target_invalid); }
    void mark_target_copied() { this->reached(Branch::target_copied); }
    void mark_state_reset() { this->reached(Branch::state_reset); }
    void mark_state_kept() { this->reached(Branch::state_kept); }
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

template<class State, class Reference, class ResolveChild, class Dispatch>
bool bridge(State &s, Reference reference, ResolveChild resolve_child, Dispatch dispatch) {
    return run_owner(s, 0x25800u, 0x2593du, reference_mode(), verify_mode(), coverage(), summary(), reference,
                     [&](State &v, std::uint32_t *c, Trace<State> *t) {
                         return Adapter<State, ResolveChild, Dispatch>(v, c, t, resolve_child, dispatch);
                     });
}

} // namespace halo2::native_texture_camera_render_view_detail
