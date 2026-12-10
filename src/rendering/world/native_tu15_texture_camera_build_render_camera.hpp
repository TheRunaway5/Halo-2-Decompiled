#pragma once
// Boundary adapter for texture camera build render camera (229A90).
#include "gameplay/native_tu15_small_queries_common.hpp"
#include "rendering/world/native_tu15_texture_camera_build_render_camera_systems.hpp"
#include <atomic>
#include <cstdint>

namespace halo2::native_texture_camera_build_render_camera_detail {
using native_object_tick_detail::Trace;
using namespace native_object_tick_detail::boundary;
using native_small_queries_detail::flag;
using native_small_queries_detail::run_owner;
using native_small_queries_detail::VerifySummary;
namespace logic = halo2::native_texture_camera_build_render_camera;
using Access = logic::Access;

inline bool reference_mode() { static const bool v = flag("HALO2_REFERENCE_TEXTURE_CAMERA_BUILD_RENDER_CAMERA"); return v; }
inline bool verify_mode() { static const bool v = flag("HALO2_VERIFY_TEXTURE_CAMERA_BUILD_RENDER_CAMERA"); return v; }

enum Branch : unsigned {
    fallback_camera,
    gg_null,
    override_disabled,
    override_wrong_mode,
    override_not_ready,
    override_applied,
    no_windows_clear_letterbox,
    letterbox_inactive,
    letterbox_applied,
    branch_count,
};

inline std::atomic<std::uint64_t> &coverage() { static std::atomic<std::uint64_t> v{0}; return v; }
inline VerifySummary &summary() { static VerifySummary v{"Texture camera build render camera"}; return v; }

inline constexpr std::uint32_t sites[]{
    0x229a97u, 0x229a9fu, 0x229aa2u, 0x229aa5u, 0x229aaeu, 0x229ab5u, 0x229ab9u, 0x229abfu,
    0x229ac9u, 0x229ad8u, 0x229adeu, 0x229aebu, 0x229aeeu, 0x229af1u, 0x229af5u, 0x229afau,
    0x229afeu, 0x229b00u, 0x229b04u, 0x229b07u, 0x229b0au, 0x229b0eu, 0x229b14u, 0x229b18u,
    0x229b1au, 0x229b1eu, 0x229b21u, 0x229b24u, 0x229b2cu, 0x229b30u, 0x229b34u, 0x229b38u,
    0x229b3cu, 0x229b49u, 0x229b82u, 0x229b9au, 0x229ba3u, 0x229bb4u, 0x229bc7u, 0x229bd0u,
    0x229bd4u, 0x229bf1u, 0x229bf7u, 0x229bfdu, 0x229c03u, 0x229c09u, 0x229c0eu, 0x229c14u,
    0x229c1au, 0x229c1eu,
};
static_assert(sizeof(sites) / sizeof(sites[0]) == unsigned(Access::fb_w3_write) + 1u);

template<class State, class OverrideChild, class Dispatch>
struct Adapter : Port<State> {
    OverrideChild &override_child;
    Dispatch &dispatch;
    Adapter(State &s, std::uint32_t *c, Trace<State> *t, OverrideChild &oc, Dispatch &d)
        : Port<State>(s, c, t, {}), override_child(oc), dispatch(d) {}

    std::uint32_t instruction(Access a, std::uint32_t) const { return sites[unsigned(a)]; }
    void loaded(Access a, std::uint32_t, unsigned, std::uint32_t v) {
        auto &gp = this->gp;
        switch (a) {
        case Access::out_arg_read: gp[Register::ebp] = v; break;
        case Access::game_globals_read:
        case Access::zero_x_read:
        case Access::right_vec_ptr_read:
        case Access::right_z_read:
        case Access::fwd_y_read:
        case Access::local_cam_ptr_reload:
        case Access::arg_a_reload:
        case Access::window_count_read:
        case Access::src_cam_letterbox_read:
        case Access::fb_w2_read:
        case Access::fb_cam_arg_read:
            gp[Register::eax] = v; break;
        case Access::src_cam_arg_read:
        case Access::arg_a_read:
            gp[Register::esi] = v; break;
        case Access::override_flag_read:
            set_low_byte(gp[Register::ecx], v); break;
        case Access::zero_vec_ptr_read:
        case Access::zero_z_read:
        case Access::right_y_read:
        case Access::fwd_x_read:
        case Access::arg_b_read:
        case Access::fb_w1_read:
            gp[Register::edx] = v; break;
        case Access::zero_y_read:
        case Access::right_x_read:
        case Access::fwd_vec_ptr_read:
        case Access::fwd_z_read:
        case Access::arg_b_reload:
        case Access::fb_w0_read:
        case Access::fb_w3_read:
            gp[Register::ecx] = v; break;
        case Access::letterbox_read:
            set_low_byte(gp[Register::eax], v); break;
        default: break;
        }
    }

