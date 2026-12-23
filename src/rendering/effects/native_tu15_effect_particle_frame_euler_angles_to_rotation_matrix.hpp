#pragma once
// Boundary adapter for building a 3x3 rotation matrix from roll/pitch/yaw angles, 1458A0.
#include "rendering/effects/native_tu15_effect_particle_frame_euler_angles_to_rotation_matrix_systems.hpp"
#include "gameplay/native_tu15_small_queries_common.hpp"
#include "gameplay/native_tu15_x87_helpers.hpp"
#include <bit>

namespace halo2::native_effect_particle_frame_euler_angles_to_rotation_matrix_detail {
using native_object_tick_detail::Trace;
using namespace native_object_tick_detail::boundary;
using native_small_queries_detail::flag;
using native_small_queries_detail::VerifySummary;
using native_small_queries_detail::run_owner;
namespace logic = halo2::native_effect_particle_frame_euler_angles_to_rotation_matrix;
using Access = logic::effect_particle_frame_euler_angles_to_rotation_matrix::Access;
using Outcome = logic::effect_particle_frame_euler_angles_to_rotation_matrix::Outcome;

inline bool reference_mode() { static const bool v = flag("HALO2_REFERENCE_EFFECT_PARTICLE_FRAME_EULER_ANGLES_TO_ROTATION_MATRIX"); return v; }
inline bool verify_mode() { static const bool v = flag("HALO2_VERIFY_EFFECT_PARTICLE_FRAME_EULER_ANGLES_TO_ROTATION_MATRIX"); return v; }
enum Branch : unsigned { computed, branch_count };
static_assert(unsigned(Outcome::computed) + 1u == Branch::branch_count);
inline std::atomic<std::uint64_t> &coverage() { static std::atomic<std::uint64_t> v{0}; return v; }
inline VerifySummary &summary() { static VerifySummary v{"Effect particle frame euler_angles_to_rotation_matrix"}; return v; }

inline constexpr std::uint32_t sites[]{
    0x1458a3u, 0x1458a9u, 0x1458acu, 0x1458b0u, 0x1458b7u,
    0x1458bbu, 0x1458bfu, 0x1458c7u, 0x1458cbu, 0x1458d1u,
    0x1458d5u, 0x1458dbu, 0x1458dfu, 0x1458e3u, 0x1458f6u,
    0x1458fau, 0x145900u, 0x145904u, 0x145912u, 0x145918u,
    0x14591au, 0x145921u, 0x145925u, 0x145935u, 0x145940u,
    0x145957u, 0x14595du, 0x145965u, 0x145976u,
    0x145984u, 0x145989u, 0x14598eu, 0x145993u, 0x145998u,
};
static_assert(sizeof(sites) / sizeof(sites[0]) == unsigned(Access::out_m22_w) + 1u);

template<class State>
struct Adapter : Port<State> {
    Adapter(State &s, std::uint32_t *c, Trace<State> *t) : Port<State>(s, c, t, {}) {}
    std::uint32_t instruction(Access a, std::uint32_t) const { return sites[unsigned(a)]; }
    void loaded(Access, std::uint32_t, std::uint32_t) {}
    void stored(Access, std::uint32_t, std::uint32_t) {}
    std::uint32_t out_matrix_ptr() const { return this->gp[eax]; }
    std::uint32_t enter() {
        this->gp[esp] = this->flags.minus(this->gp[esp], logic::kFrameSize, 4);
        return this->gp[esp];
    }
    void fp_push(std::uint32_t pc, std::uint32_t bits) {
        this->publish(pc);
        this->s.fp.push(static_cast<long double>(std::bit_cast<float>(bits)));
    }
    void fp_pop() { this->s.fp.pop(); }
    std::uint32_t fp_cos(std::uint32_t pc, std::uint32_t bits) {
        this->fp_push(pc, bits);
        std::uint16_t status{};
        this->s.fp.st(0) = native_tu15_x87::fcos(this->s.fp.st(0), status);
        this->s.fp.status = std::uint16_t((this->s.fp.status & ~0x600u) | (status & 0x600u));
        return native_tu15_x87::single_spill(this->s.fp.st(0), this->s.fp.status);
    }
    std::uint32_t fp_sin(std::uint32_t pc, std::uint32_t bits) {
        this->fp_push(pc, bits);
        std::uint16_t status{};
        this->s.fp.st(0) = native_tu15_x87::fsin(this->s.fp.st(0), status);
        this->s.fp.status = std::uint16_t((this->s.fp.status & ~0x600u) | (status & 0x600u));
        return native_tu15_x87::single_spill(this->s.fp.st(0), this->s.fp.status);
    }
    std::uint32_t sse_load_xmm4_and_fp_sin(std::uint32_t bits) {
        this->s.xmm[4] = _mm_set_ss(std::bit_cast<float>(bits));
        std::uint16_t status{};
        this->s.fp.st(0) = native_tu15_x87::fsin(this->s.fp.st(0), status);
        this->s.fp.status = std::uint16_t((this->s.fp.status & ~0x600u) | (status & 0x600u));
        return native_tu15_x87::single_spill(this->s.fp.st(0), this->s.fp.status);
    }
    std::uint32_t sse_load_xmm6_and_fp_cos(std::uint32_t bits) {
        this->s.xmm[6] = _mm_set_ss(std::bit_cast<float>(bits));
        std::uint16_t status{};
        this->s.fp.st(0) = native_tu15_x87::fcos(this->s.fp.st(0), status);
        this->s.fp.status = std::uint16_t((this->s.fp.status & ~0x600u) | (status & 0x600u));
        return native_tu15_x87::single_spill(this->s.fp.st(0), this->s.fp.status);
    }
    std::uint32_t sse_load_xmm3_and_fp_sin_premul(std::uint32_t bits) {
        this->s.xmm[3] = _mm_set_ss(std::bit_cast<float>(bits));
        std::uint16_t status{};
        this->s.fp.st(0) = native_tu15_x87::fsin(this->s.fp.st(0), status);
        this->s.fp.status = std::uint16_t((this->s.fp.status & ~0x600u) | (status & 0x600u));
        this->s.xmm[0] = _mm_mul_ss(this->s.xmm[3], this->s.xmm[4]);
        this->s.xmm[3] = _mm_mul_ss(this->s.xmm[3], this->s.xmm[6]);
        return native_tu15_x87::single_spill(this->s.fp.st(0), this->s.fp.status);
    }
    void sse_load_xmm2(std::uint32_t bits) { this->s.xmm[2] = _mm_set_ss(std::bit_cast<float>(bits)); }
    void fp_mul_and_sse_step1(std::uint32_t bits) {
        this->s.fp.st(0) = this->s.fp.st(0) * static_cast<long double>(std::bit_cast<float>(bits));
        this->s.xmm[1] = _mm_mul_ss(this->s.xmm[2], this->s.xmm[4]);
        this->s.xmm[4] = this->s.xmm[3];
    }
    std::uint32_t sse_load_xmm3_and_spill(std::uint32_t bits) {
        this->s.xmm[3] = _mm_set_ss(std::bit_cast<float>(bits));
        return native_tu15_x87::single_spill(this->s.fp.st(0), this->s.fp.status);
    }
    void fp_push_and_copy_xmm5(std::uint32_t bits) {
        this->fp_push(0x14591au, bits);
        this->s.xmm[5] = this->s.xmm[4];
    }
    std::uint32_t fp_mul_and_get_xmm4(std::uint32_t bits) {
        this->s.fp.st(0) = this->s.fp.st(0) * static_cast<long double>(std::bit_cast<float>(bits));
        return std::bit_cast<std::uint32_t>(_mm_cvtss_f32(this->s.xmm[4]));
    }
    std::uint32_t sse_step2_and_spill() {
        this->s.xmm[4] = _mm_xor_ps(this->s.xmm[4], this->s.xmm[4]);
        this->s.xmm[5] = _mm_mul_ss(this->s.xmm[5], this->s.xmm[3]);
        this->s.xmm[7] = this->s.xmm[4];
        return native_tu15_x87::single_spill(this->s.fp.st(0), this->s.fp.status);
    }
    std::uint32_t sse_compute_m10() {
        this->s.xmm[7] = _mm_sub_ss(this->s.xmm[7], this->s.xmm[5]);
        this->s.xmm[7] = _mm_sub_ss(this->s.xmm[7], this->s.xmm[1]);
        return std::bit_cast<std::uint32_t>(_mm_cvtss_f32(this->s.xmm[7]));
    }
    std::uint32_t sse_compute_m11_pre() {
        this->s.xmm[2] = _mm_mul_ss(this->s.xmm[2], this->s.xmm[6]);
        this->s.xmm[5] = _mm_mul_ss(this->s.xmm[2], this->s.xmm[3]);
        this->s.xmm[7] = _mm_sub_ss(this->s.xmm[0], this->s.xmm[5]);
        return std::bit_cast<std::uint32_t>(_mm_cvtss_f32(this->s.xmm[7]));
    }
    void sse_load_xmm5(std::uint32_t bits) { this->s.xmm[5] = _mm_set_ss(std::bit_cast<float>(bits)); }
    void sse_copy_xmm7_from_xmm5() { this->s.xmm[7] = this->s.xmm[5]; }
    void sse_step3(std::uint32_t bits) {
        this->s.xmm[5] = _mm_mul_ss(this->s.xmm[5], _mm_set_ss(std::bit_cast<float>(bits)));
        this->s.xmm[1] = _mm_mul_ss(this->s.xmm[1], this->s.xmm[3]);
        this->s.xmm[0] = _mm_mul_ss(this->s.xmm[0], this->s.xmm[3]);
        this->s.xmm[4] = _mm_sub_ss(this->s.xmm[4], this->s.xmm[1]);
    }
    void sse_finish_rows(std::uint32_t crsy_bits) {
        this->s.xmm[4] = _mm_sub_ss(this->s.xmm[4], _mm_set_ss(std::bit_cast<float>(crsy_bits)));
        this->s.xmm[7] = _mm_mul_ss(this->s.xmm[7], this->s.xmm[6]);
        this->s.xmm[2] = _mm_sub_ss(this->s.xmm[2], this->s.xmm[0]);
    }
    std::uint32_t reg_xmm_bits(unsigned idx) const {
        return std::bit_cast<std::uint32_t>(_mm_cvtss_f32(this->s.xmm[idx]));
    }
    void finish() {
        this->gp[esp] = this->flags.plus(this->gp[esp], logic::kFrameSize, 4);
        this->ret(0x1459a0u, 12u);
        this->publish(0x1459a0u);
    }
    void run() {
        Memory<Adapter> memory{*this};
        this->reached(unsigned(logic::effect_particle_frame_euler_angles_to_rotation_matrix::run(memory, *this)));
    }
};

template<class State, class Reference>
bool bridge(State &s, Reference reference) {
    return run_owner(s, 0x1458a0u, 0x1459a0u, reference_mode(), verify_mode(), coverage(), summary(), reference,
        [&](State &v, std::uint32_t *c, Trace<State> *t) { return Adapter<State>(v, c, t); });
}
} // namespace halo2::native_effect_particle_frame_euler_angles_to_rotation_matrix_detail
