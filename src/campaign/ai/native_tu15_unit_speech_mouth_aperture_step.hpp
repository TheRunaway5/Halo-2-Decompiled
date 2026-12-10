#pragma once
// Boundary adapter for unit speech mouth aperture smoother, 18F7A0
// (native_tu15_unit_speech_mouth_aperture_step_systems.hpp).
// ABI: EAX = unit_handle, XMM0 = target_aperture -> RET 0.
// HALO2_REFERENCE_UNIT_SPEECH_MOUTH_APERTURE_STEP=1 restores the translated body.
// HALO2_VERIFY_UNIT_SPEECH_MOUTH_APERTURE_STEP=1 records the native run and replays
// the unmodified translated body against it.
#include "campaign/ai/native_tu15_unit_speech_mouth_aperture_step_systems.hpp"
#include "gameplay/native_tu15_small_queries_common.hpp"
#include <bit>
#include <xmmintrin.h>

namespace halo2::native_unit_speech_mouth_aperture_step_detail {
using native_object_tick_detail::Trace;
using namespace native_object_tick_detail::boundary;
using native_small_queries_detail::flag;
using native_small_queries_detail::VerifySummary;
using native_small_queries_detail::run_owner;
namespace logic = halo2::native_unit_speech_mouth_aperture_step;
using Access = logic::unit_speech_mouth_aperture_step::Access;
using Outcome = logic::unit_speech_mouth_aperture_step::Outcome;

inline bool reference_mode() { static const bool v = flag("HALO2_REFERENCE_UNIT_SPEECH_MOUTH_APERTURE_STEP"); return v; }
inline bool verify_mode() { static const bool v = flag("HALO2_VERIFY_UNIT_SPEECH_MOUTH_APERTURE_STEP"); return v; }
enum Branch : unsigned {
    lipsync_disabled,
    not_unit_type,
    clamped_min,
    clamped_max,
    unclamped_step,
    branch_count,
};
static_assert(unsigned(Outcome::unclamped_step) + 1u == Branch::branch_count);
inline std::atomic<std::uint64_t> &coverage() { static std::atomic<std::uint64_t> v{0}; return v; }
inline VerifySummary &summary() { static VerifySummary v{"Unit speech mouth aperture step"}; return v; }

inline __m128 scalar(std::uint32_t bits) { return _mm_set_ss(std::bit_cast<float>(bits)); }
inline std::uint32_t scalar_bits(__m128 v) { return std::bit_cast<std::uint32_t>(_mm_cvtss_f32(v)); }

inline constexpr std::uint32_t sites[]{
    0x18f7a3u, // lipsync_globals_read
    0x18f7a8u, // lipsync_enabled_read
    0x18f7bcu, // object_table_read
    0x18f7c2u, // object_data_read
    0x18f7c5u, // min_delta_read
    0x18f7d6u, // object_ptr_read
    0x18f7dau, // cur_aperture_sub_read
    0x18f7ecu, // max_delta_read
    0x18f7fcu, // cur_aperture_add_read
    0x18f804u, // cur_aperture_write
};
static_assert(sizeof(sites) / sizeof(sites[0]) == unsigned(Access::cur_aperture_write) + 1u);

template<class State, class Route> struct Adapter : Port<State> {
    Route &route;
    Adapter(State &s, std::uint32_t *c, Trace<State> *t, Route &r) : Port<State>(s, c, t, {}), route(r) {}

    std::uint32_t instruction(Access a, std::uint32_t) const { return sites[unsigned(a)]; }

    std::uint32_t save_esi_take_handle() {
        this->push(0x18f7a0u, this->gp[esi]);
        this->gp[esi] = this->gp[eax];
        return this->gp[esi];
    }

    bool is_byte_nonzero(std::uint8_t b) {
        this->flags.logic(b & b, 1);
        return !this->flags.zf;
    }

    bool check_object_is_unit(std::uint32_t handle, std::uint32_t mask, std::uint32_t target) {
        this->push(0x18f7afu, mask);
        this->gp[eax] = handle;
        this->call_routed(route, 0x18f7b3u, 0x18f7b8u, target);
        this->flags.logic(this->gp[eax] & this->gp[eax], 4);
        return !this->flags.zf;
    }

    std::uint32_t load_min_and_entry_offset(std::uint32_t min_bits, std::uint32_t mask) {
        this->s.xmm[1] = scalar(min_bits);
        this->gp[esi] = this->flags.logic(this->gp[esi] & mask, 4);
        this->gp[ecx] = this->gp[esi] + this->gp[esi] * 2u;
        return this->gp[ecx] * 4u;
    }

    bool sub_cur_and_check_below_min(std::uint32_t cur_bits, std::uint32_t aperture_addr) {
        this->s.xmm[0] = _mm_sub_ss(this->s.xmm[0], scalar(cur_bits));
        this->gp[eax] = this->flags.plus(this->gp[eax], 0x208u, 4);
        (void)aperture_addr;
        this->flags.scalar_compare(this->s.xmm[1], this->s.xmm[0], false);
        return !this->flags.cf && !this->flags.zf;
    }

    bool load_max_and_check_above_max(std::uint32_t max_bits) {
        this->s.xmm[1] = scalar(max_bits);
        this->flags.scalar_compare(this->s.xmm[0], this->s.xmm[1], false);
        return !this->flags.cf && !this->flags.zf;
    }

    void select_bound_xmm1() {
        this->s.xmm[0] = this->s.xmm[1];
    }

    std::uint32_t add_step(std::uint32_t cur_bits) {
        this->s.xmm[1] = scalar(cur_bits);
        this->s.xmm[1] = _mm_add_ss(this->s.xmm[1], this->s.xmm[0]);
        return scalar_bits(this->s.xmm[1]);
    }

    void finish() {
        this->gp[esi] = this->pop(0x18f808u);
        this->ret(0x18f809u, 0u);
        this->publish(0x18f809u);
    }

    void loaded(Access a, std::uint32_t, std::uint32_t value) {
        using enum Access;
        if (a == lipsync_globals_read || a == object_data_read || a == object_ptr_read) this->gp[eax] = value;
        else if (a == lipsync_enabled_read) this->gp[ecx] = (this->gp[ecx] & ~0xffu) | (value & 0xffu);
        else if (a == object_table_read) this->gp[edx] = value;
    }

    void stored(Access, std::uint32_t, std::uint32_t) {}

    void run() {
        Memory<Adapter> memory{*this};
        const auto outcome = logic::unit_speech_mouth_aperture_step::run(memory, *this);
        this->reached(unsigned(outcome));
    }
};

template<class State, class Reference, class Route>
bool bridge(State &s, Reference reference, Route route) {
    return run_owner(s, 0x18f7a0u, 0x18f809u, reference_mode(), verify_mode(), coverage(), summary(), reference,
        [&](State &v, std::uint32_t *c, Trace<State> *t) { return Adapter<State, Route>(v, c, t, route); });
}
} // namespace halo2::native_unit_speech_mouth_aperture_step_detail
