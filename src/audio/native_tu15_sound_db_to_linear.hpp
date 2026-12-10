#pragma once
// Boundary adapter for sound dB-to-linear converter, 220000
// (native_tu15_sound_db_to_linear_systems.hpp).
// ABI: stdcall (float db) -> x87 ST(0) = 10^(clamped_db/20) (RET 4).
// HALO2_REFERENCE_SOUND_DB_TO_LINEAR=1 restores the translated body.
// HALO2_VERIFY_SOUND_DB_TO_LINEAR=1 records the native run and replays
// the unmodified translated body against it.
#include "audio/native_tu15_sound_db_to_linear_systems.hpp"
#include "audio/native_tu15_sound_x87_primitives.hpp"
#include "gameplay/native_tu15_small_queries_common.hpp"
#include <bit>
#include <utility>
#include <xmmintrin.h>

namespace halo2::native_sound_db_to_linear_detail {
using native_object_tick_detail::Trace;
using namespace native_object_tick_detail::boundary;
using native_small_queries_detail::flag;
using native_small_queries_detail::VerifySummary;
using native_small_queries_detail::run_owner;
namespace logic = halo2::native_sound_db_to_linear;
namespace x87 = halo2::native_sound_x87_detail;
using Access = logic::sound_db_to_linear::Access;
using Outcome = logic::sound_db_to_linear::Outcome;

inline bool reference_mode() { static const bool v = flag("HALO2_REFERENCE_SOUND_DB_TO_LINEAR"); return v; }
inline bool verify_mode() { static const bool v = flag("HALO2_VERIFY_SOUND_DB_TO_LINEAR"); return v; }
enum Branch : unsigned {
    clamped_min_db,
    clamped_zero_db,
    in_range_db,
    branch_count,
};
static_assert(unsigned(Outcome::in_range_db) == Branch::in_range_db);
inline std::atomic<std::uint64_t> &coverage() { static std::atomic<std::uint64_t> v{0}; return v; }
inline VerifySummary &summary() { static VerifySummary v{"Sound dB to linear"}; return v; }

inline __m128 scalar(std::uint32_t bits) { return _mm_set_ss(std::bit_cast<float>(bits)); }

inline constexpr std::uint32_t sites[]{
    0x220000u, 0x220004u, 0x22000cu, 0x220010u, 0x220022u,
    0x22002du, 0x220031u, 0x220035u, 0x22003bu,
};
static_assert(sizeof(sites) / sizeof(sites[0]) == unsigned(Access::ln10_read) + 1u);

template<class State> struct Adapter : Port<State> {
    Adapter(State &s, std::uint32_t *c, Trace<State> *t) : Port<State>(s, c, t, {}) {}

    std::uint32_t instruction(Access a, std::uint32_t) const { return sites[unsigned(a)]; }
    std::uint32_t esp_off(std::uint32_t off) const { return this->gp[esp] + off; }

    bool is_below_min_db() {
        this->flags.scalar_compare(this->s.xmm[1], this->s.xmm[0], false);
        return !this->flags.cf && !this->flags.zf;
    }

    std::uint32_t set_min_db_eax() {
        this->gp[eax] = logic::min_db_bits;
        return logic::min_db_bits;
    }

    bool is_above_zero_db(std::uint32_t zero_bits) {
        this->flags.scalar_compare(this->s.xmm[0], scalar(zero_bits), false);
        return !this->flags.cf && !this->flags.zf;
    }

    std::uint32_t zero_eax() {
        this->gp[eax] = this->flags.logic(this->gp[eax] ^ this->gp[eax], 4);
        return this->gp[eax];
    }

    void x87_push_float(std::uint32_t b) {
        this->s.fp.push(physics_step_detail::ext(physics_step_detail::f(b)));
        this->s.fp.status &= ~0x200u;
    }

    void x87_mul_float(std::uint32_t b) {
        this->s.fp.st(0) = physics_step_detail::mul(
            this->s.fp.st(0), physics_step_detail::ext(physics_step_detail::f(b)));
    }

    void x87_mul_exp_and_finish(std::uint32_t ln10_bits) {
        auto &fp = this->s.fp;
        fp.st(0) = physics_step_detail::mul(fp.st(0), physics_step_detail::ext(physics_step_detail::f(ln10_bits)));
        fp.push(x87::fldl2e());
        fp.status &= ~0x200u;
        fp.st(1) = physics_step_detail::mul(fp.st(1), fp.st(0));
        fp.pop();
        fp.push(fp.st(0));
        fp.status &= ~0x200u;
        {
            std::uint16_t status;
            fp.st(0) = x87::frndint(fp.st(0), status);
            fp.status = (fp.status & ~0x200u) | (status & 0x200u);
        }
        std::swap(fp.st(0), fp.st(1));
        fp.status &= ~0x200u;
        fp.st(0) = physics_step_detail::sub(fp.st(0), fp.st(1));
        {
            std::uint16_t status;
            fp.st(0) = x87::f2xm1(fp.st(0), status);
            fp.status = (fp.status & ~0x200u) | (status & 0x200u);
        }
        fp.push(1.L);
        fp.status &= ~0x200u;
        fp.st(1) = physics_step_detail::add(fp.st(1), fp.st(0));
        fp.pop();
        {
            std::uint16_t status;
            fp.st(0) = x87::fscale(fp.st(0), fp.st(1), status);
            fp.status = (fp.status & ~0x200u) | (status & 0x200u);
        }
        fp.st(1) = fp.st(0);
        fp.status &= ~0x200u;
        fp.pop();
        this->ret(0x220057u, logic::stack_cleanup_bytes);
        this->publish(0x220057u);
    }

    void loaded(Access a, std::uint32_t, std::uint32_t v) {
        using enum Access;
        if (a == arg_db_read) this->gp[eax] = v;
        else if (a == min_db_read) this->s.xmm[1] = scalar(v);
        else if (a == arg_db_xmm_read) this->s.xmm[0] = scalar(v);
    }

    void stored(Access, std::uint32_t, std::uint32_t) {}

    void run() {
        Memory<Adapter> memory{*this};
        const auto outcome = logic::sound_db_to_linear::run(memory, *this);
        this->reached(unsigned(outcome));
    }
};

template<class State, class Reference>
bool bridge(State &s, Reference reference) {
    return run_owner(s, 0x220000u, 0x220057u, reference_mode(), verify_mode(), coverage(), summary(), reference,
        [](State &v, std::uint32_t *c, Trace<State> *t) { return Adapter<State>(v, c, t); });
}
} // namespace halo2::native_sound_db_to_linear_detail
