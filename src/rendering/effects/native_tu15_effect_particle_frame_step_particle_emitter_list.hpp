#pragma once
// Boundary adapter for stepping active particles in an emitter list and updating bounds, 250450.
#include "rendering/effects/native_tu15_effect_particle_frame_step_particle_emitter_list_systems.hpp"
#include "gameplay/native_tu15_small_queries_common.hpp"
#include <bit>

namespace halo2::native_effect_particle_frame_step_particle_emitter_list_detail {
using native_object_tick_detail::Trace;
inline void set_low_word(std::uint32_t &reg, std::uint32_t value) { reg = (reg & 0xffff0000u) | (value & 0xffffu); }
using namespace native_object_tick_detail::boundary;
using native_small_queries_detail::flag;
using native_small_queries_detail::VerifySummary;
using native_small_queries_detail::run_owner;
namespace logic = halo2::native_effect_particle_frame_step_particle_emitter_list;
using Access = logic::effect_particle_frame_step_particle_emitter_list::Access;
using Outcome = logic::effect_particle_frame_step_particle_emitter_list::Outcome;

inline bool reference_mode() { static const bool v = flag("HALO2_REFERENCE_EFFECT_PARTICLE_FRAME_STEP_PARTICLE_EMITTER_LIST"); return v; }
inline bool verify_mode() { static const bool v = flag("HALO2_VERIFY_EFFECT_PARTICLE_FRAME_STEP_PARTICLE_EMITTER_LIST"); return v; }
enum Branch : unsigned { emitter_inactive, empty_list, stepped_alive, expired_removed, branch_count };
static_assert(unsigned(Outcome::expired_removed) + 1u == Branch::branch_count);
inline std::atomic<std::uint64_t> &coverage() { static std::atomic<std::uint64_t> v{0}; return v; }
inline VerifySummary &summary() { static VerifySummary v{"Effect particle frame step_particle_emitter_list"}; return v; }

inline constexpr std::uint32_t sites[]{
    0x250450u, 0x25045bu, 0x250461u, 0x25046fu, 0x250473u, 0x250479u,
    0x250481u, 0x250485u, 0x25048du, 0x250493u, 0x2504a0u,
    0x2504aau, 0x2504afu, 0x2504b5u, 0x2504bdu,
    0x2504cbu, 0x2504d0u, 0x2504d5u, 0x2504dbu, 0x2504eeu, 0x2504f1u, 0x2504f6u, 0x2504fdu, 0x250505u, 0x250509u,
    0x250510u, 0x25051au, 0x25051fu, 0x250525u, 0x25052fu, 0x25053cu,
    0x250543u, 0x250547u, 0x25054cu, 0x250550u, 0x250555u, 0x25055eu, 0x250564u,
    0x250570u, 0x250570u, 0x250574u,
    0x250578u, 0x250584u, 0x250592u, 0x250597u, 0x25059cu, 0x2505beu, 0x2505cau,
    0x2505d0u, 0x2505d9u, 0x2505deu, 0x2505e3u, 0x2505ecu, 0x2505f1u, 0x2505f6u, 0x2505ffu, 0x250604u,
    0x250609u, 0x250617u, 0x25061cu, 0x250620u,
    0x25062eu, 0x250630u, 0x250637u, 0x250637u,
    0x25063bu,
    0x250644u, 0x250649u, 0x25064du, 0x250653u, 0x25065au, 0x25065fu,
    0x250664u, 0x250669u, 0x25066fu, 0x250676u, 0x25067bu,
    0x250680u, 0x250685u, 0x25068bu, 0x250692u, 0x250697u,
    0x25069cu, 0x2506a1u, 0x2506a9u, 0x2506aeu,
    0x2506b3u, 0x2506b8u, 0x2506c0u, 0x2506c5u,
    0x2506cau, 0x2506cfu, 0x2506d5u, 0x2506dcu, 0x2506e1u,
    0x2506e8u, 0x2506edu, 0x2506f8u, 0x250705u, 0x250712u, 0x250716u, 0x25071bu, 0x25071fu, 0x250723u,
    0x250726u, 0x25072du,
    0x250738u, 0x250740u, 0x250744u, 0x25074cu, 0x250751u, 0x25075cu, 0x250760u,
    0x250766u, 0x25076eu, 0x250772u, 0x250772u,
};
static_assert(sizeof(sites) / sizeof(sites[0]) == unsigned(Access::post_em_flags_w) + 1u);

template<class State, class Child>
struct Adapter : Port<State> {
    Child &child;
    Adapter(State &s, std::uint32_t *c, Trace<State> *t, Child &ch) : Port<State>(s, c, t, {}), child(ch) {}
    std::uint32_t instruction(Access a, std::uint32_t) const { return sites[unsigned(a)]; }
    void loaded(Access a, std::uint32_t, std::uint32_t v) {
        switch (a) {
        case Access::holder_tag_r:
        case Access::arg2_def_r:
        case Access::list_holder_arg_r:
        case Access::particles_tbl_r:
        case Access::p_next_r:
        case Access::sys_arg_r:
        case Access::dead_holder_r:
        case Access::dead_em_arg_r:
        case Access::dead_prev_r:
        case Access::dead_holder_head_r:
        case Access::post_first_r:
        case Access::post_em_arg_r: this->gp[eax] = v; break;
        case Access::emitter_flags_r:
        case Access::em_flags_loop_r:
        case Access::post_any_expired_r: set_low_byte(this->gp[eax], v); break;
        case Access::p_flags_step_r: set_low_word(this->gp[eax], v); break;
        case Access::bounds_arg_r: this->gp[ebp] = v; break;
        case Access::tag_instances_r:
        case Access::iface_reload_r:
        case Access::dead_next_prev_r:
        case Access::post_holder_r:
        case Access::post_dt_r:
        case Access::post_sys_r: this->gp[ecx] = v; break;
        case Access::tag_def_r:
        case Access::def_iface_id_r:
        case Access::emitter_state_arg_r:
        case Access::def_alt_arg_r:
        case Access::vtable_ptr_r:
        case Access::dead_tbl_r:
        case Access::dead_next_head_r:
        case Access::loop_em_arg_r:
        case Access::post_def_r: this->gp[edx] = v; break;
        case Access::first_particle_r:
        case Access::loop_next_r:
        case Access::post_tag_def_r: this->gp[edi] = v; break;
        default: break;
        }
    }
    void stored(Access, std::uint32_t, std::uint32_t) {}
    std::uint32_t sp_off(std::uint32_t disp) const { return this->gp[esp] + disp; }
    std::uint32_t eax_reg() const { return this->gp[eax]; }
    std::uint32_t ecx_reg() const { return this->gp[ecx]; }
    std::uint32_t edx_reg() const { return this->gp[edx]; }
    std::uint32_t bounds_ptr() const { return this->gp[ebp]; }
    std::uint8_t bl_byte() const { return static_cast<std::uint8_t>(this->gp[ebx] & 0xffu); }
    bool last_zf() const { return this->flags.zf; }
    void alloc_and_push_ebx_ebp(std::uint32_t tag_h) {
        this->gp[esp] = this->flags.minus(this->gp[esp], logic::kFrameSize, 4);
        this->flags.minus(tag_h, logic::kInvalidHandle, 4);
        this->push(0x250459u, this->gp[ebx]);
        this->push(0x25045au, this->gp[ebp]);
    }
    std::uint32_t scale_tag_handle(std::uint32_t tag_h) {
        this->gp[eax] = this->flags.logic(tag_h & 0xffffu, 4);
        this->gp[eax] = this->flags.shift(this->gp[eax], 4u, 4);
        return this->gp[eax];
    }
    std::uint32_t call_resolve_interface() {
        this->call_routed(child, 0x250488u, 0x25048du, logic::kResolveInterfaceTarget);
        return this->gp[eax];
    }
    void set_ecx_iface(std::uint32_t iface) { this->gp[ecx] = iface; }
    bool test_emitter_active(std::uint8_t em_flags) {
        set_low_byte(this->gp[eax], this->flags.right(em_flags, 3u, 1, false));
        this->gp[ebx] = 1u;
        this->flags.logic((this->gp[ebx] & 0xffu) & (this->gp[eax] & 0xffu), 1);
        return !this->flags.zf;
    }
    void push_edi() { this->push(0x2504aeu, this->gp[edi]); }
    bool check_first_particle(std::uint32_t cur_h) {
        this->flags.minus(cur_h, logic::kInvalidHandle, 4);
        return !this->flags.zf;
    }
    void push_esi() { this->push(0x2504c8u, this->gp[esi]); }
    std::uint32_t load_dt_one_and_scale(std::uint32_t dt, std::uint32_t one, std::uint32_t cur_h) {
        this->s.xmm[3] = _mm_set_ss(std::bit_cast<float>(dt));
        this->s.xmm[1] = _mm_set_ss(std::bit_cast<float>(one));
        this->gp[esi] = cur_h;
        this->gp[esi] = this->flags.logic(this->gp[esi] & 0xffffu, 4);
        this->gp[esi] = this->flags.shift(this->gp[esi], 6u, 4);
        return this->gp[esi];
    }
    std::uint32_t add_particle_base(std::uint32_t poff, std::uint32_t pdata) {
        this->gp[esi] = this->flags.plus(poff, pdata, 4);
        return this->gp[esi];
    }
    std::uint32_t sse_advance_age(std::uint32_t rate, std::uint32_t old_age) {
        this->s.xmm[0] = _mm_set_ss(std::bit_cast<float>(rate));
        this->s.xmm[0] = _mm_mul_ss(this->s.xmm[0], this->s.xmm[3]);
        this->s.xmm[0] = _mm_add_ss(this->s.xmm[0], _mm_set_ss(std::bit_cast<float>(old_age)));
        return std::bit_cast<std::uint32_t>(_mm_cvtss_f32(this->s.xmm[0]));
    }
    bool compare_age_gt_one() {
        this->flags.scalar_compare(this->s.xmm[0], this->s.xmm[1], false);
        return !(this->flags.cf || this->flags.zf);
    }
    bool test_bit6(std::uint8_t b) {
        set_low_byte(this->gp[eax], this->flags.right(b, 6u, 1, false));
        this->flags.logic((this->gp[ebx] & 0xffu) & (this->gp[eax] & 0xffu), 1);
        return !this->flags.zf;
    }
    bool test_bit0(std::uint8_t b) {
        this->flags.logic(b & (this->gp[ebx] & 0xffu), 1);
        return !this->flags.zf;
    }
    bool compare_gt(std::uint32_t a, std::uint32_t b) {
        this->s.xmm[2] = _mm_set_ss(std::bit_cast<float>(a));
        this->flags.scalar_compare(this->s.xmm[2], _mm_set_ss(std::bit_cast<float>(b)), false);
        return !(this->flags.cf || this->flags.zf);
    }
    void sse_trunc_to_eax(std::uint32_t rel) {
        this->s.xmm[0] = _mm_set_ss(std::bit_cast<float>(rel));
        this->gp[eax] = std::uint32_t(_mm_cvttss_si32(this->s.xmm[0]));
    }
    std::uint32_t sse_wrap_age(std::uint32_t cur_a) {
        this->s.xmm[2] = _mm_set_ss(std::bit_cast<float>(cur_a));
        this->s.xmm[0] = _mm_cvtsi32_ss(this->s.xmm[0], static_cast<std::int32_t>(this->gp[eax]));
        this->s.xmm[2] = _mm_sub_ss(this->s.xmm[2], this->s.xmm[0]);
        return std::bit_cast<std::uint32_t>(_mm_cvtss_f32(this->s.xmm[2]));
    }
    std::uint16_t or_flag_bx(std::uint16_t pf) {
        return static_cast<std::uint16_t>(this->flags.logic(pf | (this->gp[ebx] & 0xffffu), 2));
    }
    bool test_low_byte_9(std::uint16_t pf) {
        this->flags.logic((pf & 0xffu) & 0x9u, 1);
        return this->flags.zf;
    }
    bool compare_one_ge(std::uint32_t age) {
        this->flags.scalar_compare(this->s.xmm[1], _mm_set_ss(std::bit_cast<float>(age)), false);
        return !this->flags.cf;
    }
    bool test_low_byte_10(std::uint16_t pf) {
        this->flags.logic((pf & 0xffu) & 0x10u, 1);
        return !this->flags.zf;
    }
    bool sse_vel_sq_le(std::uint32_t vx, std::uint32_t vy, std::uint32_t vz, std::uint32_t mvs) {
        this->s.xmm[2] = _mm_set_ss(std::bit_cast<float>(vx));
        this->s.xmm[1] = _mm_set_ss(std::bit_cast<float>(vy));
        this->s.xmm[0] = _mm_set_ss(std::bit_cast<float>(vz));
        this->s.xmm[4] = _mm_mul_ss(this->s.xmm[2], this->s.xmm[2]);
        this->s.xmm[2] = _mm_mul_ss(this->s.xmm[1], this->s.xmm[1]);
        this->s.xmm[1] = this->s.xmm[0];
        this->s.xmm[4] = _mm_add_ss(this->s.xmm[4], this->s.xmm[2]);
        this->s.xmm[1] = _mm_mul_ss(this->s.xmm[1], this->s.xmm[0]);
        this->s.xmm[4] = _mm_add_ss(this->s.xmm[4], this->s.xmm[1]);
        this->flags.scalar_compare(this->s.xmm[4], _mm_set_ss(std::bit_cast<float>(mvs)), false);
        return this->flags.cf || this->flags.zf;
    }
    std::uint16_t or_eax_8() {
        this->gp[eax] = this->flags.logic(this->gp[eax] | 0x8u, 4);
        return static_cast<std::uint16_t>(this->gp[eax] & 0xffffu);
    }
    std::uint32_t sse_fma_dt(std::uint32_t rate, std::uint32_t cur) {
        this->s.xmm[0] = _mm_set_ss(std::bit_cast<float>(rate));
        this->s.xmm[0] = _mm_mul_ss(this->s.xmm[0], this->s.xmm[3]);
        this->s.xmm[0] = _mm_add_ss(this->s.xmm[0], _mm_set_ss(std::bit_cast<float>(cur)));
        return std::bit_cast<std::uint32_t>(_mm_cvtss_f32(this->s.xmm[0]));
    }
    std::uint16_t and_eax_ffef() {
        this->gp[eax] = this->flags.logic(this->gp[eax] & 0xffefu, 4);
        return static_cast<std::uint16_t>(this->gp[eax] & 0xffffu);
    }
    bool test_bit3_shifted() {
        set_low_byte(this->gp[eax], this->flags.right(this->gp[eax] & 0xffu, 3u, 1, false));
        this->flags.logic((this->gp[ebx] & 0xffu) & (this->gp[eax] & 0xffu), 1);
        return !this->flags.zf;
    }
    bool call_vtable_expire(std::uint32_t target) {
        this->call_routed(child, 0x250630u, 0x250633u, target);
        const std::uint32_t al = this->gp[eax] & 0xffu;
        this->flags.logic(al & al, 1);
        return !this->flags.zf;
    }
    bool is_particle_alive(std::uint8_t b) {
        this->flags.logic(b & (this->gp[ebx] & 0xffu), 1);
        return this->flags.zf;
    }
    bool compare_gt_xmm0(std::uint32_t a, std::uint32_t b) {
        this->s.xmm[0] = _mm_set_ss(std::bit_cast<float>(a));
        this->flags.scalar_compare(this->s.xmm[0], _mm_set_ss(std::bit_cast<float>(b)), false);
        return !(this->flags.cf || this->flags.zf);
    }
    void set_xmm0(std::uint32_t bits) { this->s.xmm[0] = _mm_set_ss(std::bit_cast<float>(bits)); }
    void push_holder(std::uint32_t h_arg) { this->push(0x2506ecu, h_arg); }
    void call_on_expire() {
        this->gp[ebx] = this->gp[esi];
        this->call_routed(child, 0x2506f3u, 0x2506f8u, logic::kOnParticleExpireTarget);
    }
    void call_free_particle() {
        this->gp[eax] = this->gp[edi];
        this->call_routed(child, 0x250700u, 0x250705u, logic::kFreeParticleDatumTarget);
    }
    bool test_prev_and_set_bx1(std::uint32_t prev) {
        this->flags.logic(prev & prev, 4);
        this->gp[ebx] = 1u;
        return !this->flags.zf;
    }
    bool check_loop_next(std::uint32_t cur_h) {
        this->flags.minus(cur_h, logic::kInvalidHandle, 4);
        return !this->flags.zf;
    }
    void pop_esi() { this->gp[esi] = this->pop(0x250737u); }
    bool test_reg(std::uint32_t v) {
        this->flags.logic(v & v, 4);
        return !this->flags.zf;
    }
    bool is_invalid_handle(std::uint32_t h) {
        this->flags.minus(h, logic::kInvalidHandle, 4);
        return this->flags.zf;
    }
    void push_dt(std::uint32_t dt) { this->push(0x250750u, dt); }
    void call_post_step_forces(std::uint32_t psys) {
        this->push(0x250755u, psys);
        this->push(0x250756u, this->gp[edx]);
        this->call_routed(child, 0x250757u, 0x25075cu, logic::kPostStepForcesTarget);
    }
    bool test_def_flag_and_pop_edi(std::uint8_t pflag) {
        this->flags.logic(pflag & (this->gp[ebx] & 0xffu), 1);
        this->gp[edi] = this->pop(0x250763u);
        return !this->flags.zf;
    }
    bool test_byte_al(std::uint8_t b) {
        this->flags.logic(b & b, 1);
        return !this->flags.zf;
    }
    std::uint8_t clear_bit3_byte(std::uint8_t ef) {
        return static_cast<std::uint8_t>(this->flags.logic(ef & 0xf7u, 1));
    }
    void finish() {
        this->gp[ebp] = this->pop(0x250776u);
        this->gp[ebx] = this->pop(0x250777u);
        this->gp[esp] = this->flags.plus(this->gp[esp], logic::kFrameSize, 4);
        this->ret(0x25077bu, 24u);
        this->publish(0x25077bu);
    }
    void run() {
        Memory<Adapter> memory{*this};
        this->reached(unsigned(logic::effect_particle_frame_step_particle_emitter_list::run(memory, *this)));
    }
};

template<class State, class Reference, class Child>
bool bridge(State &s, Reference reference, Child child) {
    return run_owner(s, 0x250450u, 0x25077bu, reference_mode(), verify_mode(), coverage(), summary(), reference,
        [&](State &v, std::uint32_t *c, Trace<State> *t) { return Adapter<State, Child>(v, c, t, child); });
}
} // namespace halo2::native_effect_particle_frame_step_particle_emitter_list_detail
