#pragma once
// Boundary adapter for evaluating turbulence curves and applying velocity/spin forces to particles, 2C3E30.
#include "rendering/effects/native_tu15_effect_particle_frame_apply_particle_turbulence_forces_systems.hpp"
#include "gameplay/native_tu15_small_queries_common.hpp"
#include <bit>

namespace halo2::native_effect_particle_frame_apply_particle_turbulence_forces_detail {
using native_object_tick_detail::Trace;
using native_object_tick_detail::sx16;
inline void set_low_word(std::uint32_t &reg, std::uint32_t value) { reg = (reg & 0xffff0000u) | (value & 0xffffu); }
using namespace native_object_tick_detail::boundary;
using native_small_queries_detail::flag;
using native_small_queries_detail::VerifySummary;
using native_small_queries_detail::run_owner;
namespace logic = halo2::native_effect_particle_frame_apply_particle_turbulence_forces;
using Access = logic::effect_particle_frame_apply_particle_turbulence_forces::Access;
using Outcome = logic::effect_particle_frame_apply_particle_turbulence_forces::Outcome;

inline bool reference_mode() { static const bool v = flag("HALO2_REFERENCE_EFFECT_PARTICLE_FRAME_APPLY_PARTICLE_TURBULENCE_FORCES"); return v; }
inline bool verify_mode() { static const bool v = flag("HALO2_VERIFY_EFFECT_PARTICLE_FRAME_APPLY_PARTICLE_TURBULENCE_FORCES"); return v; }
enum Branch : unsigned { empty_list, all_skipped, applied_forces, branch_count };
static_assert(unsigned(Outcome::applied_forces) + 1u == Branch::branch_count);
inline std::atomic<std::uint64_t> &coverage() { static std::atomic<std::uint64_t> v{0}; return v; }
inline VerifySummary &summary() { static VerifySummary v{"Effect particle frame apply_particle_turbulence_forces"}; return v; }

inline constexpr std::uint32_t sites[]{
    0x2c3e33u, 0x2c3e3au, 0x2c3e41u, 0x2c3e49u, 0x2c3e4du,
    0x2c3e54u, 0x2c3e5cu, 0x2c3e60u, 0x2c3e64u, 0x2c3e6bu, 0x2c3e72u, 0x2c3e78u, 0x2c3e7eu, 0x2c3e84u,
    0x2c3e8cu, 0x2c3e90u, 0x2c3e94u, 0x2c3eabu, 0x2c3eabu, 0x2c3eb2u,
    0x2c3ed2u, 0x2c3edau, 0x2c3ee0u, 0x2c3eefu,
    0x2c3f00u, 0x2c3f04u, 0x2c3f0au, 0x2c3f16u, 0x2c3f1cu, 0x2c3f20u, 0x2c3f2au, 0x2c3f32u,
    0x2c3f3cu, 0x2c3f47u, 0x2c3f53u, 0x2c3f5au,
    0x2c3f5eu, 0x2c3f65u, 0x2c3f68u, 0x2c3f71u, 0x2c3f76u, 0x2c3f8fu, 0x2c3f95u, 0x2c3f99u,
    0x2c3fa9u, 0x2c3fb0u, 0x2c3fbeu,
    0x2c3fcdu, 0x2c3fd4u, 0x2c3fe4u, 0x2c3ff0u, 0x2c3ff6u,
    0x2c400au, 0x2c400fu, 0x2c4012u, 0x2c401fu, 0x2c4025u, 0x2c4038u,
    0x2c4042u, 0x2c404au, 0x2c4053u, 0x2c4059u, 0x2c4062u, 0x2c4068u, 0x2c406eu, 0x2c4073u,
    0x2c407bu, 0x2c4089u, 0x2c4092u, 0x2c4097u, 0x2c40a0u, 0x2c40a5u, 0x2c40aeu,
    0x2c40b3u,
};
static_assert(sizeof(sites) / sizeof(sites[0]) == unsigned(Access::cur_handle_loop_check_r) + 1u);

template<class State, class Child>
struct Adapter : Port<State> {
    Child &child;
    Adapter(State &s, std::uint32_t *c, Trace<State> *t, Child &ch) : Port<State>(s, c, t, {}), child(ch) {}
    std::uint32_t instruction(Access a, std::uint32_t) const { return sites[unsigned(a)]; }
    void loaded(Access a, std::uint32_t, std::uint32_t v) {
        switch (a) {
        case Access::arg2_r:
        case Access::pending_mask_r:
        case Access::particle_next_r:
        case Access::cache_part_r:
        case Access::cache_slot2_loop_r:
        case Access::cache_mask_post_r:
        case Access::game_time_ptr_r: this->gp[eax] = v; break;
        case Access::seed_entry_val_r: this->gp[eax] = sx16(v); break;
        case Access::arg0_r:
        case Access::particles_table_r:
        case Access::cache_mask_loop_r:
        case Access::arg1_seed_r:
        case Access::seed_entries_ptr_r: this->gp[edx] = v; break;
        case Access::arg1_r:
        case Access::particles_data_r:
        case Access::cache_mask_reset_r:
        case Access::arg0_loop_r:
        case Access::cache_sys_loop_r:
        case Access::arg0_inner_r:
        case Access::players_table_r:
        case Access::game_time_ticks_r: this->gp[ecx] = v; break;
        case Access::sys_seed_index_r: set_low_word(this->gp[ecx], v); break;
        case Access::ctx_mask_r: this->gp[ebx] = v; break;
        case Access::ctx_force_def_r:
        case Access::cur_handle_r: this->gp[ebp] = v; break;
        case Access::ctx_input_mask_r:
        case Access::ctx_input_mask_loop_r:
        case Access::curves_base_r: this->gp[esi] = v; break;
        default: break;
        }
    }
    void stored(Access, std::uint32_t, std::uint32_t) {}
    std::uint32_t sp_off(std::uint32_t disp) const { return this->gp[esp] + disp; }
    std::uint32_t xmm0_bits() const { return std::bit_cast<std::uint32_t>(_mm_cvtss_f32(this->s.xmm[0])); }
    std::uint32_t particle_ptr() const { return this->gp[ebp]; }
    void alloc_frame() { this->gp[esp] = this->flags.minus(this->gp[esp], logic::kFrameSize, 4); }
    void zero_xmm0() { this->s.xmm[0] = _mm_xor_ps(this->s.xmm[0], this->s.xmm[0]); }
    void push_ebx() { this->push(0x2c3e48u, this->gp[ebx]); }
    void push_ebp() { this->push(0x2c3e4cu, this->gp[ebp]); }
    void push_esi_edi_and_clear() {
        this->push(0x2c3e50u, this->gp[esi]);
        this->push(0x2c3e51u, this->gp[edi]);
        this->gp[edi] = this->flags.logic(this->gp[edi] ^ this->gp[edi], 4);
    }
    bool clear_eax_and_test_sys(std::uint32_t sys_ptr) {
        this->gp[eax] = this->flags.logic(this->gp[eax] ^ this->gp[eax], 4);
        this->flags.minus(sys_ptr, this->gp[edi], 4);
        return !this->flags.zf;
    }
    void set_eax_from_ecx() { this->gp[eax] = this->gp[ecx]; }
    void call_eval_const_inputs(std::uint32_t input_mask) {
        this->gp[ecx] = this->gp[esp] + 0x34u;
        this->push(0x2c3e9bu, this->gp[ecx]);
        this->push(0x2c3e9cu, this->gp[edi]);
        this->push(0x2c3e9du, this->gp[edi]);
        this->push(0x2c3e9eu, this->gp[eax]);
        this->gp[esi] = this->flags.logic(input_mask & logic::kConstantInputMask, 4);
        this->push(0x2c3ea5u, this->gp[esi]);
        this->call_routed(child, 0x2c3ea6u, 0x2c3eabu, logic::kEvalInputsTarget);
    }
    std::uint32_t or_const_mask(std::uint32_t prev) {
        return this->flags.logic(prev | this->gp[esi], 4);
    }
    std::uint32_t init_curves_base(std::uint32_t) {
        this->gp[eax] = this->gp[ebp] + 0x4u;
        return this->gp[eax];
    }
    void set_esi_curves_base(std::uint32_t base) { this->gp[esi] = base; }
    bool const_loop_has_pending() {
        this->flags.logic(this->gp[ebx] & this->gp[ebx], 4);
        return !this->flags.zf;
    }
    bool const_loop_bit_matches() {
        this->gp[ebp] = 1u;
        this->gp[ecx] = this->gp[edi];
        this->gp[ebp] = this->flags.shift(this->gp[ebp], this->gp[ecx] & 0xffu, 4);
        this->flags.logic(this->gp[ebx] & this->gp[ebp], 4);
        return !this->flags.zf;
    }
    std::uint32_t call_eval_curve_const() {
        this->gp[ebx] = this->gp[esp] + 0x34u;
        this->call_routed(child, 0x2c3ecdu, 0x2c3ed2u, logic::kEvalCurveTarget);
        return this->xmm0_bits();
    }
    std::uint32_t clear_pending_bit(std::uint32_t pend) {
        this->gp[ebp] = ~this->gp[ebp];
        this->gp[eax] = this->flags.logic(pend & this->gp[ebp], 4);
        return this->gp[eax];
    }
    std::uint32_t const_curve_slot_addr() const { return this->gp[esp] + 0x1cu + this->gp[edi] * 4u; }
    void set_ebx_pending(std::uint32_t rem) { this->gp[ebx] = rem; }
    bool const_loop_advance() {
        this->gp[edi] = this->flags.increment(this->gp[edi], 4, false);
        this->gp[esi] = this->flags.plus(this->gp[esi], logic::kCurveDefStride, 4);
        this->flags.minus(this->gp[edi], logic::kCurveCount, 4);
        return this->flags.cf;
    }
    bool is_invalid_handle(std::uint32_t h) {
        this->flags.minus(h, logic::kInvalidHandle, 4);
        return this->flags.zf;
    }
    std::uint32_t scale_particle_handle(std::uint32_t h) {
        this->gp[ebp] = this->flags.logic(h & 0xffffu, 4);
        this->gp[ebp] = this->flags.shift(this->gp[ebp], 6u, 4);
        return this->gp[ebp];
    }
    std::uint32_t add_particle_base(std::uint32_t poff, std::uint32_t pdata) {
        this->gp[ebp] = this->flags.plus(poff, pdata, 4);
        return this->gp[ebp];
    }
    bool is_particle_inactive(std::uint8_t pflags) {
        this->flags.logic(pflags & logic::kParticleInactiveFlags, 1);
        return !this->flags.zf;
    }
    bool is_age_above_one(std::uint32_t one, std::uint32_t age) {
        this->s.xmm[0] = _mm_set_ss(std::bit_cast<float>(one));
        this->flags.scalar_compare(this->s.xmm[0], _mm_set_ss(std::bit_cast<float>(age)), false);
        return this->flags.cf;
    }
    bool particle_cache_miss(std::uint32_t part, std::uint32_t cached) {
        this->flags.minus(part, cached, 4);
        return !this->flags.zf;
    }
    std::uint32_t reset_particle_cache(std::uint32_t part, std::uint32_t cm) {
        this->gp[eax] = part;
        this->gp[ecx] = this->flags.logic(cm & logic::kCacheResetMask, 4);
        return this->gp[ecx];
    }
    void push_cache_ptr() {
        this->gp[edx] = this->gp[esp] + 0x34u;
        this->push(0x2c3f70u, this->gp[edx]);
    }
    void push_cached_part() { this->push(0x2c3f75u, this->gp[eax]); }
    void call_eval_part_inputs(std::uint32_t cmask, std::uint32_t cslot2, std::uint32_t csys, std::uint32_t imask) {
        this->push(0x2c3f7du, cslot2);
        this->gp[edx] = ~cmask;
        this->gp[esi] = this->flags.logic(imask & logic::kParticleInputMask, 4);
        this->push(0x2c3f86u, csys);
        this->gp[edx] = this->flags.logic(this->gp[edx] & this->gp[esi], 4);
        this->push(0x2c3f89u, this->gp[edx]);
        this->call_routed(child, 0x2c3f8au, 0x2c3f8fu, logic::kEvalInputsTarget);
    }
    std::uint32_t or_part_mask(std::uint32_t cm_post) {
        this->gp[eax] = this->flags.logic(cm_post | this->gp[esi], 4);
        return this->gp[eax];
    }
    void init_var_curve_loop() {
        this->gp[edi] = this->flags.logic(this->gp[edi] ^ this->gp[edi], 4);
    }
    std::uint32_t var_curve_bit() {
        this->gp[ecx] = this->gp[edi];
        this->gp[eax] = 1u;
        this->gp[eax] = this->flags.shift(this->gp[eax], this->gp[ecx] & 0xffu, 4);
        return this->gp[eax];
    }
    bool is_var_curve(std::uint32_t cmask, std::uint32_t bit) {
        this->flags.logic(cmask & bit, 4);
        return this->flags.zf;
    }
    std::uint32_t call_eval_curve_var() {
        this->gp[ebx] = this->gp[esp] + 0x34u;
        this->call_routed(child, 0x2c3fb9u, 0x2c3fbeu, logic::kEvalCurveTarget);
        return this->xmm0_bits();
    }
    std::uint32_t var_curve_slot_addr() const { return this->gp[esp] + 0x1cu + this->gp[edi] * 4u; }
    bool var_curve_advance() {
        this->gp[edi] = this->flags.increment(this->gp[edi], 4, false);
        this->gp[esi] = this->flags.plus(this->gp[esi], logic::kCurveDefStride, 4);
        this->flags.minus(this->gp[edi], logic::kCurveCount, 4);
        return this->flags.cf;
    }
    bool has_seed_index(std::uint16_t seed_idx) {
        this->gp[eax] = this->flags.logic(this->gp[eax] | logic::kInvalidHandle, 4);
        this->flags.minus(seed_idx, 0xffffu, 2);
        return !this->flags.zf;
    }
    std::uint32_t sx16_seed_index(std::uint16_t seed_idx) {
        this->gp[eax] = sx16(seed_idx);
        return this->gp[eax];
    }
    std::uint32_t scale_seed_index(std::uint32_t seed_off) {
        this->gp[eax] = this->flags.product(seed_off, logic::kSeedEntryStride);
        return this->gp[eax];
    }
    void call_noise_vec(std::uint32_t part) {
        this->push(0x2c3ffbu, 8u);
        this->gp[ecx] = part + offsetof(logic::ParticleDatum, pos_x);
        this->push(0x2c4000u, this->gp[ecx]);
        this->gp[edi] = this->gp[esp] + 0x30u;
        this->call_routed(child, 0x2c4005u, 0x2c400au, logic::kNoiseVecTarget);
    }
    void sse_time_base(std::uint32_t ticks, std::uint32_t tick_dt) {
        this->s.xmm[0] = _mm_set_ss(std::bit_cast<float>(tick_dt));
        this->s.xmm[1] = _mm_cvtsi32_ss(this->s.xmm[1], static_cast<std::int32_t>(ticks));
        this->s.xmm[1] = _mm_mul_ss(this->s.xmm[1], this->s.xmm[0]);
    }
    std::uint32_t sse_phase_and_push(std::uint32_t c1, std::uint32_t dt_a) {
        this->s.xmm[0] = _mm_set_ss(std::bit_cast<float>(c1));
        this->s.xmm[0] = _mm_mul_ss(this->s.xmm[0], _mm_set_ss(std::bit_cast<float>(dt_a)));
        this->push(0x2c402eu, this->gp[ecx]);
        this->s.xmm[1] = _mm_add_ss(this->s.xmm[1], this->s.xmm[0]);
        this->gp[eax] = 0xau;
        return std::bit_cast<std::uint32_t>(_mm_cvtss_f32(this->s.xmm[1]));
    }
    void call_noise_scalar() {
        this->call_routed(child, 0x2c403du, 0x2c4042u, logic::kNoiseScalarTarget);
    }
    void sse_scale_noise_and_curves(std::uint32_t half, std::uint32_t dt_b, std::uint32_t ny, std::uint32_t nz, std::uint32_t c0, std::uint32_t c2) {
        this->s.xmm[0] = _mm_sub_ss(this->s.xmm[0], _mm_set_ss(std::bit_cast<float>(half)));
        this->s.xmm[0] = _mm_mul_ss(this->s.xmm[0], _mm_set_ss(std::bit_cast<float>(dt_b)));
        this->s.xmm[2] = _mm_set_ss(std::bit_cast<float>(ny));
        this->s.xmm[3] = _mm_set_ss(std::bit_cast<float>(nz));
        this->s.xmm[1] = this->s.xmm[0];
        this->s.xmm[0] = _mm_mul_ss(this->s.xmm[0], _mm_set_ss(std::bit_cast<float>(c0)));
        this->s.xmm[1] = _mm_mul_ss(this->s.xmm[1], _mm_set_ss(std::bit_cast<float>(c2)));
    }
    std::uint32_t sse_add_spin(std::uint32_t spin) {
        this->s.xmm[1] = _mm_add_ss(this->s.xmm[1], _mm_set_ss(std::bit_cast<float>(spin)));
        return std::bit_cast<std::uint32_t>(_mm_cvtss_f32(this->s.xmm[1]));
    }
    void sse_scale_vel_delta(std::uint32_t nx) {
        this->s.xmm[1] = this->s.xmm[0];
        this->s.xmm[1] = _mm_mul_ss(this->s.xmm[1], _mm_set_ss(std::bit_cast<float>(nx)));
        this->s.xmm[2] = _mm_mul_ss(this->s.xmm[2], this->s.xmm[0]);
        this->s.xmm[3] = _mm_mul_ss(this->s.xmm[3], this->s.xmm[0]);
    }
    std::uint32_t sse_add_vel(std::uint32_t v, unsigned delta_reg) {
        this->s.xmm[0] = _mm_set_ss(std::bit_cast<float>(v));
        this->s.xmm[0] = _mm_add_ss(this->s.xmm[0], this->s.xmm[delta_reg]);
        return this->xmm0_bits();
    }
    void finish() {
        this->gp[edi] = this->pop(0x2c40beu);
        this->gp[esi] = this->pop(0x2c40bfu);
        this->gp[ebp] = this->pop(0x2c40c0u);
        this->gp[ebx] = this->pop(0x2c40c1u);
        this->gp[esp] = this->flags.plus(this->gp[esp], logic::kFrameSize, 4);
        this->ret(0x2c40c5u, 16u);
        this->publish(0x2c40c5u);
    }
    void run() {
        Memory<Adapter> memory{*this};
        this->reached(unsigned(logic::effect_particle_frame_apply_particle_turbulence_forces::run(memory, *this)));
    }
};

template<class State, class Reference, class Child>
bool bridge(State &s, Reference reference, Child child) {
    return run_owner(s, 0x2c3e30u, 0x2c40c5u, reference_mode(), verify_mode(), coverage(), summary(), reference,
        [&](State &v, std::uint32_t *c, Trace<State> *t) { return Adapter<State, Child>(v, c, t, child); });
}
} // namespace halo2::native_effect_particle_frame_apply_particle_turbulence_forces_detail
