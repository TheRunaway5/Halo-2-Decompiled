#pragma once
// Boundary adapter for sound linear-to-dB converter, 220200
// (native_tu15_sound_linear_to_db_systems.hpp).
// ABI: XMM0 = linear amplitude -> EAX = dB float bits (RET 0).
// HALO2_REFERENCE_SOUND_LINEAR_TO_DB=1 restores the translated body.
// HALO2_VERIFY_SOUND_LINEAR_TO_DB=1 records the native run and replays
// the unmodified translated body against it.
#include "audio/native_tu15_sound_linear_to_db_systems.hpp"
#include "audio/native_tu15_sound_x87_primitives.hpp"
#include "gameplay/native_tu15_small_queries_common.hpp"
#include <bit>
#include <utility>
#include <xmmintrin.h>

namespace halo2::native_sound_linear_to_db_detail {
using native_object_tick_detail::Trace;
using namespace native_object_tick_detail::boundary;
using native_small_queries_detail::flag;
using native_small_queries_detail::VerifySummary;
using native_small_queries_detail::run_owner;
namespace logic = halo2::native_sound_linear_to_db;
namespace x87 = halo2::native_sound_x87_detail;
using Access = logic::sound_linear_to_db::Access;
using Outcome = logic::sound_linear_to_db::Outcome;

inline bool reference_mode() { static const bool v = flag("HALO2_REFERENCE_SOUND_LINEAR_TO_DB"); return v; }
inline bool verify_mode() { static const bool v = flag("HALO2_VERIFY_SOUND_LINEAR_TO_DB"); return v; }
enum Branch : unsigned {
    nonpositive_silence,
    below_floor_silence,
    in_range_db,
    clamped_unity_zero_db,
    branch_count,
};
static_assert(unsigned(Outcome::clamped_unity_zero_db) == Branch::clamped_unity_zero_db);
inline std::atomic<std::uint64_t> &coverage() { static std::atomic<std::uint64_t> v{0}; return v; }
inline VerifySummary &summary() { static VerifySummary v{"Sound linear to dB"}; return v; }

inline __m128 scalar(std::uint32_t bits) { return _mm_set_ss(std::bit_cast<float>(bits)); }
inline std::uint32_t bits(__m128 v) { return std::bit_cast<std::uint32_t>(_mm_cvtss_f32(v)); }

inline constexpr std::uint32_t sites[]{
    0x220209u, 0x220210u, 0x22021bu, 0x220222u, 0x22022au, 0x220234u,
    0x22023du, 0x220243u, 0x220246u, 0x220252u, 0x220267u, 0x22027eu,
};
static_assert(sizeof(sites) / sizeof(sites[0]) == unsigned(Access::local_ret_read) + 1u);

template<class State> struct Adapter : Port<State> {
    Adapter(State &s, std::uint32_t *c, Trace<State> *t) : Port<State>(s, c, t, {}) {}

    std::uint32_t instruction(Access a, std::uint32_t) const { return sites[unsigned(a)]; }
    std::uint32_t esp_off(std::uint32_t off) const { return this->gp[esp] + off; }
    std::uint32_t xmm0_bits() const { return bits(this->s.xmm[0]); }
    std::uint32_t xmm1_bits() const { return bits(this->s.xmm[1]); }
    std::uint32_t xmm2_bits() const { return bits(this->s.xmm[2]); }

    void push_ecx_and_zero_xmm1() {
        this->push(0x220200u, this->gp[ecx]);
        this->s.xmm[1] = _mm_xor_ps(this->s.xmm[1], this->s.xmm[1]);
    }

    bool is_amp_negative() {
        this->flags.scalar_compare(this->s.xmm[1], this->s.xmm[0], false);
        return !this->flags.cf && !this->flags.zf;
    }

    bool is_amp_above_one() {
        this->flags.scalar_compare(this->s.xmm[0], this->s.xmm[2], false);
        return !this->flags.cf && !this->flags.zf;
    }

    bool cmp_amp_positive() {
        this->flags.scalar_compare(this->s.xmm[0], this->s.xmm[1], false);
        return !this->flags.cf && !this->flags.zf;
    }

    void set_xmm0_min_db() { this->s.xmm[0] = this->s.xmm[2]; }

    void x87_push_amp_log10(std::uint32_t amp_bits) {
        auto &fp = this->s.fp;
        fp.push(physics_step_detail::ext(physics_step_detail::f(amp_bits)));
        fp.status &= ~0x200u;
        fp.push(x87::fldlg2());
        fp.status &= ~0x200u;
        std::swap(fp.st(0), fp.st(1));
        fp.status &= ~0x200u;
        std::uint16_t status;
        fp.st(1) = x87::fyl2x(fp.st(1), fp.st(0), status);
        fp.pop();
        fp.status = (fp.status & ~0x200u) | (status & 0x200u);
    }

    std::uint32_t x87_mul_twenty_and_spill(std::uint32_t twenty_bits) {
        auto &fp = this->s.fp;
        fp.st(0) = physics_step_detail::mul(fp.st(0), physics_step_detail::ext(physics_step_detail::f(twenty_bits)));
        return x87::single_spill(fp.st(0), fp.status);
    }

    bool x87_is_below_min_db(std::uint32_t min_db_val) {
        auto &fp = this->s.fp;
        fp.push(physics_step_detail::ext(physics_step_detail::f(min_db_val)));
        fp.status &= ~0x200u;
        this->s.flags = this->flags;
        this->s.compare_and_pop(fp.st(1));
        this->flags = this->s.flags;
        fp.status &= ~0x200u;
        fp.pop();
        return !this->flags.cf && !this->flags.zf;
    }

    void clamp_xmm0_le_zero() {
        this->flags.scalar_compare(this->s.xmm[0], this->s.xmm[1], false);
        if (!this->flags.cf && !this->flags.zf) {
            this->s.xmm[0] = this->s.xmm[1];
        }
    }

    bool cmp_min_db_above_xmm0() {
        this->flags.scalar_compare(this->s.xmm[2], this->s.xmm[0], false);
        return !this->flags.cf && !this->flags.zf;
    }

    bool cmp_xmm0_above_zero() {
        this->flags.scalar_compare(this->s.xmm[0], this->s.xmm[1], false);
        return !this->flags.cf && !this->flags.zf;
    }

    void finish_min_db_const() {
        this->gp[eax] = logic::min_db_bits;
        this->gp[ecx] = this->pop(0x220273u);
        this->ret(0x220274u, 0u);
        this->publish(0x220274u);
    }

    void finish_zero_const() {
        this->gp[eax] = this->flags.logic(this->gp[eax] ^ this->gp[eax], 4);
        this->gp[ecx] = this->pop(0x22027cu);
        this->ret(0x22027du, 0u);
        this->publish(0x22027du);
    }

    void finish_loaded() {
        this->gp[ecx] = this->pop(0x220281u);
        this->ret(0x220282u, 0u);
        this->publish(0x220282u);
    }

    void loaded(Access a, std::uint32_t, std::uint32_t v) {
        using enum Access;
        if (a == unit_one_read) this->s.xmm[2] = scalar(v);
        else if (a == min_db_read) this->s.xmm[2] = scalar(v);
        else if (a == local_db_reload) this->s.xmm[0] = scalar(v);
        else if (a == local_ret_read) this->gp[eax] = v;
    }

    void stored(Access, std::uint32_t, std::uint32_t) {}

    void run() {
        Memory<Adapter> memory{*this};
        const auto outcome = logic::sound_linear_to_db::run(memory, *this);
        this->reached(unsigned(outcome));
    }
};

template<class State, class Reference>
bool bridge(State &s, Reference reference) {
    return run_owner(s, 0x220200u, 0x220282u, reference_mode(), verify_mode(), coverage(), summary(), reference,
        [](State &v, std::uint32_t *c, Trace<State> *t) { return Adapter<State>(v, c, t); });
}
} // namespace halo2::native_sound_linear_to_db_detail
