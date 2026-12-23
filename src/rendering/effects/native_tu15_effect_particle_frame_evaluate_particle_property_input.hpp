#pragma once
// Boundary adapter for evaluating a particle property curve input channel, 252100.
#include "rendering/effects/native_tu15_effect_particle_frame_evaluate_particle_property_input_systems.hpp"
#include "gameplay/native_tu15_small_queries_common.hpp"
#include "rendering/effects/native_tu15_frame_particle_direction.hpp"
#include <bit>
#include <utility>

namespace halo2::native_effect_particle_frame_evaluate_particle_property_input_detail {
using native_object_tick_detail::Trace;
using namespace native_object_tick_detail::boundary;
using native_small_queries_detail::flag;
using native_small_queries_detail::VerifySummary;
using native_small_queries_detail::run_owner;
namespace logic = halo2::native_effect_particle_frame_evaluate_particle_property_input;
using Access = logic::effect_particle_frame_evaluate_particle_property_input::Access;
using Outcome = logic::effect_particle_frame_evaluate_particle_property_input::Outcome;

inline bool reference_mode() { static const bool v = flag("HALO2_REFERENCE_EFFECT_PARTICLE_FRAME_EVALUATE_PARTICLE_PROPERTY_INPUT"); return v; }
inline bool verify_mode() { static const bool v = flag("HALO2_VERIFY_EFFECT_PARTICLE_FRAME_EVALUATE_PARTICLE_PROPERTY_INPUT"); return v; }
enum Branch : unsigned {
    out_of_range, particle_age, particle_random_0, particle_u16_a, particle_u16_b,
    emitter_age, emitter_channel, system_age, game_time, effect_scale_a, effect_scale_b,
    spin_frac, cam_fwd_dot_frac, cam_right_dot_frac, system_byte, branch_count
};
static_assert(unsigned(Outcome::system_byte) + 1u == Branch::branch_count);
inline std::atomic<std::uint64_t> &coverage() { static std::atomic<std::uint64_t> v{0}; return v; }
inline VerifySummary &summary() { static VerifySummary v{"Effect particle frame evaluate_particle_property_input"}; return v; }

inline constexpr std::uint32_t sites[]{
    0x252112u,
    0x252121u, 0x252132u, 0x252143u, 0x25214cu, 0x252160u, 0x252169u,
    0x25217du, 0x25218eu, 0x2521a0u,
    0x2521a9u, 0x2521aeu, 0x2521b3u,
    0x2521bcu, 0x2521c4u, 0x2521cau, 0x2521d8u,
    0x2521e2u, 0x2521eau, 0x2521f0u, 0x2521feu,
    0x252217u, 0x25221cu, 0x252221u, 0x25222au,
    0x25224cu, 0x252251u, 0x252259u, 0x25225fu, 0x252264u, 0x25226cu, 0x252272u, 0x252277u, 0x252283u,
    0x25228eu, 0x252294u, 0x25229cu, 0x2522a2u, 0x2522aeu, 0x2522b6u, 0x2522c0u, 0x2522c5u, 0x2522cau, 0x2522eau,
    0x252306u, 0x25230bu, 0x252313u, 0x25231bu, 0x252323u, 0x25232bu,
    0x252331u, 0x252336u, 0x25233eu, 0x252344u, 0x252349u, 0x252351u,
    0x252357u, 0x252371u, 0x252379u, 0x25237fu, 0x2523a3u, 0x2523a9u,
    0x2523b4u, 0x2523bau, 0x2523c0u, 0x2523c6u, 0x2523d0u, 0x2523d6u, 0x2523e0u, 0x2523e8u, 0x2523edu,
    0x252409u,
    0x252419u, 0x252421u,
};
static_assert(sizeof(sites) / sizeof(sites[0]) == unsigned(Access::recip255_r) + 1u);

template<class State, class Child, class CanonicalBranch>
struct Adapter : Port<State> {
    Child &child;
    CanonicalBranch &canonical_branch;
    Adapter(State &s, std::uint32_t *c, Trace<State> *t, Child &ch, CanonicalBranch &cb)
        : Port<State>(s, c, t, {}), child(ch), canonical_branch(cb) {}
    std::uint32_t instruction(Access a, std::uint32_t) const { return sites[unsigned(a)]; }
    void loaded(Access a, std::uint32_t, std::uint32_t v) {
        switch (a) {
        case Access::p_u16_a_r:
        case Access::gt_ptr_r:
        case Access::eff_h_a_r:
        case Access::eff_h_b_r: this->gp[eax] = v; break;
        case Access::p_u16_b_r:
        case Access::eff_data_a_r:
        case Access::eff_data_b_r: this->gp[ecx] = v; break;
        case Access::eff_tbl_a_r:
        case Access::eff_tbl_b_r:
        case Access::sys_byte_r: this->gp[edx] = v; break;
        default: break;
        }
    }
    void stored(Access, std::uint32_t, std::uint32_t) {}
    std::uint32_t current_esp() const { return this->gp[esp]; }
    std::uint32_t particle_ptr() const { return this->gp[esi]; }
    std::uint32_t emitter_ptr() const { return this->gp[ecx]; }
    std::uint32_t system_ptr() const { return this->gp[edx]; }
    std::uint32_t enter() {
        this->s.xmm[1] = _mm_xor_ps(this->s.xmm[1], this->s.xmm[1]);
        this->gp[esp] = this->flags.minus(this->gp[esp], logic::kFrameSize, 4);
        this->flags.minus(this->gp[eax], logic::kMaxChannelIndex, 4);
        this->s.xmm[0] = this->s.xmm[1];
        return this->gp[eax];
    }
    bool is_out_of_range(std::uint32_t) const { return !this->flags.cf && !this->flags.zf; }
    std::uint32_t canonicalize_target(std::uint32_t raw) {
        this->publish(0x252112u);
        return canonical_branch(raw, this->s.image);
    }
    bool test_reg(std::uint32_t v) {
        this->flags.logic(v & v, 4);
        return !this->flags.zf;
    }
    void set_xmm0(std::uint32_t bits) { this->s.xmm[0] = _mm_set_ss(std::bit_cast<float>(bits)); }
    void copy_xmm0_from_xmm1() { this->s.xmm[0] = this->s.xmm[1]; }
    void sse_u16_scaled(std::uint16_t raw, std::uint32_t scale) {
        this->s.xmm[0] = _mm_cvtsi32_ss(this->s.xmm[0], static_cast<std::int32_t>(raw));
        this->s.xmm[0] = _mm_mul_ss(this->s.xmm[0], _mm_set_ss(std::bit_cast<float>(scale)));
    }
    void sse_u8_scaled(std::uint8_t raw, std::uint32_t scale) {
        this->s.xmm[0] = _mm_cvtsi32_ss(this->s.xmm[0], static_cast<std::int32_t>(raw));
        this->s.xmm[0] = _mm_mul_ss(this->s.xmm[0], _mm_set_ss(std::bit_cast<float>(scale)));
    }
    void sse_game_time(std::uint32_t ticks, std::uint32_t dt) {
        this->s.xmm[0] = _mm_cvtsi32_ss(this->s.xmm[0], static_cast<std::int32_t>(ticks));
        this->s.xmm[0] = _mm_mul_ss(this->s.xmm[0], _mm_set_ss(std::bit_cast<float>(dt)));
    }
    bool is_invalid_handle(std::uint32_t h) {
        this->flags.minus(h, logic::kInvalidHandle, 4);
        return this->flags.zf;
    }
    std::uint32_t scale_effect_handle(std::uint32_t h) {
        this->gp[eax] = this->flags.logic(h & 0xffffu, 4);
        this->gp[eax] = this->flags.product(this->gp[eax], logic::kEffectDatumStride);
        return this->gp[eax];
    }
    void sse_trunc_to_eax(std::uint32_t rel) {
        this->s.xmm[0] = _mm_set_ss(std::bit_cast<float>(rel));
        this->gp[eax] = std::uint32_t(_mm_cvttss_si32(this->s.xmm[0]));
    }
    void sse_frac_from_xmm2(std::uint32_t f1) {
        this->s.xmm[0] = _mm_set_ss(std::bit_cast<float>(f1));
        this->s.xmm[2] = _mm_cvtsi32_ss(this->s.xmm[2], static_cast<std::int32_t>(this->gp[eax]));
        this->s.xmm[0] = _mm_sub_ss(this->s.xmm[0], this->s.xmm[2]);
    }
    bool sse_is_negative_xmm0() {
        this->flags.scalar_compare(this->s.xmm[1], this->s.xmm[0], false);
        return !(this->flags.cf || this->flags.zf);
    }
    void sse_add_xmm0(std::uint32_t one) {
        this->s.xmm[0] = _mm_add_ss(this->s.xmm[0], _mm_set_ss(std::bit_cast<float>(one)));
    }
    std::uint32_t sse_sub_to_xmm0(std::uint32_t a, std::uint32_t b) {
        this->s.xmm[0] = _mm_sub_ss(_mm_set_ss(std::bit_cast<float>(a)), _mm_set_ss(std::bit_cast<float>(b)));
        return std::bit_cast<std::uint32_t>(_mm_cvtss_f32(this->s.xmm[0]));
    }
    void set_ecx_delta(std::uint32_t ptr) { this->gp[ecx] = ptr; }
    void call_normalize(std::uint32_t pc, std::uint32_t next) {
        if (!native_frame_particle_direction::normalize(*this,pc,next))
            this->call_routed(child, pc, next, logic::kNormalizeVec3Target);
    }
    std::uint32_t sse_cam_fwd_dot(std::uint32_t ndz, std::uint32_t fz, std::uint32_t ndy, std::uint32_t fy,
                                  std::uint32_t fx, std::uint32_t ndx, std::uint32_t freq) {
        this->s.xmm[1] = _mm_mul_ss(_mm_set_ss(std::bit_cast<float>(ndz)), _mm_set_ss(std::bit_cast<float>(fz)));
        this->s.xmm[0] = _mm_mul_ss(_mm_set_ss(std::bit_cast<float>(ndy)), _mm_set_ss(std::bit_cast<float>(fy)));
        this->s.xmm[1] = _mm_add_ss(this->s.xmm[1], this->s.xmm[0]);
        this->s.xmm[0] = _mm_mul_ss(_mm_set_ss(std::bit_cast<float>(fx)), _mm_set_ss(std::bit_cast<float>(ndx)));
        this->s.xmm[1] = _mm_add_ss(this->s.xmm[1], this->s.xmm[0]);
        this->s.xmm[1] = _mm_mul_ss(this->s.xmm[1], _mm_set_ss(std::bit_cast<float>(freq)));
        return std::bit_cast<std::uint32_t>(_mm_cvtss_f32(this->s.xmm[1]));
    }
    void sse_load_cross_setup(std::uint32_t uy, std::uint32_t fz, std::uint32_t fy) {
        this->s.xmm[2] = _mm_set_ss(std::bit_cast<float>(uy));
        this->s.xmm[3] = _mm_set_ss(std::bit_cast<float>(fz));
        this->s.xmm[1] = _mm_set_ss(std::bit_cast<float>(fy));
    }
    std::uint32_t sse_cross_x(std::uint32_t uz) {
        this->s.xmm[0] = _mm_set_ss(std::bit_cast<float>(uz));
        this->s.xmm[5] = _mm_mul_ss(this->s.xmm[0], this->s.xmm[1]);
        this->s.xmm[4] = _mm_mul_ss(this->s.xmm[2], this->s.xmm[3]);
        this->s.xmm[4] = _mm_sub_ss(this->s.xmm[4], this->s.xmm[5]);
        return std::bit_cast<std::uint32_t>(_mm_cvtss_f32(this->s.xmm[4]));
    }
    void sse_load_xmm5(std::uint32_t ux) { this->s.xmm[5] = _mm_set_ss(std::bit_cast<float>(ux)); }
    std::pair<std::uint32_t, std::uint32_t> sse_cross_yz(std::uint32_t fx) {
        this->s.xmm[4] = _mm_set_ss(std::bit_cast<float>(fx));
        this->s.xmm[0] = _mm_mul_ss(this->s.xmm[0], this->s.xmm[4]);
        this->s.xmm[3] = _mm_mul_ss(this->s.xmm[3], this->s.xmm[5]);
        this->s.xmm[1] = _mm_mul_ss(this->s.xmm[1], this->s.xmm[5]);
        this->s.xmm[2] = _mm_mul_ss(this->s.xmm[2], this->s.xmm[4]);
        this->s.xmm[0] = _mm_sub_ss(this->s.xmm[0], this->s.xmm[3]);
        this->s.xmm[1] = _mm_sub_ss(this->s.xmm[1], this->s.xmm[2]);
        return {
            std::bit_cast<std::uint32_t>(_mm_cvtss_f32(this->s.xmm[0])),
            std::bit_cast<std::uint32_t>(_mm_cvtss_f32(this->s.xmm[1])),
        };
    }
    std::uint32_t sse_cam_right_dot(std::uint32_t rz, std::uint32_t ndz, std::uint32_t ry, std::uint32_t ndy,
                                    std::uint32_t rx, std::uint32_t ndx, std::uint32_t freq) {
        this->s.xmm[0] = _mm_mul_ss(_mm_set_ss(std::bit_cast<float>(rz)), _mm_set_ss(std::bit_cast<float>(ndz)));
        this->s.xmm[1] = _mm_mul_ss(_mm_set_ss(std::bit_cast<float>(ry)), _mm_set_ss(std::bit_cast<float>(ndy)));
        this->s.xmm[0] = _mm_add_ss(this->s.xmm[0], this->s.xmm[1]);
        this->s.xmm[1] = _mm_mul_ss(_mm_set_ss(std::bit_cast<float>(rx)), _mm_set_ss(std::bit_cast<float>(ndx)));
        this->s.xmm[0] = _mm_add_ss(this->s.xmm[0], this->s.xmm[1]);
        this->s.xmm[0] = _mm_mul_ss(this->s.xmm[0], _mm_set_ss(std::bit_cast<float>(freq)));
        this->s.xmm[1] = this->s.xmm[0];
        return std::bit_cast<std::uint32_t>(_mm_cvtss_f32(this->s.xmm[1]));
    }
    bool sse_frac_xmm1_and_is_neg(std::uint32_t rel) {
        this->s.xmm[0] = _mm_set_ss(std::bit_cast<float>(rel));
        this->gp[eax] = std::uint32_t(_mm_cvttss_si32(this->s.xmm[0]));
        this->s.xmm[0] = _mm_cvtsi32_ss(this->s.xmm[0], static_cast<std::int32_t>(this->gp[eax]));
        this->s.xmm[1] = _mm_sub_ss(this->s.xmm[1], this->s.xmm[0]);
        this->s.xmm[0] = this->s.xmm[1];
        this->s.xmm[1] = _mm_xor_ps(this->s.xmm[1], this->s.xmm[1]);
        this->flags.scalar_compare(this->s.xmm[1], this->s.xmm[0], false);
        return !(this->flags.cf || this->flags.zf);
    }
    void finish_at(std::uint32_t ret_pc) {
        this->gp[esp] = this->flags.plus(this->gp[esp], logic::kFrameSize, 4);
        this->ret(ret_pc, 0u);
        this->publish(ret_pc);
    }
    void finish_252429() { this->finish_at(0x25242cu); }
    void run() {
        Memory<Adapter> memory{*this};
        this->reached(unsigned(logic::effect_particle_frame_evaluate_particle_property_input::run(memory, *this)));
    }
};

template<class State, class Reference, class Child, class CanonicalBranch>
bool bridge(State &s, Reference reference, Child child, CanonicalBranch canonical_branch) {
    return run_owner(s, 0x252100u, 0x25242cu, reference_mode(), verify_mode(), coverage(), summary(), reference,
        [&](State &v, std::uint32_t *c, Trace<State> *t) {
            return Adapter<State, Child, CanonicalBranch>(v, c, t, child, canonical_branch);
        });
}
} // namespace halo2::native_effect_particle_frame_evaluate_particle_property_input_detail
