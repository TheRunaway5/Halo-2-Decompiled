#pragma once
// Boundary adapter for director camera slot reset, 158240
// (native_tu15_director_camera_slot_reset_systems.hpp).
// ABI: void (EAX = slot_index) -> RET 0.
// HALO2_REFERENCE_DIRECTOR_CAMERA_SLOT_RESET=1 restores the translated body.
// HALO2_VERIFY_DIRECTOR_CAMERA_SLOT_RESET=1 records the native run and replays
// the unmodified translated body against it.
#include "platform/native_tu15_director_camera_slot_reset_systems.hpp"
#include "gameplay/native_tu15_small_queries_common.hpp"
#include <bit>
#include <cstddef>
#include <cstdint>
#include <xmmintrin.h>

namespace halo2::native_director_camera_slot_reset_detail {
using native_object_tick_detail::Trace;
using namespace native_object_tick_detail::boundary;
using native_small_queries_detail::flag;
using native_small_queries_detail::VerifySummary;
using native_small_queries_detail::run_owner;
namespace logic = halo2::native_director_camera_slot_reset;
using Access = logic::director_camera_slot_reset::Access;
using Outcome = logic::director_camera_slot_reset::Outcome;

inline bool reference_mode() { static const bool v = flag("HALO2_REFERENCE_DIRECTOR_CAMERA_SLOT_RESET"); return v; }
inline bool verify_mode() { static const bool v = flag("HALO2_VERIFY_DIRECTOR_CAMERA_SLOT_RESET"); return v; }
enum Branch : unsigned { gate_nonzero, reset_slot, branch_count };
static_assert(unsigned(Outcome::reset_slot) + 1u == Branch::branch_count);
inline std::atomic<std::uint64_t> &coverage() { static std::atomic<std::uint64_t> v{0}; return v; }
inline VerifySummary &summary() { static VerifySummary v{"Director camera slot reset"}; return v; }

inline constexpr std::uint32_t sites[]{
    0x158240u, // director_mode_gate_read
    0x158255u, // slot_state_flags_write
    0x15825cu, // slot_timer_a_write
    0x158264u, // slot_timer_b_write
    0x15826cu, // default_fov_read
    0x158274u, // slot_update_callback_write
    0x15827eu, // slot_fov_write
    0x158286u, // slot_active_flag_write
};

template<class State> struct Adapter : Port<State> {
    Adapter(State &s, std::uint32_t *c, Trace<State> *t) : Port<State>(s, c, t, {}) {}

    std::uint32_t instruction(Access a, std::uint32_t) const { return sites[unsigned(a)]; }

    bool clear_zero_and_check_gate(std::uint32_t gate) {
        this->gp[ecx] = this->flags.logic(this->gp[ecx] ^ this->gp[ecx], 4);
        this->flags.minus(gate, this->gp[ecx], 4);
        return this->flags.zf;
    }

    std::uint32_t zero_xmm0_and_scale_slot_offset() {
        this->s.xmm[0] = _mm_xor_ps(this->s.xmm[0], this->s.xmm[0]);
        this->gp[eax] = this->gp[eax] + this->gp[eax] * 4u;
        this->gp[eax] = this->flags.shift(this->gp[eax], 6u, 4);
        return this->gp[eax];
    }

    std::uint32_t xmm0_scalar_bits() const {
        return std::bit_cast<std::uint32_t>(_mm_cvtss_f32(this->s.xmm[0]));
    }

    void finish() {
        this->ret(0x15828cu, 0u);
        this->publish(0x15828cu);
    }

    void loaded(Access a, std::uint32_t, std::uint32_t value) {
        using enum Access;
        if (a == director_mode_gate_read) this->gp[edx] = value;
        else if (a == default_fov_read) this->s.xmm[0] = _mm_set_ss(std::bit_cast<float>(value));
    }

    void stored(Access, std::uint32_t, std::uint32_t) {}

    void run() {
        Memory<Adapter> memory{*this};
        const auto outcome = logic::director_camera_slot_reset::run(memory, *this);
        this->reached(unsigned(outcome));
    }
};

template<class State, class Reference>
bool bridge(State &s, Reference reference) {
    return run_owner(s, 0x158240u, 0x15828cu, reference_mode(), verify_mode(), coverage(), summary(), reference,
        [](State &v, std::uint32_t *c, Trace<State> *t) { return Adapter<State>(v, c, t); });
}
} // namespace halo2::native_director_camera_slot_reset_detail
