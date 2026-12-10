#pragma once
// Boundary adapter for render target select and viewport configure, 14BA0
// (native_tu15_render_target_select_systems.hpp).
// ABI: AL = use_depth, stack (int16 target_id, int16 slice_idx) (RET 8).
// Calls direct run_1dcd0, run_1dd00, run_1cd10, run_25940; dispatches 0x407C00,
// 0x32CC0C, 0x4021E0; uses canonical_branch and required-zero route.
// HALO2_REFERENCE_RENDER_TARGET_SELECT=1 restores the translated body.
// HALO2_VERIFY_RENDER_TARGET_SELECT=1 records the native run and replays
// the unmodified translated body against it.
#include "gameplay/native_tu15_small_queries_common.hpp"
#include "rendering/effects/native_tu15_render_target_select_systems.hpp"
#include <bit>
#include <xmmintrin.h>

namespace halo2::native_render_target_select_detail {
using native_object_tick_detail::Trace;
using namespace native_object_tick_detail::boundary;
using native_small_queries_detail::flag;
using native_small_queries_detail::VerifySummary;
using native_small_queries_detail::run_owner;
namespace logic = halo2::native_render_target_select;
using Access = logic::render_target_select::Access;
using Outcome = logic::render_target_select::Outcome;

inline bool reference_mode() { static const bool v = flag("HALO2_REFERENCE_RENDER_TARGET_SELECT"); return v; }
inline bool verify_mode() { static const bool v = flag("HALO2_VERIFY_RENDER_TARGET_SELECT"); return v; }
enum Branch : unsigned {
    required_zero_target,
    viewport_fixed_128,
    viewport_surface_desc,
    viewport_fullscreen_640x480,
    viewport_scaled_unclamped,
    viewport_scaled_clamped_min,
    viewport_scaled_clamped_max,
    viewport_scaled_default_one,
    branch_count,
};
static_assert(unsigned(Outcome::viewport_scaled_default_one) == Branch::viewport_scaled_default_one);
inline std::atomic<std::uint64_t> &coverage() { static std::atomic<std::uint64_t> v{0}; return v; }
inline VerifySummary &summary() { static VerifySummary v{"Render target select"}; return v; }

inline std::uint32_t widen16(std::uint32_t raw) {
    return static_cast<std::uint32_t>(static_cast<std::int32_t>(static_cast<std::int16_t>(raw & 0xffffu)));
}
inline __m128 scalar(std::uint32_t bits) { return _mm_set_ss(std::bit_cast<float>(bits)); }

inline constexpr std::uint32_t sites[]{
    0x14ba5u, 0x14baeu, 0x14bb9u, 0x14bbeu, 0u,       0u,       0u,       0x14c53u,
    0x14c5bu, 0x14c63u, 0x14c66u, 0x14c75u, 0x14d13u, 0x14d27u, 0x14d33u, 0x14d37u,
    0x14d40u, 0x14e7eu, 0x14d49u, 0x14d7bu, 0x14d7fu, 0x14d85u, 0x14d89u, 0x14d8du,
    0x14d91u, 0x14da1u, 0x14dacu, 0x14db0u, 0x14db4u, 0x14dbcu, 0x14dcdu, 0x14dd6u,
    0x14ddeu, 0x14debu, 0x14df8u, 0x14e00u, 0x14e08u, 0x14e0eu, 0x14e15u, 0x14e19u,
    0x14e1du, 0x14e26u, 0x14e2du, 0x14e31u, 0x14e35u, 0x14e39u, 0x14e42u, 0x14e46u,
    0x14e4fu, 0x14e53u, 0x14e57u, 0x14e60u, 0x14e69u, 0x14e6du, 0x14e71u, 0x14e75u,
    0x14e89u, 0x14e8fu, 0x14e98u,
};
static_assert(sizeof(sites) / sizeof(sites[0]) == unsigned(Access::vp_maxz_write) + 1u);

template<class State, class CanonFn, class FirstChild, class AtChild, class BindChild, class ActiveChild, class Dispatch>
struct Adapter : Port<State> {
    CanonFn &canon_fn;
    FirstChild &first_child;
    AtChild &at_child;
    BindChild &bind_child;
    ActiveChild &active_child;
    Dispatch &dispatch_child;
    std::uint32_t active_branch_pc = 0u;
    bool did_required_zero = false;
    Adapter(State &s, std::uint32_t *c, Trace<State> *t, CanonFn &cf, FirstChild &fc,
            AtChild &ac, BindChild &bc, ActiveChild &actc, Dispatch &dc)
        : Port<State>(s, c, t, {}), canon_fn(cf), first_child(fc), at_child(ac),
          bind_child(bc), active_child(actc), dispatch_child(dc) {}

