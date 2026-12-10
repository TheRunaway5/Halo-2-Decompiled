#pragma once
// Boundary adapter for sound listener cluster audibility check, 2287B0
// (native_tu15_sound_listener_audible_check_systems.hpp).
// ABI: ECX = listener_index, EDX = SoundSource*, [ESP+4] = float scale -> AL (RET 4).
// Calls direct run_253070.
// HALO2_REFERENCE_SOUND_LISTENER_AUDIBLE_CHECK=1 restores the translated body.
// HALO2_VERIFY_SOUND_LISTENER_AUDIBLE_CHECK=1 records the native run and replays
// the unmodified translated body against it.
#include "audio/native_tu15_sound_listener_audible_check_systems.hpp"
#include "gameplay/native_tu15_small_queries_common.hpp"
#include "physics/runtime/native_tu15_matrix_leaves.hpp"
#include <bit>
#include <xmmintrin.h>

namespace halo2::native_sound_listener_audible_check_detail {
using native_object_tick_detail::Trace;
using namespace native_object_tick_detail::boundary;
using native_small_queries_detail::flag;
using native_small_queries_detail::VerifySummary;
using native_small_queries_detail::run_owner;
using native_tu15_leaves::ordered_mul_ss;
namespace logic = halo2::native_sound_listener_audible_check;
using Access = logic::sound_listener_audible_check::Access;
using Outcome = logic::sound_listener_audible_check::Outcome;

inline bool reference_mode() { static const bool v = flag("HALO2_REFERENCE_SOUND_LISTENER_AUDIBLE_CHECK"); return v; }
inline bool verify_mode() { static const bool v = flag("HALO2_VERIFY_SOUND_LISTENER_AUDIBLE_CHECK"); return v; }
enum Branch : unsigned {
    invalid_listener_rejected,
    source_flag_exempt,
    source_class_exempt,
    source_cluster_invalid_rejected,
    listener_cluster_invalid_rejected,
    same_bsp_or_cluster_audible,
    acoustic_within_threshold_audible,
    acoustic_exceeded_rejected,
    branch_count,
};
static_assert(unsigned(Outcome::acoustic_exceeded_rejected) == Branch::acoustic_exceeded_rejected);
inline std::atomic<std::uint64_t> &coverage() { static std::atomic<std::uint64_t> v{0}; return v; }
inline VerifySummary &summary() { static VerifySummary v{"Sound listener audible check"}; return v; }

inline std::uint32_t widen16(std::uint32_t raw) {
    return static_cast<std::uint32_t>(static_cast<std::int32_t>(static_cast<std::int16_t>(raw & 0xffffu)));
}
inline __m128 scalar(std::uint32_t bits) { return _mm_set_ss(std::bit_cast<float>(bits)); }

inline constexpr std::uint32_t sites[]{
    0x2287bbu, 0x2287c0u, 0x2287ceu, 0x2287dbu, 0x2287e6u,
    0x2287f0u, 0x2287f2u, 0x2287fcu, 0x22880du, 0x228813u,
};
static_assert(sizeof(sites) / sizeof(sites[0]) == unsigned(Access::max_dist_read) + 1u);

template<class State, class DistChild> struct Adapter : Port<State> {
    DistChild &dist_child;
    Adapter(State &s, std::uint32_t *c, Trace<State> *t, DistChild &dc)
        : Port<State>(s, c, t, {}), dist_child(dc) {}

    std::uint32_t instruction(Access a, std::uint32_t) const { return sites[unsigned(a)]; }
    std::uint32_t scale_arg_addr() const { return this->gp[esp] + 0x0cu; }

    bool is_invalid_listener(std::uint32_t listener_idx) {
        this->flags.minus(listener_idx, logic::invalid_listener_index, 4);
        const std::uint32_t eq = this->flags.zf ? 1u : 0u;
        set_low_byte(this->gp[eax], eq);
        this->flags.logic(eq & eq, 1);
        return !this->flags.zf;
    }

    void push_ebx() { this->push(0x2287bau, this->gp[ebx]); }

    bool flag0_clear(std::uint32_t f) {
        this->flags.logic((f & 0xffu) & logic::source_exempt_flag_bit, 1);
        return this->flags.zf;
    }

    bool is_spatial_class(std::uint32_t cls) {
        const std::uint32_t nib = this->flags.logic((cls & 0xffu) & logic::source_class_nibble_mask, 1);
        set_low_byte(this->gp[ebx], nib);
        this->flags.minus(nib & 0xffu, logic::source_class_spatial, 1);
        return this->flags.zf;
    }

    std::uint32_t compute_listener_idx9(std::uint32_t idx) {
        this->gp[eax] = idx + idx * 8u;
        return this->gp[eax];
    }

    std::uint32_t compute_listener_ptr(std::uint32_t base, std::uint32_t idx9) {
        this->gp[ecx] = logic::listener_array_offset + base + idx9 * 8u;
        return this->gp[ecx];
    }

    bool is_invalid_cluster(std::uint32_t cl) {
        this->flags.minus(cl & 0xffffu, logic::invalid_cluster_index, 2);
        return this->flags.zf;
    }

    void push_esi() { this->push(0x2287e5u, this->gp[esi]); }

    bool eq32(std::uint32_t a, std::uint32_t b) {
        this->flags.minus(a, b, 4);
        return this->flags.zf;
    }

    bool eq16(std::uint32_t a, std::uint32_t b) {
        this->flags.minus(a & 0xffffu, b & 0xffffu, 2);
        return this->flags.zf;
    }

    void call_acoustic_distance(std::uint32_t lst_cl, std::uint32_t src_cl, std::uint32_t) {
        this->gp[ecx] = widen16(src_cl);
        this->gp[eax] = widen16(lst_cl);
        this->call(0x228808u, 0x22880du, logic::acoustic_distance_target, dist_child);
    }

    void scale_distance(std::uint32_t scale_bits) {
        this->s.xmm[0] = ordered_mul_ss(this->s.xmm[0], scalar(scale_bits));
    }

    bool exceeds_or_unordered(std::uint32_t) {
        this->flags.scalar_compare(this->s.xmm[1], this->s.xmm[0], false);
        return this->flags.cf || this->flags.zf;
    }

    void finish_ret_only() {
        this->ret(0x228824u, logic::stack_cleanup_bytes);
        this->publish(0x228824u);
    }

    void finish_pop_ebx() {
        this->gp[ebx] = this->pop(0x228823u);
        this->ret(0x228824u, logic::stack_cleanup_bytes);
        this->publish(0x228824u);
    }

    void finish_false_pop_esi() {
        const std::uint32_t al = this->gp[eax] & 0xffu;
        set_low_byte(this->gp[eax], this->flags.logic(al ^ al, 1));
        this->gp[esi] = this->pop(0x228822u);
        this->gp[ebx] = this->pop(0x228823u);
        this->ret(0x228824u, logic::stack_cleanup_bytes);
        this->publish(0x228824u);
    }

    void finish_true_pop_esi() {
        this->gp[esi] = this->pop(0x228827u);
        set_low_byte(this->gp[eax], this->gp[ebx] & 0xffu);
        this->gp[ebx] = this->pop(0x22882au);
        this->ret(0x22882bu, logic::stack_cleanup_bytes);
        this->publish(0x22882bu);
    }

    void finish_true_no_esi() {
        set_low_byte(this->gp[eax], this->gp[ebx] & 0xffu);
        this->gp[ebx] = this->pop(0x228830u);
        this->ret(0x228831u, logic::stack_cleanup_bytes);
        this->publish(0x228831u);
    }

    void loaded(Access a, std::uint32_t, std::uint32_t v) {
        auto &gp = this->gp;
        using enum Access;
        switch (a) {
        case source_class_read:
            set_low_byte(gp[ebx], v);
            break;
        case listeners_base_read:
        case listener_bsp_read:
            gp[ecx] = v;
            break;
        case source_cluster_read:
            gp[eax] = (gp[eax] & 0xffff0000u) | (v & 0xffffu);
            break;
        case listener_cluster_read:
            gp[esi] = (gp[esi] & 0xffff0000u) | (v & 0xffffu);
            break;
        case structure_bsp_read:
            gp[edx] = v;
            break;
        case max_dist_read:
            this->s.xmm[1] = scalar(v);
            break;
        default:
            break;
        }
    }

    void stored(Access, std::uint32_t, std::uint32_t) {}

    void run() {
        Memory<Adapter> memory{*this};
        const auto outcome = logic::sound_listener_audible_check::run(memory, *this, this->gp[ecx], this->gp[edx]);
        this->reached(unsigned(outcome));
    }
};

template<class State, class Reference, class DistChild>
bool bridge(State &s, Reference reference, DistChild dist_child) {
    return run_owner(s, 0x2287b0u, 0x228831u, reference_mode(), verify_mode(), coverage(), summary(), reference,
        [&](State &v, std::uint32_t *c, Trace<State> *t) {
            return Adapter<State, DistChild>(v, c, t, dist_child);
        });
}
} // namespace halo2::native_sound_listener_audible_check_detail
