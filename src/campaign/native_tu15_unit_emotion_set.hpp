#pragma once
// Boundary adapter for unit emotion target/blend setter, 1110D0
// (native_tu15_unit_emotion_set_systems.hpp).
// ABI: EAX = unit_datum, ESI(int16) = emotion_index, XMM0 = target_weight,
//      stack [ESP+4] = transition_seconds (RET 4).
// HALO2_REFERENCE_UNIT_EMOTION_SET=1 restores the translated body.
// HALO2_VERIFY_UNIT_EMOTION_SET=1 records the native run and replays
// the unmodified translated body against it.
#include "campaign/native_tu15_unit_emotion_set_systems.hpp"
#include "gameplay/native_tu15_small_queries_common.hpp"
#include "physics/runtime/native_tu15_matrix_leaves.hpp"
#include <bit>
#include <utility>
#include <xmmintrin.h>

namespace halo2::native_unit_emotion_set_detail {
using native_object_tick_detail::Trace;
using namespace native_object_tick_detail::boundary;
using native_small_queries_detail::flag;
using native_small_queries_detail::VerifySummary;
using native_small_queries_detail::run_owner;
namespace logic = halo2::native_unit_emotion_set;
using Access = logic::unit_emotion_set::Access;
using Outcome = logic::unit_emotion_set::Outcome;

inline bool reference_mode() { static const bool v = flag("HALO2_REFERENCE_UNIT_EMOTION_SET"); return v; }
inline bool verify_mode() { static const bool v = flag("HALO2_VERIFY_UNIT_EMOTION_SET"); return v; }
enum Branch : unsigned {
    inactive_channel,
    valid_timed,
    clear_timed,
    valid_immediate_unclamped,
    valid_immediate_clamped,
    clear_immediate,
    branch_count,
};
static_assert(unsigned(Outcome::clear_immediate) == Branch::clear_immediate);
inline std::atomic<std::uint64_t> &coverage() { static std::atomic<std::uint64_t> v{0}; return v; }
inline VerifySummary &summary() { static VerifySummary v{"Unit emotion set"}; return v; }

inline constexpr std::uint32_t sites[]{
    0x1110d1u, 0x1110d7u, 0x1110e2u, 0x1110e6u, 0x1110efu, 0x1110f2u, 0x1110f5u,
    0x111115u, 0x111119u, 0x111120u, 0x111124u, 0x111129u, 0x111134u, 0x11113au,
    0x111146u, 0x111152u, 0x111157u, 0x111162u, 0x111170u, 0x111183u, 0x11118du,
    0x111192u, 0x11119au, 0x1111a0u, 0x1111b6u, 0x1111bau, 0x1111bfu,
};
static_assert(sizeof(sites) / sizeof(sites[0]) == unsigned(Access::immediate_blend_progress_write) + 1u);

inline __m128 scalar(std::uint32_t bits) { return _mm_set_ss(std::bit_cast<float>(bits)); }
inline std::uint32_t bits(__m128 v) { return std::bit_cast<std::uint32_t>(_mm_cvtss_f32(v)); }

inline __m128 ordered_mul_ss(__m128 lhs, __m128 rhs) {
#if (defined(__i386__) || defined(__x86_64__)) && !defined(_MSC_VER)
    asm("mulss %1, %0" : "+x"(lhs) : "x"(rhs));
    return lhs;
#else
    return _mm_mul_ss(lhs, rhs);
#endif
}

template<class State> struct Adapter : Port<State> {
    Adapter(State &s, std::uint32_t *c, Trace<State> *t) : Port<State>(s, c, t, {}) {}

    std::uint32_t instruction(Access a, std::uint32_t) const { return sites[unsigned(a)]; }

    void push_local_slot() { this->push(0x1110d0u, this->gp[ecx]); }

    std::uint32_t object_index_triple() {
        auto &gp = this->gp;
        gp[eax] = this->flags.logic(gp[eax] & 0xffffu, 4);
        gp[eax] = gp[eax] + gp[eax] * 2u;
        return gp[eax];
    }

    std::uint32_t add_cinematic_base(std::uint32_t cin_off, std::uint32_t obj) {
        this->gp[ecx] = this->flags.plus(cin_off, obj, 4);
        return this->gp[ecx];
    }

    std::uint32_t local_handle_addr() const { return this->gp[esp]; }
    std::uint32_t transition_arg_addr() const { return this->gp[esp] + 8u; }

    bool is_inactive_handle(std::uint32_t handle) {
        auto &gp = this->gp;
        gp[eax] = this->flags.logic(gp[eax] | logic::invalid_handle_dword, 4);
        gp[edx] = this->flags.right(handle, 0x10u, 4, false);
        this->flags.minus(gp[edx] & 0xffffu, gp[eax] & 0xffffu, 2);
        return this->flags.zf;
    }

    bool check_emotion_valid() {
        auto &gp = this->gp;
        this->flags.minus(gp[esi] & 0xffffu, gp[eax] & 0xffffu, 2);
        this->s.xmm[1] = _mm_xor_ps(this->s.xmm[1], this->s.xmm[1]);
        if (this->flags.zf) return false;
        this->flags.minus(gp[esi] & 0xffffu, logic::emotion_count, 2);
        return this->flags.sf != this->flags.of;
    }

    std::uint32_t emotion_word() const { return this->gp[esi] & 0xffffu; }
    std::uint32_t target_weight_bits() const { return bits(this->s.xmm[0]); }
    std::uint32_t zero_float_bits() const { return bits(this->s.xmm[1]); }

    bool is_positive_transition(std::uint32_t trans_bits) {
        this->s.xmm[0] = scalar(trans_bits);
        this->flags.scalar_compare(this->s.xmm[0], this->s.xmm[1], false);
        return !(this->flags.cf || this->flags.zf);
    }

    void compute_transition_ticks(std::uint32_t tps) {
        this->s.xmm[2] = _mm_cvtsi32_ss(this->s.xmm[2], static_cast<std::int32_t>(tps));
        this->s.xmm[2] = ordered_mul_ss(this->s.xmm[2], this->s.xmm[0]);
    }

    std::uint32_t compute_blend_rate(std::uint32_t one_bits) {
        this->s.xmm[0] = scalar(one_bits);
        this->s.xmm[0] = _mm_div_ss(this->s.xmm[0], this->s.xmm[2]);
        return bits(this->s.xmm[0]);
    }

    void finish_timed() {
        this->gp[ecx] = this->pop(0x11115cu);
        this->ret(0x11115du, 4u);
        this->publish(0x11115du);
    }

    void begin_immediate_clear() {
        this->gp[edx] = this->flags.logic(this->gp[edx] ^ this->gp[edx], 4);
    }

    std::pair<std::uint32_t, bool> trunc_and_clamp_byte(std::uint32_t float_bits) {
        this->s.xmm[0] = scalar(float_bits);
        this->gp[eax] = static_cast<std::uint32_t>(_mm_cvttss_si32(this->s.xmm[0]));
        this->flags.minus(this->gp[eax], logic::byte_clamp_max, 4);
        bool clamped = false;
        if (!(this->flags.cf || this->flags.zf)) {
            set_low_byte(this->gp[eax], this->flags.logic((this->gp[eax] & 0xffu) | logic::byte_clamp_max, 1));
            clamped = true;
        }
        return {this->gp[eax] & 0xffu, clamped};
    }

    std::uint32_t advance_emotion_index(std::uint32_t idx) {
        this->gp[edx] = this->flags.increment(idx, 4, false);
        return this->gp[edx];
    }

    bool more_emotions(std::uint32_t idx) {
        this->flags.minus(idx, logic::emotion_count, 4);
        return this->flags.sf != this->flags.of;
    }

    std::uint32_t scale_target_weight(std::uint32_t weight_bits, std::uint32_t scale_bits) {
        this->s.xmm[0] = scalar(weight_bits);
        this->s.xmm[0] = ordered_mul_ss(this->s.xmm[0], scalar(scale_bits));
        return bits(this->s.xmm[0]);
    }

    std::uint32_t sign_extend_emotion() {
        this->gp[edx] = logic::widen16(this->gp[esi] & 0xffffu);
        return this->gp[edx];
    }

    void finish_common() {
        this->gp[ecx] = this->pop(0x1111c4u);
        this->ret(0x1111c5u, 4u);
        this->publish(0x1111c5u);
    }

    void loaded(Access a, std::uint32_t, std::uint32_t v) {
        auto &gp = this->gp;
        using enum Access;
        switch (a) {
        case objects_array_ptr:
            gp[ecx] = v;
            break;
        case objects_data_ptr:
        case local_handle_read:
        case game_time_globals_ptr:
            gp[edx] = v;
            break;
        case object_record_ptr:
        case channel_handle_read:
            gp[eax] = v;
            break;
        case cinematic_offset_read:
            gp[ecx] = logic::widen16(v);
            break;
        case ticks_per_second_read:
            gp[eax] = logic::widen16(v);
            break;
        case transition_seconds_read:
        case unit_one_read:
        case loop_scratch_read:
        case immediate_weight_read:
        case scaled_scratch_read:
            this->s.xmm[0] = scalar(v);
            break;
        default:
            break;
        }
    }

    void stored(Access, std::uint32_t, std::uint32_t) {}

    void run() {
        Memory<Adapter> memory{*this};
        const auto outcome = logic::unit_emotion_set::run(memory, *this);
        this->reached(unsigned(outcome));
    }
};

template<class State, class Reference>
bool bridge(State &s, Reference reference) {
    return run_owner(s, 0x1110d0u, 0x1111c5u, reference_mode(), verify_mode(), coverage(), summary(), reference,
        [](State &v, std::uint32_t *c, Trace<State> *t) { return Adapter<State>(v, c, t); });
}
} // namespace halo2::native_unit_emotion_set_detail