    std::uint32_t instruction(Access a, std::uint32_t) const {
        if (a == Access::case_surface_read) {
            return active_branch_pc;
        }
        if (a == Access::case_depth_read) {
            switch (active_branch_pc) {
            case 0x14bc5u: return 0x14bcbu;
            case 0x14c01u: return 0x14c07u;
            case 0x14c17u: return 0x14c21u;
            case 0x14c2cu: return 0x14c36u;
            case 0x14c9bu: return 0x14ca2u;
            case 0x14caau: return 0x14cb0u;
            case 0x14cb8u: return 0x14cbeu;
            case 0x14cc6u: return 0x14cccu;
            case 0x14cd4u: return 0x14cdau;
            case 0x14ce2u: return 0x14ce8u;
            default:       return 0x14cf6u; // 0x14cf0
            }
        }
        if (a == Access::case_clear_set_write) {
            switch (active_branch_pc) {
            case 0x14bc5u: return 0x14bd1u;
            case 0x14bdbu: return 0x14be1u;
            default:       return 0x14c0du; // 0x14c01
            }
        }
        return sites[unsigned(a)];
    }

    std::uint32_t esp_off(std::uint32_t off) const { return this->gp[esp] + off; }
    std::uint32_t current_edx() const { return this->gp[edx]; }

    void prologue_begin() {
        auto &gp = this->gp;
        gp[esp] = this->flags.minus(gp[esp], logic::stack_frame_bytes, 4);
        this->push(0x14ba3u, gp[ebx]);
        this->push(0x14ba4u, gp[ebp]);
    }

    std::uint32_t prologue_finish(std::uint32_t raw_target) {
        auto &gp = this->gp;
        gp[ebp] = widen16(raw_target);
        this->push(0x14baau, gp[esi]);
        this->push(0x14babu, gp[edi]);
        set_low_byte(gp[ebx], gp[eax] & 0xffu);
        return gp[ebp];
    }

    void zero_edi_esi() {
        auto &gp = this->gp;
        gp[edi] = this->flags.logic(gp[edi] ^ gp[edi], 4);
        gp[esi] = this->flags.logic(gp[esi] ^ gp[esi], 4);
    }

    std::uint32_t canonicalize_branch(std::uint32_t raw_branch) {
        active_branch_pc = canon_fn(raw_branch, this->s.image);
        return active_branch_pc;
    }

    void handle_required_zero() {
        did_required_zero = true;
        this->reached(Branch::required_zero_target);
        this->at(0x14bbeu);
        this->enter(0u, [&](State &st) { st.required(0x14bbeu, 0u, true); });
        this->publish(0x14bbeu);
    }

    [[noreturn]] void throw_bad_branch() {
        throw std::runtime_error("Required original solver dispatch target unavailable");
    }

    void call_surface_first_with_depth(std::uint32_t id, std::uint32_t call_pc, std::uint32_t ret_pc) {
        this->gp[eax] = id;
        this->call(call_pc, ret_pc, logic::surface_first_target, first_child);
    }

    void move_eax_to_edi() { this->gp[edi] = this->gp[eax]; }

    std::uint32_t call_shadow_first(std::uint32_t call_pc, std::uint32_t ret_pc) {
        this->gp[eax] = 9u;
        this->call(call_pc, ret_pc, logic::surface_first_target, first_child);
        this->gp[esi] = this->gp[eax];
        return this->gp[esi];
    }

    void set_eax_nine() { this->gp[eax] = 9u; }

    std::uint32_t call_shadow_second(std::uint32_t call_pc, std::uint32_t ret_pc) {
        this->call(call_pc, ret_pc, logic::surface_first_target, first_child);
        return this->gp[eax];
    }

    void call_surface_first_clear_depth(std::uint32_t id) {
        this->gp[eax] = id;
        this->call(0x14d0au, 0x14d0fu, logic::surface_first_target, first_child);
        this->gp[esi] = this->flags.logic(this->gp[esi] ^ this->gp[esi], 4);
        this->gp[edi] = this->gp[eax];
    }

    void call_surface_at_clear_depth(std::uint32_t slice) {
        this->gp[edx] = widen16(slice);
        this->gp[eax] = 0xdu;
        this->call(0x14c7fu, 0x14c84u, logic::surface_at_target, at_child);
        this->gp[esi] = this->flags.logic(this->gp[esi] ^ this->gp[esi], 4);
        this->gp[edi] = this->gp[eax];
    }

