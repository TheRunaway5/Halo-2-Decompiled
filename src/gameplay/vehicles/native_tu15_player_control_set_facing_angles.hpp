#pragma once
// Boundary adapter for player control facing angles setter, 18A2A0
// (native_tu15_player_control_set_facing_angles_systems.hpp).
// ABI: EAX = dir_vec3_ptr, ECX = player_control_index -> RET 0.
// HALO2_REFERENCE_PLAYER_CONTROL_SET_FACING_ANGLES=1 restores the translated body.
// HALO2_VERIFY_PLAYER_CONTROL_SET_FACING_ANGLES=1 records the native run and replays
// the unmodified translated body against it.
#include "gameplay/vehicles/native_tu15_player_control_set_facing_angles_systems.hpp"
#include "gameplay/native_tu15_small_queries_common.hpp"
#include "audio/native_tu15_sound_x87_primitives.hpp"
#include <bit>
#include <cmath>
#include <cstddef>
#include <cstdint>
#include <stdexcept>
#include <utility>
#include <xmmintrin.h>

namespace halo2::native_player_control_set_facing_angles_detail {
using native_object_tick_detail::Trace;
using namespace native_object_tick_detail::boundary;
using native_small_queries_detail::flag;
using native_small_queries_detail::VerifySummary;
using native_small_queries_detail::run_owner;
namespace logic = halo2::native_player_control_set_facing_angles;
namespace x87 = halo2::native_sound_x87_detail;
using Access = logic::player_control_set_facing_angles::Access;
using Outcome = logic::player_control_set_facing_angles::Outcome;

inline bool reference_mode() { static const bool v = flag("HALO2_REFERENCE_PLAYER_CONTROL_SET_FACING_ANGLES"); return v; }
inline bool verify_mode() { static const bool v = flag("HALO2_VERIFY_PLAYER_CONTROL_SET_FACING_ANGLES"); return v; }
enum Branch : unsigned { yaw_nonnegative, yaw_wrapped, branch_count };
static_assert(unsigned(Outcome::yaw_wrapped) + 1u == Branch::branch_count);
inline std::atomic<std::uint64_t> &coverage() { static std::atomic<std::uint64_t> v{0}; return v; }
inline VerifySummary &summary() { static VerifySummary v{"Player control set facing angles"}; return v; }

inline long double x87_fpatan(long double y, long double x) {
#if (defined(__i386__) || defined(__x86_64__)) && !defined(_MSC_VER)
    long double result;
    asm volatile("fpatan" : "=t"(result) : "0"(x), "u"(y) : "st(1)");
    return result;
#else
    throw std::runtime_error("Required TU1.5 FPATAN backend unavailable");
#endif
}

inline constexpr std::uint32_t sites[]{
    0x18a2a0u, // dir_y_yaw_read
    0x18a2a3u, // control_globals_read
    0x18a2afu, // dir_x_yaw_read
    0x18a2bau, // facing_yaw_write
    0x18a2bdu, // dir_y_pitch_read
    0x18a2c0u, // dir_x_pitch_read
    0x18a2c2u, // dir_z_pitch_read
    0x18a2ddu, // facing_pitch_write
    0x18a2e0u, // facing_yaw_check_read
    0x18a2e6u, // facing_yaw_wrap_read
    0x18a2ebu, // two_pi_read
    0x18a2f3u, // facing_yaw_wrap_write
};

template<class State> struct Adapter : Port<State> {
    Adapter(State &s, std::uint32_t *c, Trace<State> *t) : Port<State>(s, c, t, {}) {}

    std::uint32_t instruction(Access a, std::uint32_t) const { return sites[unsigned(a)]; }
    std::uint32_t dir_ptr() const { return this->gp[eax]; }
    static float as_f(std::uint32_t bits) { return std::bit_cast<float>(bits); }
    static std::uint32_t as_u(float v) { return std::bit_cast<std::uint32_t>(v); }

    void push_f32(std::uint32_t bits) {
        this->s.fp.push(static_cast<long double>(as_f(bits)));
        this->s.fp.status &= ~0x200u;
    }

    std::uint32_t mul_player_stride() {
        this->gp[ecx] = this->flags.product(this->gp[ecx], logic::player_control_stride);
        return this->gp[ecx];
    }

    std::uint32_t compute_yaw_and_entry(std::uint32_t x_bits, std::uint32_t globals, std::uint32_t slot_off) {
        push_f32(x_bits);
        this->s.fp.st(1) = x87_fpatan(this->s.fp.st(1), this->s.fp.st(0));
        this->s.fp.pop();
        this->gp[ecx] = logic::player_control_array_offset + slot_off + globals;
        this->s.xmm[0] = _mm_xor_ps(this->s.xmm[0], this->s.xmm[0]);
        return this->gp[ecx];
    }

    std::uint32_t spill_yaw() {
        const std::uint32_t out = x87::single_spill(this->s.fp.st(0), this->s.fp.status);
        this->s.fp.pop();
        return out;
    }

    std::uint32_t compute_and_spill_pitch(std::uint32_t z_bits) {
        auto &fp = this->s.fp;
        push_f32(z_bits);
        fp.push(fp.st(2)); fp.status &= ~0x200u;
        fp.st(3) = fp.st(3) * fp.st(0); fp.pop();
        fp.push(fp.st(1)); fp.status &= ~0x200u;
        fp.st(0) = fp.st(0) * fp.st(2);
        fp.st(3) = fp.st(3) + fp.st(0); fp.pop();
        std::swap(fp.st(0), fp.st(2)); fp.status &= ~0x200u;
        fp.st(0) = std::sqrt(fp.st(0));
        std::swap(fp.st(0), fp.st(2)); fp.status &= ~0x200u;
        std::swap(fp.st(0), fp.st(1)); fp.status &= ~0x200u;
        std::swap(fp.st(0), fp.st(2)); fp.status &= ~0x200u;
        fp.st(1) = x87_fpatan(fp.st(1), fp.st(0)); fp.pop();
        fp.st(1) = fp.st(0); fp.status &= ~0x200u; fp.pop();
        const std::uint32_t out = x87::single_spill(fp.st(0), fp.status);
        fp.pop();
        return out;
    }

    bool is_yaw_negative(std::uint32_t yaw_bits) {
        this->flags.scalar_compare(this->s.xmm[0], _mm_set_ss(as_f(yaw_bits)), false);
        return !this->flags.cf && !this->flags.zf;
    }

    std::uint32_t add_two_pi(std::uint32_t yaw_bits, std::uint32_t two_pi_bits) {
        this->s.xmm[0] = _mm_set_ss(as_f(yaw_bits));
        this->s.xmm[0] = _mm_add_ss(this->s.xmm[0], _mm_set_ss(as_f(two_pi_bits)));
        return as_u(_mm_cvtss_f32(this->s.xmm[0]));
    }

    void finish() {
        this->ret(0x18a2f8u, 0u);
        this->publish(0x18a2f8u);
    }

    void loaded(Access a, std::uint32_t, std::uint32_t value) {
        if (a == Access::control_globals_read) this->gp[edx] = value;
    }

    void stored(Access, std::uint32_t, std::uint32_t) {}

    void run() {
        Memory<Adapter> memory{*this};
        const auto outcome = logic::player_control_set_facing_angles::run(memory, *this);
        this->reached(unsigned(outcome));
    }
};

template<class State, class Reference>
bool bridge(State &s, Reference reference) {
    return run_owner(s, 0x18a2a0u, 0x18a2f8u, reference_mode(), verify_mode(), coverage(), summary(), reference,
        [&](State &v, std::uint32_t *c, Trace<State> *t) { return Adapter<State>(v, c, t); });
}
} // namespace halo2::native_player_control_set_facing_angles_detail
