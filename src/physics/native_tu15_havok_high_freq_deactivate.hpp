#pragma once
// Boundary adapter for Havok high-frequency rigid-body deactivator, 31E690
// (native_tu15_havok_high_freq_deactivate_systems.hpp).
// ABI: ECX = deactivator, stack [ESP+4] = out_bool_ptr, [ESP+8] = body (RET 8).
// HALO2_REFERENCE_HAVOK_HIGH_FREQ_DEACTIVATE=1 restores the translated body.
// HALO2_VERIFY_HAVOK_HIGH_FREQ_DEACTIVATE=1 records the native run and replays
// the unmodified translated body against it.
#include "gameplay/native_tu15_small_queries_common.hpp"
#include "physics/native_tu15_havok_high_freq_deactivate_systems.hpp"
#include "physics/runtime/native_tu15_packed_sse.hpp"
#include "physics/runtime/native_tu15_world_leaves.hpp"
#include "physics/runtime/physics_solver_internal.hpp"
#include <bit>
#include <xmmintrin.h>

namespace halo2::native_havok_high_freq_deactivate_detail {
using native_object_tick_detail::Trace;
using namespace native_object_tick_detail::boundary;
using native_small_queries_detail::flag;
using native_small_queries_detail::VerifySummary;
using native_small_queries_detail::run_owner;
namespace logic = halo2::native_havok_high_freq_deactivate;
using Access = logic::havok_high_freq_deactivate::Access;
using Outcome = logic::havok_high_freq_deactivate::Outcome;

inline bool reference_mode() { static const bool v = flag("HALO2_REFERENCE_HAVOK_HIGH_FREQ_DEACTIVATE"); return v; }
inline bool verify_mode() { static const bool v = flag("HALO2_VERIFY_HAVOK_HIGH_FREQ_DEACTIVATE"); return v; }
enum Branch : unsigned { should_deactivate, kept_active_pos_exceeded, kept_active_rot_exceeded, branch_count };
static_assert(unsigned(Outcome::kept_active_rot_exceeded) == Branch::kept_active_rot_exceeded);
inline std::atomic<std::uint64_t> &coverage() { static std::atomic<std::uint64_t> v{0}; return v; }
inline VerifySummary &summary() { static VerifySummary v{"Havok high freq deactivate"}; return v; }

inline constexpr std::uint32_t sites[]{
    0x31e699u, 0x31e69cu, 0x31e69fu, 0x31e6a4u, 0x31e6adu, 0x31e6cdu, 0x31e6d6u,
    0x31e6dau, 0x31e6deu, 0x31e704u, 0x31e70fu, 0x31e712u, 0x31e716u, 0x31e728u,
    0x31e72bu, 0x31e735u, 0x31e738u, 0x31e73cu, 0x31e73fu, 0x31e746u, 0x31e74au,
};
static_assert(sizeof(sites) / sizeof(sites[0]) == unsigned(Access::out_byte_active_write) + 1u);

inline std::uint32_t bits(__m128 v) { return std::bit_cast<std::uint32_t>(_mm_cvtss_f32(v)); }

inline __m128 ordered_add_ss(__m128 lhs, __m128 rhs) {
#if (defined(__i386__) || defined(__x86_64__)) && !defined(_MSC_VER)
    asm("addss %1, %0" : "+x"(lhs) : "x"(rhs));
    return lhs;
#else
    return _mm_add_ss(lhs, rhs);
#endif
}

inline __m128 ordered_add_ps(__m128 lhs, __m128 rhs) {
#if (defined(__i386__) || defined(__x86_64__)) && !defined(_MSC_VER)
    asm("addps %1, %0" : "+x"(lhs) : "x"(rhs));
    return lhs;
#else
    return _mm_add_ps(lhs, rhs);
#endif
}

template<class State> struct Adapter : Port<State> {
    Adapter(State &s, std::uint32_t *c, Trace<State> *t) : Port<State>(s, c, t, {}) {}

    std::uint32_t instruction(Access a, std::uint32_t) const { return sites[unsigned(a)]; }

    void enter_frame() {
        auto &gp = this->gp;
        this->push(0x31e690u, gp[ebp]);
        gp[ebp] = gp[esp];
        gp[esp] = this->flags.logic(gp[esp] & logic::stack_align_mask, 4);
        gp[esp] = this->flags.minus(gp[esp], logic::stack_frame_bytes, 4);
    }

    std::uint32_t body_arg_addr() const { return this->gp[ebp] + 0xcu; }
    std::uint32_t out_ptr_arg_addr() const { return this->gp[ebp] + 8u; }
    std::uint32_t rot_spill_addr() const { return this->gp[esp] + 0xcu; }

    void x87_push_pos_threshold(std::uint32_t fbits) {
        this->at(0x31e69cu);
        this->s.fp.push(static_cast<long double>(std::bit_cast<float>(fbits)));
    }

    void x87_dup_pos_threshold() {
        this->at(0x31e6a2u);
        this->s.fp.push(this->s.fp.st(0));
    }

    void x87_square_pos_threshold() {
        this->at(0x31e6abu);
        this->s.fp.st(0) = physics_solver_detail::mul(this->s.fp.st(0), this->s.fp.st(1));
    }

    std::uint32_t compute_pos_dist_sq(__m128 saved_pos, __m128 cur_pos) {
        auto &x = this->s.xmm;
        x[0] = _mm_sub_ps(saved_pos, cur_pos);
        x[0] = _mm_mul_ps(x[0], x[0]);
        x[1] = x[0];
        x[1] = _mm_shuffle_ps(x[1], x[0], 85);
        x[1] = ordered_add_ss(x[1], x[0]);
        x[2] = x[0];
        x[2] = _mm_shuffle_ps(x[2], x[0], 170);
        x[2] = ordered_add_ss(x[2], x[1]);
        return bits(x[2]);
    }

    std::uint32_t push_esi_pos_spill() {
        this->push(0x31e6d1u, this->gp[esi]);
        this->gp[esi] = this->gp[esp] + 8u;
        return this->gp[esi];
    }

    void x87_push_pos_dist(std::uint32_t fbits) {
        this->at(0x31e6dau);
        this->s.fp.push(static_cast<long double>(std::bit_cast<float>(fbits)));
    }

    void x87_compare_pos() {
        this->at(0x31e6e2u);
        this->s.fp.comparison(this->s.fp.st(1), 2);
    }

    std::uint32_t compute_rot_dist_sq_and_pop_x87(__m128 saved_rot, __m128 cur_rot) {
        auto &x = this->s.xmm;
        x[1] = _mm_sub_ps(saved_rot, cur_rot);
        x[1] = _mm_mul_ps(x[1], x[1]);
        x[0] = x[1];
        x[0] = _mm_shuffle_ps(x[0], x[1], 78);
        this->at(0x31e6f1u);
        this->s.fp.st(0) = this->s.fp.st(0);
        this->s.fp.pop();
        x[0] = ordered_add_ps(x[0], x[1]);
        x[1] = x[0];
        this->gp[eax] = this->gp[esp] + 0xcu;
        x[1] = _mm_shuffle_ps(x[1], x[0], 177);
        x[0] = ordered_add_ps(x[0], x[1]);
        return bits(x[0]);
    }

    bool check_pos_exceeded() {
        this->at(0x31e708u);
        const std::uint32_t sw = this->s.fp.word();
        this->gp[eax] = (this->gp[eax] & 0xffff0000u) | (sw & 0xffffu);
        this->flags.logic(((this->gp[eax] >> 8u) & 0xffu) & logic::pos_fail_mask, 1);
        return this->flags.pf;
    }

    void x87_push_rot_threshold(std::uint32_t fbits) {
        this->at(0x31e70fu);
        this->s.fp.push(static_cast<long double>(std::bit_cast<float>(fbits)));
    }

    void x87_push_rot_dist(std::uint32_t fbits) {
        this->at(0x31e712u);
        this->s.fp.push(static_cast<long double>(std::bit_cast<float>(fbits)));
    }

    bool x87_scale_and_check_rot_exceeded(std::uint32_t scale_bits) {
        auto &fp = this->s.fp;
        this->at(0x31e716u);
        fp.st(0) = physics_solver_detail::mul(fp.st(0), static_cast<long double>(std::bit_cast<float>(scale_bits)));
        this->at(0x31e719u);
        fp.push(fp.st(1));
        this->at(0x31e71bu);
        fp.st(0) = physics_solver_detail::mul(fp.st(0), fp.st(2));
        this->at(0x31e71du);
        fp.comparison(fp.st(1), 2);
        this->at(0x31e71fu);
        const std::uint32_t sw = fp.word();
        this->gp[eax] = (this->gp[eax] & 0xffff0000u) | (sw & 0xffffu);
        this->at(0x31e721u);
        fp.st(0) = fp.st(0);
        fp.pop();
        this->flags.logic(((this->gp[eax] >> 8u) & 0xffu) & logic::rot_fail_mask, 1);
        return !this->flags.zf;
    }

    void finish_deactivate() {
        auto &gp = this->gp;
        gp[esi] = this->pop(0x31e72eu);
        gp[esp] = gp[ebp];
        gp[ebp] = this->pop(0x31e731u);
        this->ret(0x31e732u, logic::stack_cleanup_bytes);
        this->publish(0x31e732u);
    }

    void finish_active() {
        auto &gp = this->gp;
        gp[esi] = this->pop(0x31e74du);
        gp[esp] = gp[ebp];
        gp[ebp] = this->pop(0x31e750u);
        this->ret(0x31e751u, logic::stack_cleanup_bytes);
        this->publish(0x31e751u);
    }

    void loaded(Access a, std::uint32_t, std::uint32_t v) {
        auto &gp = this->gp;
        using enum Access;
        switch (a) {
        case body_arg_read:
        case motion_ptr_reload:
            gp[edx] = v;
            break;
        case motion_ptr_read:
        case out_ptr_deactivate_read:
        case out_ptr_active_read:
            gp[eax] = v;
            break;
        default:
            break;
        }
    }

    void loaded_vector(Access a, std::uint32_t, __m128 v) {
        using enum Access;
        switch (a) {
        case cur_pos_read:
        case saved_rot_read:
            this->s.xmm[1] = v;
            break;
        case saved_pos_read:
        case cur_pos_reload:
            this->s.xmm[0] = v;
            break;
        case cur_rot_read:
            this->s.xmm[2] = v;
            break;
        default:
            break;
        }
    }

    void stored(Access, std::uint32_t, std::uint32_t) {}

    void run() {
        Memory<Adapter> memory{*this};
        const auto outcome = logic::havok_high_freq_deactivate::run(memory, *this, this->gp[ecx]);
        this->reached(unsigned(outcome));
    }
};

template<class State, class Reference>
bool bridge(State &s, Reference reference) {
    return run_owner(s, 0x31e690u, 0x31e751u, reference_mode(), verify_mode(), coverage(), summary(), reference,
        [](State &v, std::uint32_t *c, Trace<State> *t) { return Adapter<State>(v, c, t); });
}
} // namespace halo2::native_havok_high_freq_deactivate_detail