    void zero_esi() { this->gp[esi] = this->flags.logic(this->gp[esi] ^ this->gp[esi], 4); }

    void bind_render_target(std::uint32_t clear_arg) {
        auto &gp = this->gp;
        set_low_byte(gp[ebx], this->flags.minus(0u, gp[ebx] & 0xffu, 1));
        this->push(0x14d19u, clear_arg);
        gp[ebx] = this->flags.borrow(gp[ebx], gp[ebx], 4);
        gp[ebx] = this->flags.logic(gp[ebx] & gp[esi], 4);
        gp[eax] = gp[ebx];
        gp[esi] = gp[edi];
        this->call(0x14d22u, 0x14d27u, logic::render_target_bind_target, bind_child);
    }

    bool is_fixed_viewport_mode(std::uint32_t mode) {
        this->flags.minus(mode & 0xffffu, 2u, 2);
        return this->flags.zf;
    }

    void zero_eax() { this->gp[eax] = this->flags.logic(this->gp[eax] ^ this->gp[eax], 4); }
    void set_eax_fixed_extent() { this->gp[eax] = logic::fixed_viewport_extent; }

    bool is_standard_target_id(std::uint32_t vp_id) {
        auto &gp = this->gp;
        const std::uint32_t w = vp_id & 0xffffu;
        gp[edx] = this->flags.logic(gp[edx] ^ gp[edx], 4);
        this->flags.minus(w, gp[edx] & 0xffffu, 2);
        if (this->flags.zf) return true;
        this->flags.minus(w, 2u, 2);
        if (this->flags.zf) return true;
        this->flags.minus(w, 1u, 2);
        if (this->flags.zf) return true;
        this->flags.minus(w, 0x12u, 2);
        return this->flags.zf;
    }

    bool matches_active_target_at_d67(std::uint32_t target_id) {
        this->call(0x14d67u, 0x14d6cu, logic::active_target_id_target, active_child);
        this->flags.minus(target_id, this->gp[eax], 4);
        return this->flags.zf;
    }

    void call_get_surface_desc() {
        auto &gp = this->gp;
        gp[esi] = gp[esp] + 0x2cu;
        gp[ebx] = this->flags.logic(gp[ebx] ^ gp[ebx], 4);
        this->push(0x14d76u, 0x14d7bu);
        this->enter(logic::get_surface_desc_target, [&](State &st) {
            dispatch_child(st, logic::get_surface_desc_target, 0x14d76u, false);
        });
    }

    bool call_active_target_at_d9a(std::uint32_t target_id) {
        this->call(0x14d9au, 0x14d9fu, logic::active_target_id_target, active_child);
        this->flags.minus(target_id, this->gp[eax], 4);
        return this->flags.zf;
    }

    bool byte_nonzero(std::uint32_t b) {
        this->flags.logic((b & 0xffu) & (b & 0xffu), 1);
        return !this->flags.zf;
    }

    bool min_exceeds_cur(std::uint32_t min_bits, std::uint32_t cur_bits) {
        this->s.xmm[1] = scalar(min_bits);
        this->s.xmm[0] = scalar(cur_bits);
        this->flags.scalar_compare(this->s.xmm[1], this->s.xmm[0], false);
        return !this->flags.cf && !this->flags.zf;
    }

    bool cur_le_one(std::uint32_t cur_bits, std::uint32_t one_bits) {
        this->s.xmm[1] = scalar(one_bits);
        this->flags.scalar_compare(scalar(cur_bits), this->s.xmm[1], false);
        return this->flags.cf || this->flags.zf;
    }

    std::uint32_t widen_esi(std::uint32_t raw) {
        this->gp[esi] = widen16(raw);
        return this->gp[esi];
    }

    std::uint32_t widen_edi(std::uint32_t raw) {
        this->gp[edi] = widen16(raw);
        return this->gp[edi];
    }

    std::uint32_t scale_int_via_ftol(std::uint32_t int_val, std::uint32_t scale_bits,
                                     std::uint32_t call_pc, std::uint32_t ret_pc) {
        this->s.fp.push(static_cast<long double>(physics_step_detail::si(int_val)));
        this->s.fp.status &= ~0x200u;
        this->s.fp.st(0) = physics_step_detail::mul(
            this->s.fp.st(0), physics_step_detail::ext(physics_step_detail::f(scale_bits)));
        this->push(call_pc, ret_pc);
        this->enter(logic::ftol2_target, [&](State &st) {
            dispatch_child(st, logic::ftol2_target, call_pc, false);
        });
        return this->gp[eax];
    }