    std::uint32_t esp_off(std::uint32_t off) const { return this->gp[Register::esp] + off; }
    std::uint32_t current_ebx() const { return this->gp[Register::ebx]; }
    std::uint32_t current_ecx() const { return this->gp[Register::ecx]; }

    std::uint32_t prologue_begin() {
        auto &gp = this->gp;
        gp[Register::esp] = this->flags.minus(gp[Register::esp], logic::frame_bytes, 4);
        this->flags.logic(gp[Register::eax] & gp[Register::eax], 4);
        this->push(0x229a95u, gp[Register::ebx]);
        this->push(0x229a96u, gp[Register::ebp]);
        return gp[Register::eax];
    }
    void prologue_finish() {
        auto &gp = this->gp;
        this->push(0x229a9bu, gp[Register::esi]);
        gp[Register::ebx] = gp[Register::edx];
        this->push(0x229a9eu, gp[Register::edi]);
    }
    void test_dword(std::uint32_t v) { this->flags.logic(v & v, 4); }
    bool byte_is_zero(std::uint32_t b) {
        this->flags.logic((b & 0xffu) & (b & 0xffu), 1);
        return this->flags.zf;
    }
    bool mode_eq_three(std::uint32_t mode) {
        this->flags.minus(mode, 3u, 4);
        return this->flags.zf;
    }
    bool call_override_ready() {
        this->call(0x229acfu, 0x229ad4u, logic::override_ready_target, override_child);
        this->flags.logic((this->gp[Register::eax] & 0xffu) & (this->gp[Register::eax] & 0xffu), 1);
        return !this->flags.zf;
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
    void copy_src_camera_to_local() {
        this->gp[Register::ecx] = 0x15u;
        this->gp[Register::edi] = this->gp[Register::esp] + 0x18u;
        rep_movsd(0x229ae9u);
    }
    std::uint32_t compute_local_cam_ptr() {
        this->gp[Register::edx] = this->gp[Register::esp] + 0x18u;
        return this->gp[Register::edx];
    }
    void call_resolve_window_bounds() {
        this->gp[Register::edi] = this->gp[Register::esp] + 0x70u;
        this->call(0x229b44u, 0x229b49u, logic::resolve_window_bounds_target,
                   [&](State &v) { v.required(0x229b44u, logic::resolve_window_bounds_target, false); });
    }
    void call_build_viewport(std::uint32_t arg_b2) {
        auto &gp = this->gp;
        gp[Register::eax] = gp[Register::esp] + 0x14u;
        this->push(0x229b51u, gp[Register::eax]);
        this->push(0x229b52u, arg_b2);
        this->push(0x229b53u, gp[Register::esi]);
        gp[Register::edx] = gp[Register::esp] + 0x84u;
        gp[Register::ecx] = gp[Register::edi];
        gp[Register::eax] = gp[Register::ebx];
        this->call(0x229b5fu, 0x229b64u, logic::build_viewport_target,
                   [&](State &v) { v.required(0x229b5fu, logic::build_viewport_target, false); });
    }
    void call_build_render_bounds(std::uint32_t out) {
        auto &gp = this->gp;
        gp[Register::edx] = out + 0xb0u;
        this->push(0x229b6au, gp[Register::edx]);
        gp[Register::eax] = gp[Register::esp] + 0x7cu;
        this->push(0x229b6fu, gp[Register::eax]);
        gp[Register::ecx] = gp[Register::edi];
        gp[Register::ebx] = out + 0xb8u;
        this->push(0x229b78u, gp[Register::ecx]);
        gp[Register::esi] = gp[Register::esp] + 0x20u;
        this->call(0x229b7du, 0x229b82u, logic::build_render_bounds_target,
                   [&](State &v) { v.required(0x229b7du, logic::build_render_bounds_target, false); });
    }
    void call_build_camera(std::uint32_t out) {
        auto &gp = this->gp;
        gp[Register::edx] = gp[Register::edi];
        gp[Register::esi] = out + 0x80u;
        this->push(0x229b8eu, gp[Register::edx]);
        gp[Register::edx] = gp[Register::esp] + 0x7cu;
        gp[Register::ecx] = gp[Register::esi];
        this->call(0x229b95u, 0x229b9au, logic::build_camera_target,
                   [&](State &v) { v.required(0x229b95u, logic::build_camera_target, false); });
    }
    void call_update_screen_effects() {
        this->call(0x229b9eu, 0x229ba3u, logic::update_screen_effects_target,
                   [&](State &v) { v.required(0x229b9eu, logic::update_screen_effects_target, false); });
    }
    bool count_positive(std::uint32_t v) {
        this->flags.logic(v & v, 4);
        return !this->flags.zf && (this->flags.sf == this->flags.of);
    }
    void prepare_copy_camera(std::uint32_t out) {
        this->gp[Register::edi] = out + 0xcu;
        this->gp[Register::ecx] = 0x1du;
    }
    void copy_camera_and_exit_a() {
        auto &gp = this->gp;
        rep_movsd(0x229bbbu);
        gp[Register::edi] = this->pop(0x229bbdu);
        gp[Register::esi] = this->pop(0x229bbeu);
        gp[Register::ebp] = this->pop(0x229bbfu);
        gp[Register::ebx] = this->pop(0x229bc0u);
        gp[Register::esp] = this->flags.plus(gp[Register::esp], logic::frame_bytes, 4);
        this->ret(0x229bc4u, 16u);
        this->publish(0x229bc4u);
    }
    void call_apply_letterbox(std::uint32_t user_word) {
        this->gp[Register::eax] = static_cast<std::uint32_t>(static_cast<std::int32_t>(static_cast<std::int16_t>(user_word & 0xffffu)));
        this->call(0x229bd8u, 0x229bddu, logic::apply_letterbox_target,
                   [&](State &v) { dispatch(v, logic::apply_letterbox_target, 0x229bd8u, false); });
    }
    void copy_camera_and_exit_b(std::uint32_t out) {
        auto &gp = this->gp;
        gp[Register::edi] = out + 0xcu;
        gp[Register::ecx] = 0x1du;
        rep_movsd(0x229be5u);
        gp[Register::edi] = this->pop(0x229be7u);
        gp[Register::esi] = this->pop(0x229be8u);
        gp[Register::ebp] = this->pop(0x229be9u);
        gp[Register::ebx] = this->pop(0x229beau);
        gp[Register::esp] = this->flags.plus(gp[Register::esp], logic::frame_bytes, 4);
        this->ret(0x229beeu, 16u);
        this->publish(0x229beeu);
    }
    void call_fallback_build_camera(std::uint32_t out) {
        auto &gp = this->gp;
        gp[Register::esi] = out + 0x80u;
        this->push(0x229c2au, 0u);
        gp[Register::edx] = this->flags.logic(gp[Register::edx] ^ gp[Register::edx], 4);
        gp[Register::ecx] = gp[Register::esi];
        this->call(0x229c30u, 0x229c35u, logic::build_camera_target,
                   [&](State &v) { v.required(0x229c30u, logic::build_camera_target, false); });
    }
    void copy_camera_and_exit_tail(std::uint32_t out) {
        auto &gp = this->gp;
        gp[Register::edi] = out + 0xcu;
        gp[Register::ecx] = 0x1du;
        rep_movsd(0x229c3du);
        gp[Register::edi] = this->pop(0x229c3fu);
        gp[Register::esi] = this->pop(0x229c40u);
        gp[Register::ebp] = this->pop(0x229c41u);
        gp[Register::ebx] = this->pop(0x229c42u);
        gp[Register::esp] = this->flags.plus(gp[Register::esp], logic::frame_bytes, 4);
        this->ret(0x229c46u, 16u);
        this->publish(0x229c46u);
    }
    void mark_fallback_camera() { this->reached(Branch::fallback_camera); }
    void mark_gg_null() { this->reached(Branch::gg_null); }
    void mark_override_disabled() { this->reached(Branch::override_disabled); }
    void mark_override_wrong_mode() { this->reached(Branch::override_wrong_mode); }
    void mark_override_not_ready() { this->reached(Branch::override_not_ready); }
    void mark_override_applied() { this->reached(Branch::override_applied); }
    void mark_no_windows_clear_letterbox() { this->reached(Branch::no_windows_clear_letterbox); }
    void mark_letterbox_inactive() { this->reached(Branch::letterbox_inactive); }
    void mark_letterbox_applied() { this->reached(Branch::letterbox_applied); }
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

template<class State, class Reference, class OverrideChild, class Dispatch>
bool bridge(State &s, Reference reference, OverrideChild override_child, Dispatch dispatch) {
    return run_owner(s, 0x229a90u, 0x229c46u, reference_mode(), verify_mode(), coverage(), summary(), reference,
                     [&](State &v, std::uint32_t *c, Trace<State> *t) {
                         return Adapter<State, OverrideChild, Dispatch>(v, c, t, override_child, dispatch);
                     });
}

} // namespace halo2::native_texture_camera_build_render_camera_detail
