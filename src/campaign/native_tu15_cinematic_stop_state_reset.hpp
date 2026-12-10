#pragma once
// Boundary adapter for cinematic stop state reset, 13F560
// (native_tu15_cinematic_stop_state_reset_systems.hpp).
// ABI: void -> void (RET 0).
// HALO2_REFERENCE_CINEMATIC_STOP_STATE_RESET=1 restores the translated body.
// HALO2_VERIFY_CINEMATIC_STOP_STATE_RESET=1 records the native run and replays
// the unmodified translated body against it.
#include "campaign/native_tu15_cinematic_stop_state_reset_systems.hpp"
#include "gameplay/native_tu15_small_queries_common.hpp"
#include <bit>
#include <xmmintrin.h>

namespace halo2::native_cinematic_stop_state_reset_detail {
using native_object_tick_detail::Trace;
using namespace native_object_tick_detail::boundary;
using native_small_queries_detail::flag;
using native_small_queries_detail::VerifySummary;
using native_small_queries_detail::run_owner;
namespace logic = halo2::native_cinematic_stop_state_reset;
using Access = logic::cinematic_stop_state_reset::Access;
using Outcome = logic::cinematic_stop_state_reset::Outcome;

inline bool reference_mode() { static const bool v = flag("HALO2_REFERENCE_CINEMATIC_STOP_STATE_RESET"); return v; }
inline bool verify_mode() { static const bool v = flag("HALO2_VERIFY_CINEMATIC_STOP_STATE_RESET"); return v; }
enum Branch : unsigned { reset_without_camera, reset_with_camera, branch_count };
static_assert(unsigned(Outcome::reset_with_camera) + 1u == Branch::branch_count);
inline std::atomic<std::uint64_t> &coverage() { static std::atomic<std::uint64_t> v{0}; return v; }
inline VerifySummary &summary() { static VerifySummary v{"Cinematic stop state reset"}; return v; }

inline constexpr std::uint32_t sites[]{
    0x13f560u, // hud_ptr_read
    0x13f565u, // players_ptr_read
    0x13f56du, // hud_flag81_write
    0x13f573u, // hud_flag80_write
    0x13f579u, // options_ptr_read
    0x13f57eu, // options_flag_write
    0x13f584u, // cinematic_ptr_read
    0x13f589u, // cinematic_flag04_write
    0x13f58cu, // players_flag06_write
    0x13f58fu, // ai_ptr_read
    0x13f596u, // camera_ptr_read
    0x13f59eu, // ai_flag20_write
    0x13f5a2u, // cinematic_flag05_write
    0x13f5a7u, // unit_one_float_read
    0x13f5b9u, // camera_zero_write
    0x13f5bbu, // camera_scale_180_write
    0x13f5c3u, // camera_scale_184_write
    0x13f5cbu, // camera_scale_188_write
    0x13f5d3u, // camera_scale_18c_write
    0x13f5dbu, // camera_scale_3f8_write
    0x13f5e6u, // camera_bias_190_write
    0x13f5efu, // subtitle_ptr_read
    0x13f5f4u, // subtitle_flag00_write
    0x13f5f6u, // title_ptr_read
    0x13f600u, // title_slot_0_write
    0x13f602u, // title_slot_1_write
    0x13f605u, // title_slot_2_write
    0x13f608u, // title_slot_3_write
    0x13f60bu, // skip_flag_write
};
static_assert(sizeof(sites) / sizeof(sites[0]) == unsigned(Access::skip_flag_write) + 1u);

template<class State> struct Adapter : Port<State> {
    Adapter(State &s, std::uint32_t *c, Trace<State> *t) : Port<State>(s, c, t, {}) {}

    std::uint32_t instruction(Access a, std::uint32_t) const { return sites[unsigned(a)]; }
    std::uint32_t direction_step() const { return (this->s.other_flags & 1024u) ? 0xfffffffcu : 4u; }

    void zero_edx() {
        this->gp[edx] = this->flags.logic(this->gp[edx] ^ this->gp[edx], 4);
    }

    void push_esi() {
        this->push(0x13f595u, this->gp[esi]);
    }

    bool check_camera_nonnull(std::uint32_t camera_ptr) {
        this->flags.minus(camera_ptr, this->gp[edx], 4);
        return !this->flags.zf;
    }

    void begin_camera_zero(std::uint32_t one_bits, std::uint32_t camera_ptr, std::uint32_t count) {
        this->s.xmm[0] = _mm_set_ss(std::bit_cast<float>(one_bits));
        this->push(0x13f5afu, this->gp[edi]);
        this->gp[ecx] = count;
        this->gp[eax] = this->flags.logic(this->gp[eax] ^ this->gp[eax], 4);
        this->gp[edi] = camera_ptr;
    }

    std::uint32_t zero_xmm0() {
        this->s.xmm[0] = _mm_xor_ps(this->s.xmm[0], this->s.xmm[0]);
        return std::bit_cast<std::uint32_t>(_mm_cvtss_f32(this->s.xmm[0]));
    }

    void pop_edi() {
        this->gp[edi] = this->pop(0x13f5eeu);
    }

    std::uint32_t prepare_title_slots(std::uint32_t title_ptr) {
        this->gp[ecx] = this->flags.logic(this->gp[ecx] ^ this->gp[ecx], 4);
        this->gp[eax] = this->flags.plus(title_ptr, 4u, 4);
        return this->gp[eax];
    }

    void loaded(Access a, std::uint32_t, std::uint32_t value) {
        using enum Access;
        if (a == hud_ptr_read || a == options_ptr_read || a == cinematic_ptr_read ||
            a == subtitle_ptr_read || a == title_ptr_read)
            this->gp[eax] = value;
        else if (a == players_ptr_read || a == ai_ptr_read)
            this->gp[ecx] = value;
        else if (a == camera_ptr_read)
            this->gp[esi] = value;
    }

    void stored(Access a, std::uint32_t, std::uint32_t) {
        if (a == Access::camera_zero_write) {
            this->gp[edi] += direction_step();
            --this->gp[ecx];
        }
    }

    void finish() {
        this->gp[esi] = this->pop(0x13f611u);
        this->ret(0x13f612u, 0u);
        this->publish(0x13f612u);
    }

    void run() {
        Memory<Adapter> memory{*this};
        const auto outcome = logic::cinematic_stop_state_reset::run(memory, *this);
        this->reached(unsigned(outcome));
    }
};

template<class State, class Reference>
bool bridge(State &s, Reference reference) {
    return run_owner(s, 0x13f560u, 0x13f612u, reference_mode(), verify_mode(), coverage(), summary(), reference,
        [](State &v, std::uint32_t *c, Trace<State> *t) { return Adapter<State>(v, c, t); });
}
} // namespace halo2::native_cinematic_stop_state_reset_detail