    std::uint32_t sub_right_left(std::uint32_t right_raw, std::uint32_t left_i) {
        this->gp[eax] = this->flags.minus(widen16(right_raw), left_i, 4);
        return this->gp[eax];
    }

    std::uint32_t sub_bottom_top(std::uint32_t bottom_raw, std::uint32_t top_i) {
        this->gp[ecx] = this->flags.minus(widen16(bottom_raw), top_i, 4);
        return this->gp[ecx];
    }

    void prepare_minz() {
        this->s.xmm[0] = _mm_xor_ps(this->s.xmm[0], this->s.xmm[0]);
        this->gp[edx] = this->gp[esp] + 0x14u;
    }

    void push_viewport_ptr() { this->push(0x14e97u, this->gp[edx]); }

    void call_set_viewport_and_finish() {
        auto &gp = this->gp;
        this->push(0x14e9eu, 0x14ea3u);
        this->enter(logic::set_viewport_target, [&](State &st) {
            dispatch_child(st, logic::set_viewport_target, 0x14e9eu, false);
        });
        gp[edi] = this->pop(0x14ea3u);
        gp[esi] = this->pop(0x14ea4u);
        gp[ebp] = this->pop(0x14ea5u);
        gp[ebx] = this->pop(0x14ea6u);
        gp[esp] = this->flags.plus(gp[esp], logic::stack_frame_bytes, 4);
        this->ret(0x14eaau, logic::stack_cleanup_bytes);
        this->publish(0x14eaau);
    }

    void loaded(Access a, std::uint32_t, std::uint32_t v) {
        auto &gp = this->gp;
        using enum Access;
        switch (a) {
        case target_id_arg_read:
            gp[ebp] = widen16(v);
            break;
        case jump_index_read:
            gp[eax] = v & 0xffu;
            break;
        case case_surface_read:
            gp[edi] = v;
            break;
        case case_depth_read:
            gp[esi] = v;
            break;
        case shadow_src_field10_read:
        case desc_w_read:
            gp[ecx] = v;
            break;
        case shadow_src_field04_read:
        case desc_h_read:
            gp[edx] = v;
            break;
        case slice_idx_arg_read:
            gp[edx] = widen16(v);
            break;
        case local_clear_arg_read:
            gp[eax] = v;
            break;
        case target_id_vp_read:
            gp[eax] = (gp[eax] & 0xffff0000u) | (v & 0xffffu);
            break;
        case fullscreen_flag_read:
        case scaled_bypass_read:
            set_low_byte(gp[eax], v);
            break;
        case scale_min_read:
        case unit_one_clamp_read:
            this->s.xmm[1] = scalar(v);
            break;
        case scale_cur_read:
        case unit_one_default_read:
        case unit_one_maxz_read:
            this->s.xmm[0] = scalar(v);
            break;
        case rect_left_read:
            gp[esi] = widen16(v);
            break;
        case rect_top_read:
            gp[edi] = widen16(v);
            break;
        case rect_right_read:
            gp[eax] = widen16(v);
            break;
        case rect_bottom_read:
            gp[ecx] = widen16(v);
            break;
        default:
            break;
        }
    }

    void stored(Access, std::uint32_t, std::uint32_t) {}

    void run() {
        Memory<Adapter> memory{*this};
        const auto outcome = logic::render_target_select::run(memory, *this);
        if (!did_required_zero) {
            this->reached(unsigned(outcome));
        }
    }
};

template<class State, class Reference, class CanonFn, class FirstChild, class AtChild,
         class BindChild, class ActiveChild, class Dispatch>
bool bridge(State &s, Reference reference, CanonFn canon_fn, FirstChild first_child, AtChild at_child,
            BindChild bind_child, ActiveChild active_child, Dispatch dispatch_child) {
    return run_owner(s, 0x14ba0u, 0x14eaau, reference_mode(), verify_mode(), coverage(), summary(), reference,
        [&](State &v, std::uint32_t *c, Trace<State> *t) {
            return Adapter<State, CanonFn, FirstChild, AtChild, BindChild, ActiveChild, Dispatch>(
                v, c, t, canon_fn, first_child, at_child, bind_child, active_child, dispatch_child);
        });
}
} // namespace halo2::native_render_target_select_detail
