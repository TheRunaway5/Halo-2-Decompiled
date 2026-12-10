#pragma once
// Boundary adapter for multiplayer end-of-game countdown initializer, 13B4A0
// (native_tu15_campaign_completion_begin_mp_end_systems.hpp).
// ABI: void -> void, scalar SSE + x87 fistp, RET 0.
// HALO2_REFERENCE_CAMPAIGN_COMPLETION_BEGIN_MP_END=1 restores translated body.
// HALO2_VERIFY_CAMPAIGN_COMPLETION_BEGIN_MP_END=1 verifies against reference.
#include "campaign/native_tu15_campaign_completion_begin_mp_end_systems.hpp"
#include "gameplay/native_tu15_small_queries_common.hpp"
#include "gameplay/native_tu15_x87_helpers.hpp"
#include <bit>
#include <xmmintrin.h>

namespace halo2::native_campaign_completion_begin_mp_end_detail {
using native_object_tick_detail::Trace;
using namespace native_object_tick_detail::boundary;
using native_small_queries_detail::flag;
using native_small_queries_detail::VerifySummary;
using native_small_queries_detail::run_owner;
namespace logic = halo2::native_campaign_completion_begin_mp_end;
using Access = logic::campaign_completion_begin_mp_end::Access;
using Outcome = logic::campaign_completion_begin_mp_end::Outcome;

inline bool reference_mode() { static const bool v = flag("HALO2_REFERENCE_CAMPAIGN_COMPLETION_BEGIN_MP_END"); return v; }
inline bool verify_mode() { static const bool v = flag("HALO2_VERIFY_CAMPAIGN_COMPLETION_BEGIN_MP_END"); return v; }
enum Branch : unsigned { already_started, started_countdown, branch_count };
static_assert(unsigned(Outcome::started_countdown) + 1u == Branch::branch_count);
inline std::atomic<std::uint64_t> &coverage() { static std::atomic<std::uint64_t> v{0}; return v; }
inline VerifySummary &summary() { static VerifySummary v{"Campaign completion begin mp end"}; return v; }

inline constexpr std::uint32_t sites[]{
    0x13b4a0u, 0x13b4a5u, 0x13b4b2u, 0x13b4b8u, 0x13b4bfu, 0x13b4c7u,
    0x13b4cfu, 0x13b4d4u, 0x13b4d7u, 0x13b4dbu, 0x13b4dfu, 0x13b4e5u,
};
static_assert(sizeof(sites) / sizeof(sites[0]) == unsigned(Access::clear_flag_write) + 1u);

template<class State>
struct Adapter : Port<State> {
    Adapter(State &s, std::uint32_t *c, Trace<State> *t)
        : Port<State>(s, c, t, {}) {}

    std::uint32_t instruction(Access a, std::uint32_t) const { return sites[unsigned(a)]; }
    std::uint32_t esp() const { return this->gp[Register::esp]; }

    void loaded(Access a, std::uint32_t, std::uint32_t v) {
        switch (a) {
        case Access::game_globals_read: this->gp[eax] = v; break;
        case Access::started_flag_read: this->gp[ecx] = (this->gp[ecx] & ~0xffu) | (v & 0xffu); break;
        case Access::game_time_ptr_read: this->gp[ecx] = v; break;
        case Access::tick_rate_read:
            this->gp[edx] = std::uint32_t(std::int32_t(std::bit_cast<std::int16_t>(std::uint16_t(v))));
            break;
        case Access::stack_int_read: this->gp[ecx] = v; break;
        default: break;
        }
    }
    void stored(Access, std::uint32_t, std::uint32_t) {}

    void enter_frame() {
        this->gp[Register::esp] = this->flags.minus(this->gp[Register::esp], 8u, 4);
    }
    bool check_not_started(std::uint8_t started) {
        this->flags.logic(started & started, 1);
        return this->flags.zf;
    }
    void convert_tick_rate(std::uint16_t) {
        this->s.xmm[0] = _mm_cvtsi32_ss(this->s.xmm[0], std::bit_cast<std::int32_t>(this->gp[edx]));
    }
    std::uint32_t multiply_delay(std::uint32_t scale_bits) {
        this->s.xmm[0] = _mm_mul_ss(this->s.xmm[0], _mm_set_ss(std::bit_cast<float>(scale_bits)));
        return std::bit_cast<std::uint32_t>(_mm_cvtss_f32(this->s.xmm[0]));
    }
    std::uint32_t push_and_spill_int(std::uint32_t float_bits) {
        this->s.fp.push(static_cast<long double>(std::bit_cast<float>(float_bits)));
        this->s.fp.status &= ~0x200u;
        return native_tu15_x87::integer_spill(this->s.fp.st(0), this->s.fp.status);
    }
    void pop_x87() { this->s.fp.pop(); }
    void leave_frame() {
        this->gp[Register::esp] = this->flags.plus(this->gp[Register::esp], 8u, 4);
        this->ret(0x13b4efu, 0u);
        this->publish(0x13b4efu);
    }

    void run() {
        Memory<Adapter> memory{*this};
        const auto outcome = logic::campaign_completion_begin_mp_end::run(memory, *this);
        this->reached(unsigned(outcome));
    }
};

template<class State, class Reference>
bool bridge(State &s, Reference reference) {
    return run_owner(s, 0x13b4a0u, 0x13b4efu, reference_mode(), verify_mode(), coverage(), summary(), reference,
        [&](State &v, std::uint32_t *c, Trace<State> *t) {
            return Adapter<State>(v, c, t);
        });
}
} // namespace halo2::native_campaign_completion_begin_mp_end_detail
