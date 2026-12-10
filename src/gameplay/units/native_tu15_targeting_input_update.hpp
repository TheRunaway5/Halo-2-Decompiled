#pragma once
// Boundary adapter for player targeting input & aim-assist lead update, 1AD4F0
// (native_tu15_targeting_input_update_systems.hpp).
// ABI: EAX = user_index, EBX = TargetingResultLayout*, stdcall (TargetingLeadLayout*) -> void (RET 4).
// Direct call: 1AF490 (x2); dispatches 158290, CDBB0, 1ADC90, BCF70, CDCF0, 1ADF60.
// HALO2_REFERENCE_TARGETING_INPUT_UPDATE=1 restores the translated body.
// HALO2_VERIFY_TARGETING_INPUT_UPDATE=1 records the native run and replays
// the unmodified translated body against it.
#include "gameplay/native_tu15_small_queries_common.hpp"
#include "gameplay/units/native_tu15_targeting_input_update_systems.hpp"
#include "physics/runtime/native_tu15_matrix_leaves.hpp"
#include "physics/runtime/native_tu15_world_leaves.hpp"
#include "physics/runtime/physics_solver_internal.hpp"
#include <bit>
#include <stdexcept>
#include <xmmintrin.h>

namespace halo2::native_targeting_input_update_detail {
using native_object_tick_detail::Trace;
using native_object_tick_detail::sx8;
using native_object_tick_detail::sx16;
using namespace native_object_tick_detail::boundary;
using native_small_queries_detail::flag;
using native_small_queries_detail::VerifySummary;
using native_small_queries_detail::run_owner;
using native_tu15_leaves::ordered_mul_ss;
using native_world_leaves_detail::ordered_add_ss;
namespace logic = halo2::native_targeting_input_update;
using Access = logic::targeting_input_update::Access;
using Outcome = logic::targeting_input_update::Outcome;

inline bool reference_mode() { static const bool v = flag("HALO2_REFERENCE_TARGETING_INPUT_UPDATE"); return v; }
inline bool verify_mode() { static const bool v = flag("HALO2_VERIFY_TARGETING_INPUT_UPDATE"); return v; }
enum Branch : unsigned {
    unsupported_camera_mode,
    aim_params_unavailable,
    no_aim_target_acquired,
    lead_degenerate_zero,
    lead_computed_non_unit_target,
    lead_computed_unit_target,
    invalid_user_no_camera_adjust,
    branch_count,
};
static_assert(unsigned(Outcome::invalid_user_no_camera_adjust) == Branch::invalid_user_no_camera_adjust);
inline std::atomic<std::uint64_t> &coverage() { static std::atomic<std::uint64_t> v{0}; return v; }
inline VerifySummary &summary() { static VerifySummary v{"Targeting input update"}; return v; }

inline __m128 scalar(std::uint32_t bits) { return _mm_set_ss(std::bit_cast<float>(bits)); }
inline std::uint32_t bits(__m128 v) { return std::bit_cast<std::uint32_t>(_mm_cvtss_f32(v)); }

inline long double x87_fcos(long double x, std::uint16_t &status) {
#if (defined(__i386__) || defined(__x86_64__)) && !defined(_MSC_VER)
    long double result;
    asm volatile("fcos\n\tfnstsw %1" : "=t"(result), "=m"(status) : "0"(x));
    return result;
#else
    throw std::runtime_error("Required TU1.5 FCOS backend unavailable");
#endif
}

inline long double x87_fsin(long double x, std::uint16_t &status) {
#if (defined(__i386__) || defined(__x86_64__)) && !defined(_MSC_VER)
    long double result;
    asm volatile("fsin\n\tfnstsw %1" : "=t"(result), "=m"(status) : "0"(x));
    return result;
#else
    throw std::runtime_error("Required TU1.5 FSIN backend unavailable");
#endif
}

inline std::uint32_t x87_single_spill(long double x, std::uint16_t &status) {
#if (defined(__i386__) || defined(__x86_64__)) && !defined(_MSC_VER)
    float result;
    std::uint16_t actual;
    asm volatile("fldt %2\n\tfstps %0\n\tfnstsw %1" : "=m"(result), "=m"(actual) : "m"(x) : "st");
    status = (status & ~0x200u) | (actual & 0x200u);
    return std::bit_cast<std::uint32_t>(result);
#else
    throw std::runtime_error("Required TU1.5 FSTP32 backend unavailable");
#endif
}

inline constexpr std::uint32_t sites[]{
    0x1ad4ffu, 0x1ad50bu, 0x1ad50du, 0x1ad510u, 0x1ad519u, 0x1ad51eu, 0x1ad523u, 0x1ad525u,
    0x1ad528u, 0x1ad52bu, 0x1ad541u, 0x1ad546u, 0x1ad54au, 0x1ad550u, 0x1ad560u, 0x1ad564u,
    0x1ad575u, 0x1ad582u, 0x1ad5a5u, 0x1ad5ceu, 0x1ad5d4u, 0x1ad5d8u, 0x1ad5e4u, 0x1ad5eeu,
    0x1ad5f4u, 0x1ad602u, 0x1ad60au, 0x1ad60eu, 0x1ad614u, 0x1ad61au, 0x1ad61fu, 0x1ad623u,
    0x1ad635u, 0x1ad639u, 0x1ad664u, 0x1ad66du, 0x1ad675u, 0x1ad67au, 0x1ad683u, 0x1ad688u,
    0x1ad692u, 0x1ad69bu, 0x1ad6a6u, 0x1ad6abu, 0x1ad6b5u, 0x1ad6c4u, 0x1ad6cau, 0x1ad6d0u,
    0x1ad6d6u, 0x1ad6dcu, 0x1ad6e2u, 0x1ad6e8u, 0x1ad6eeu, 0x1ad6f4u, 0x1ad70cu, 0x1ad713u,
    0x1ad719u, 0x1ad71fu, 0x1ad727u, 0x1ad73du, 0x1ad744u, 0x1ad74au, 0x1ad74eu, 0x1ad752u,
    0x1ad756u, 0x1ad75eu, 0x1ad764u, 0x1ad768u, 0x1ad76cu, 0x1ad772u, 0x1ad77cu, 0x1ad780u,
    0x1ad785u, 0x1ad78fu, 0x1ad799u, 0x1ad7a1u, 0x1ad7a5u, 0x1ad7a7u, 0x1ad7aau, 0x1ad7b1u,
    0x1ad7bfu, 0x1ad7c5u, 0x1ad7d4u, 0x1ad7d7u, 0x1ad7ddu,
};
static_assert(sizeof(sites) / sizeof(sites[0]) == unsigned(Access::result_plr_commit_write) + 1u);

template<class State, class Dispatch, class CallVel, bool PublishInstructions = false>
struct Adapter : Port<State, PublishInstructions> {
    Dispatch dispatch_child;
    CallVel call_vel;
    Adapter(State &s, std::uint32_t *c, Trace<State> *t, Dispatch dc, CallVel cv)
        : Port<State, PublishInstructions>(s, c, t, {}), dispatch_child(dc), call_vel(cv) {}

    std::uint32_t instruction(Access a, std::uint32_t) const { return sites[unsigned(a)]; }
    std::uint32_t esp_off(std::uint32_t off) const { return this->gp[esp] + off; }
    std::uint32_t ebx_val() const { return this->gp[ebx]; }
    std::uint32_t xmm0_bits() const { return bits(this->s.xmm[0]); }
    std::uint32_t xmm1_bits() const { return bits(this->s.xmm[1]); }
    std::uint32_t xmm3_bits() const { return bits(this->s.xmm[3]); }
    std::uint32_t xmm4_bits() const { return bits(this->s.xmm[4]); }

    void dispatch_at(std::uint32_t target, std::uint32_t site, std::uint32_t ret_pc) {
        this->push(site, ret_pc);
        this->enter(target, [&](State &st) { dispatch_child(st, target, site, false); });
    }

    std::uint32_t prologue_and_call_camera_mode() {
        auto &gp = this->gp;
        this->at(0x1ad4f0u);
        gp[esp] = this->flags.minus(gp[esp], logic::stack_frame_bytes, 4);
        this->push(0x1ad4f6u, gp[esi]);
        this->push(0x1ad4f7u, gp[edi]);
        this->at(0x1ad4f8u);
        gp[edi] = gp[eax];
        dispatch_at(logic::camera_mode_target, 0x1ad4fau, 0x1ad4ffu);
        return gp[edi];
    }

    void zero_xmm0_ecx_and_init_esi() {
        this->at(0x1ad506u);
        this->s.xmm[0] = _mm_xor_ps(this->s.xmm[0], this->s.xmm[0]);
        this->at(0x1ad509u);
        this->gp[ecx] = this->flags.logic(0, 4);
    }

    bool set_esi_neg1_and_test_cam_mode() {
        this->at(0x1ad513u);
        this->gp[esi] = this->flags.logic(this->gp[esi] | logic::invalid_datum, 4);
        this->at(0x1ad516u);
        this->flags.logic((this->gp[eax] & 0xffffu) & (this->gp[eax] & 0xffffu), 2);
        return this->flags.zf;
    }

    void branch_on_initial_camera_mode() { this->at(0x1ad52fu); }

    bool is_cam_mode_one() {
        this->at(0x1ad531u);
        this->flags.minus(this->gp[eax] & 0xffffu, 1u, 2);
        this->at(0x1ad535u);
        return this->flags.zf;
    }

    void finish_early_no_ebp() {
        auto &gp = this->gp;
        gp[edi] = this->pop(0x1ad7e1u);
        gp[esi] = this->pop(0x1ad7e2u);
        this->at(0x1ad7e3u);
        gp[esp] = this->flags.plus(gp[esp], logic::stack_frame_bytes, 4);
        this->ret(0x1ad7e9u, logic::stack_cleanup_bytes);
        this->publish(0x1ad7e9u);
    }

    bool check_user_valid_a(std::uint32_t user_idx) {
        this->at(0x1ad53bu);
        this->flags.minus(user_idx, this->gp[esi], 4);
        this->at(0x1ad53du);
        this->gp[eax] = this->gp[esi];
        this->at(0x1ad53fu);
        return !this->flags.zf;
    }

    std::uint32_t compute_player_rec(std::uint32_t datum, std::uint32_t pdat) {
        auto &gp = this->gp;
        this->at(0x1ad553u);
        gp[eax] = this->flags.logic(datum & 0xffffu, 4);
        this->at(0x1ad558u);
        gp[eax] = this->flags.product(gp[eax], logic::player_record_stride);
        this->at(0x1ad55eu);
        gp[eax] = this->flags.plus(gp[eax], pdat, 4);
        return gp[eax];
    }

    std::uint32_t push_ebp_and_call_unit_weapon() {
        this->push(0x1ad567u, this->gp[ebp]);
        dispatch_at(logic::unit_weapon_target, 0x1ad568u, 0x1ad56du);
        return this->gp[eax];
    }

    bool check_user_valid_b(std::uint32_t user_idx) {
        this->at(0x1ad56du);
        this->flags.minus(user_idx, this->gp[esi], 4);
        this->at(0x1ad56fu);
        this->gp[ebp] = this->gp[eax];
        this->at(0x1ad571u);
        this->gp[eax] = this->gp[esi];
        this->at(0x1ad573u);
        return !this->flags.zf;
    }

    std::uint32_t mul_control_stride(std::uint32_t user_idx) {
        this->at(0x1ad57au);
        this->gp[edx] = user_idx;
        this->at(0x1ad57cu);
        this->gp[edx] = this->flags.product(this->gp[edx], logic::control_slot_stride);
        return this->gp[edx];
    }

    std::uint32_t sign_extend_ctrl_slot(std::uint32_t v) {
        this->gp[eax] = sx16(v);
        return this->gp[eax];
    }

    bool call_aim_params(std::uint32_t ctrl_slot, std::uint32_t weapon_datum) {
        this->push(0x1ad587u, ctrl_slot);
        this->at(0x1ad588u);
        this->gp[esi] = this->gp[esp] + 0xa4u;
        this->at(0x1ad58fu);
        this->gp[ecx] = weapon_datum;
        dispatch_at(logic::aim_params_target, 0x1ad591u, 0x1ad596u);
        this->at(0x1ad596u);
        this->flags.logic(this->gp[eax], 1);
        this->at(0x1ad598u);
        return !this->flags.zf;
    }

    bool zero_esi_and_check_user_valid(std::uint32_t user_idx) {
        this->at(0x1ad59eu);
        this->gp[esi] = this->flags.logic(0, 4);
        this->at(0x1ad5a0u);
        this->flags.minus(user_idx, logic::invalid_datum, 4);
        this->at(0x1ad5a3u);
        return !this->flags.zf;
    }

    bool is_camera_flag_valid(std::uint32_t flag_word) {
        this->flags.minus(flag_word & 0xffffu, 0xffffu, 2);
        this->at(0x1ad5adu);
        return !this->flags.zf;
    }

    std::uint32_t compute_camera_ptr(std::uint32_t user_idx) {
        this->at(0x1ad5afu);
        this->gp[esi] = user_idx;
        this->at(0x1ad5b1u);
        this->gp[esi] = this->flags.product(this->gp[esi], logic::camera_slot_stride);
        this->at(0x1ad5b7u);
        this->gp[esi] = this->flags.plus(this->gp[esi], logic::camera_array_base, 4);
        return this->gp[esi];
    }

    std::uint32_t call_root_object(std::uint32_t weapon_datum) {
        this->at(0x1ad5bdu);
        this->gp[eax] = weapon_datum;
        dispatch_at(logic::root_object_target, 0x1ad5bfu, 0x1ad5c4u);
        this->at(0x1ad5c4u);
        this->gp[ebp] = this->gp[eax];
        return this->gp[ebp];
    }

    bool set_eax_neg1_and_check_user_valid(std::uint32_t user_idx) {
        this->at(0x1ad5c6u);
        this->gp[eax] = this->flags.logic(this->gp[eax] | logic::invalid_datum, 4);
        this->at(0x1ad5c9u);
        this->flags.minus(user_idx, logic::invalid_datum, 4);
        this->at(0x1ad5ccu);
        return !this->flags.zf;
    }

    std::uint32_t mul_control_stride_edi(std::uint32_t user_idx) {
        this->at(0x1ad5deu);
        this->gp[edi] = this->flags.product(user_idx, logic::control_slot_stride);
        return this->gp[edi];
    }

    std::uint32_t x87_cos_pitch_and_yaw_ptr(std::uint32_t pitch_bits, std::uint32_t cglob, std::uint32_t coff) {
        auto &fp = this->s.fp;
        fp.push(physics_step_detail::ext(physics_step_detail::f(pitch_bits)));
        fp.status &= ~0x200u;
        this->at(0x1ad5e8u);
        std::uint16_t st;
        fp.st(0) = x87_fcos(fp.st(0), st);
        fp.status = (fp.status & ~0x600u) | (st & 0x600u);
        this->at(0x1ad5eau);
        this->gp[ecx] = cglob + coff + 0x24u;
        return this->gp[ecx];
    }

    void scale_player_datum_b(std::uint32_t datum) {
        this->at(0x1ad5f7u);
        this->gp[eax] = this->flags.logic(datum & 0xffffu, 4);
        this->at(0x1ad5fcu);
        this->gp[eax] = this->flags.product(this->gp[eax], logic::player_record_stride);
    }

    std::uint32_t add_player_rec_b(std::uint32_t pdat) {
        this->at(0x1ad604u);
        this->gp[eax] = this->flags.plus(this->gp[eax], pdat, 4);
        return this->gp[eax];
    }

    void x87_cos_yaw_mul() {
        auto &fp = this->s.fp;
        this->at(0x1ad606u);
        std::uint16_t status;
        fp.st(0) = x87_fcos(fp.st(0), status);
        fp.status = (fp.status & ~0x600u) | (status & 0x600u);
        this->at(0x1ad608u);
        fp.st(0) = physics_step_detail::mul(fp.st(0), fp.st(1));
    }

    void x87_sin_yaw_mul() {
        x87_sine(0x1ad610u);
        this->at(0x1ad612u);
        this->s.fp.st(0) = physics_step_detail::mul(this->s.fp.st(0), this->s.fp.st(1));
    }

    void restore_pitch_for_sine() { x87_pop(0x1ad618u); }
    void x87_sin_pitch() { x87_sine(0x1ad61du); }

    void x87_sine(std::uint32_t pc) {
        auto &fp = this->s.fp;
        this->at(pc);
        std::uint16_t status;
        fp.st(0) = x87_fsin(fp.st(0), status);
        fp.status = (fp.status & ~0x600u) | (status & 0x600u);
    }

    void x87_spill(Access access, std::uint32_t address) {
        const auto pc = instruction(access, address);
        this->at(pc);
        auto &fp = this->s.fp;
        const auto value = x87_single_spill(fp.st(0), fp.status);
        physics_step_detail::w(this->s.memory, this->s.observe, pc, address, 4, value);
        if (this->trace) this->trace->events.push_back({1, pc, address, 4, value});
        fp.pop();
    }

    bool is_datum_valid(std::uint32_t d, Access access) {
        const bool own_unit = access == Access::player_unit_b_read;
        this->at(own_unit ? 0x1ad626u : 0x1ad7acu);
        this->flags.minus(d, logic::invalid_datum, 4);
        this->at(own_unit ? 0x1ad629u : 0x1ad7afu);
        return !this->flags.zf;
    }

    void call_aim_ray_override() {
        this->at(0x1ad62bu);
        this->gp[ecx] = this->gp[esp] + 0x1cu;
        this->push(0x1ad62fu, this->gp[ecx]);
        dispatch_at(logic::aim_ray_override_target, 0x1ad630u, 0x1ad635u);
    }

    bool call_aim_assist_query(std::uint32_t team_raw, std::uint32_t root_obj, std::uint32_t cam_ptr) {
        auto &gp = this->gp;
        const std::uint32_t w = sx8(team_raw) & 0xffffu;
        gp[eax] = (gp[eax] & ~0xffffu) | w;
        this->at(0x1ad641u);
        gp[edx] = gp[esp] + 0x40u;
        this->push(0x1ad645u, gp[edx]);
        this->at(0x1ad646u);
        gp[ecx] = gp[esp] + 0x20u;
        this->at(0x1ad64au);
        gp[edx] = gp[esp] + 0xa4u;
        this->push(0x1ad651u, gp[eax]);
        this->push(0x1ad652u, root_obj);
        this->push(0x1ad653u, gp[ecx]);
        this->push(0x1ad654u, gp[edx]);
        this->at(0x1ad655u);
        gp[ecx] = cam_ptr;
        dispatch_at(logic::aim_assist_query_target, 0x1ad657u, 0x1ad65cu);
        this->at(0x1ad65cu);
        this->flags.logic(gp[eax], 1);
        this->at(0x1ad65eu);
        return !this->flags.zf;
    }

    bool test_b4_bit1(std::uint32_t v) {
        this->flags.logic((v & 0xffu) & 2u, 1);
        return !this->flags.zf;
    }

    void branch_on_assist_scale() { this->at(0x1ad690u); }

    std::uint32_t lea_eax_esp_34() {
        this->at(0x1ad6a2u);
        this->gp[eax] = this->gp[esp] + 0x34u;
        return this->gp[eax];
    }

    void call_biped_vel_player(std::uint32_t out_ptr, std::uint32_t unit_datum) {
        this->push(0x1ad6aeu, out_ptr);
        this->push(0x1ad6afu, unit_datum);
        this->push(0x1ad6b0u, 0x1ad6b5u);
        this->enter(0x1af490u, [&](State &st) { call_vel(st); });
    }

    void call_biped_vel_target(std::uint32_t tgt_obj) {
        this->at(0x1ad6b9u);
        this->gp[edx] = this->gp[esp] + 0x28u;
        this->push(0x1ad6bdu, this->gp[edx]);
        this->push(0x1ad6beu, tgt_obj);
        this->push(0x1ad6bfu, 0x1ad6c4u);
        this->enter(0x1af490u, [&](State &st) { call_vel(st); });
    }

    void sub_vel_z(std::uint32_t pvz) { this->s.xmm[0] = _mm_sub_ss(this->s.xmm[0], scalar(pvz)); }
    void sub_vel_x(std::uint32_t pvx) { this->s.xmm[3] = _mm_sub_ss(this->s.xmm[3], scalar(pvx)); }
    void sub_vel_y(std::uint32_t pvy) { this->s.xmm[4] = _mm_sub_ss(this->s.xmm[4], scalar(pvy)); }

    void compute_horiz_sq() {
        auto &x = this->s.xmm;
        this->at(0x1ad6fau);
        x[1] = x[0];
        this->at(0x1ad6fdu);
        x[5] = x[2];
        this->at(0x1ad700u);
        x[1] = ordered_mul_ss(x[1], x[0]);
        this->at(0x1ad704u);
        x[5] = ordered_mul_ss(x[5], x[2]);
        this->at(0x1ad708u);
        x[1] = ordered_add_ss(x[1], x[5]);
    }

    bool compare_horiz_sq(std::uint32_t eps_bits) {
        this->flags.scalar_compare(this->s.xmm[1], scalar(eps_bits), false);
        return !this->flags.cf && !this->flags.zf;
    }

    void branch_on_horiz_sq() { this->at(0x1ad725u); }

    std::uint32_t compute_yaw_lead_and_sqrt_hsq(std::uint32_t hsq) {
        auto &fp = this->s.fp;
        auto &x = this->s.xmm;
        fp.push(physics_step_detail::ext(physics_step_detail::f(hsq)));
        fp.status &= ~0x200u;
        this->at(0x1ad72bu);
        x[0] = ordered_mul_ss(x[0], x[4]);
        this->at(0x1ad72fu);
        fp.st(0) = physics_solver_detail::root(fp.st(0));
        this->at(0x1ad731u);
        x[2] = ordered_mul_ss(x[2], x[3]);
        this->at(0x1ad735u);
        x[0] = _mm_sub_ss(x[0], x[2]);
        this->at(0x1ad739u);
        x[0] = _mm_div_ss(x[0], x[1]);
        return bits(x[0]);
    }

    void zero_xmm0_after_yaw() { this->at(0x1ad741u); this->s.xmm[0] = _mm_setzero_ps(); }
    void zero_xmm0_degen() { this->at(0x1ad779u); this->s.xmm[0] = _mm_setzero_ps(); }

    void x87_pitch_term_z(std::uint32_t rvz) {
        auto &fp = this->s.fp;
        fp.push(physics_step_detail::ext(physics_step_detail::f(rvz)));
        fp.status &= ~0x200u;
        this->at(0x1ad748u);
        fp.st(0) = physics_step_detail::mul(fp.st(0), fp.st(1));
    }

    void x87_push_float(std::uint32_t b) {
        this->s.fp.push(physics_step_detail::ext(physics_step_detail::f(b)));
        this->s.fp.status &= ~0x200u;
    }

    void x87_mul_float(std::uint32_t b) {
        this->s.fp.st(0) = physics_step_detail::mul(
            this->s.fp.st(0), physics_step_detail::ext(physics_step_detail::f(b)));
    }

    void x87_mul_add_div_h(std::uint32_t rvx) {
        auto &fp = this->s.fp;
        fp.st(0) = physics_step_detail::mul(fp.st(0), physics_step_detail::ext(physics_step_detail::f(rvx)));
        this->at(0x1ad75au);
        fp.st(1) = physics_step_detail::add(fp.st(1), fp.st(0));
        fp.pop();
        this->at(0x1ad75cu);
        fp.st(0) = physics_solver_detail::divide(fp.st(0), fp.st(2));
    }

    void x87_mul_sub_pitch_num(std::uint32_t rdz) {
        auto &fp = this->s.fp;
        fp.st(0) = physics_step_detail::mul(fp.st(0), physics_step_detail::ext(physics_step_detail::f(rdz)));
        this->at(0x1ad762u);
        fp.st(1) = physics_step_detail::sub(fp.st(1), fp.st(0));
        fp.pop();
    }

    void x87_add_div_pitch(std::uint32_t hsq) {
        auto &fp = this->s.fp;
        fp.st(0) = physics_step_detail::add(fp.st(0), physics_step_detail::ext(physics_step_detail::f(hsq)));
        this->at(0x1ad770u);
        fp.st(1) = physics_solver_detail::divide(fp.st(1), fp.st(0));
        fp.pop();
    }

    void x87_pop(std::uint32_t pc) {
        this->at(pc);
        this->s.fp.status &= ~0x200u;
        this->s.fp.pop();
    }

    void finish_pitch_lead() {
        x87_pop(0x1ad775u);
        this->at(0x1ad777u);
    }

    bool xmm1_above_xmm0(Access access) {
        const auto pc = access == Access::result_mag_chk_read ? 0x1ad78au : 0x1ad794u;
        this->at(pc);
        this->flags.scalar_compare(this->s.xmm[1], this->s.xmm[0], false);
        this->at(pc + 3u);
        return !this->flags.cf && !this->flags.zf;
    }

    bool test_nonzero_byte(std::uint32_t v) {
        this->at(0x1ad79du);
        this->flags.logic(v, 1);
        this->at(0x1ad79fu);
        return !this->flags.zf;
    }

    std::uint32_t mask_and_triple(std::uint32_t datum) {
        this->at(0x1ad7b7u);
        this->gp[eax] = this->flags.logic(datum & 0xffffu, 4);
        this->at(0x1ad7bcu);
        this->gp[ecx] = this->gp[eax] + this->gp[eax] * 2u;
        return this->gp[ecx];
    }

    std::uint32_t compute_obj_hdr(std::uint32_t odat, std::uint32_t oidx3) {
        this->at(0x1ad7c2u);
        this->gp[esi] = odat + oidx3 * 4u;
        return this->gp[esi];
    }

    bool is_unit_object_type(std::uint32_t otype) {
        this->at(0x1ad7c8u);
        this->gp[edx] = 1;
        this->at(0x1ad7cdu);
        this->gp[edx] = this->flags.shift(this->gp[edx], otype & 0xffu, 4);
        this->at(0x1ad7cfu);
        this->flags.logic(this->gp[edx] & 3u, 1);
        this->at(0x1ad7d2u);
        return !this->flags.zf;
    }

    void finish_with_ebp() {
        auto &gp = this->gp;
        gp[ebp] = this->pop(0x1ad7e0u);
        gp[edi] = this->pop(0x1ad7e1u);
        gp[esi] = this->pop(0x1ad7e2u);
        this->at(0x1ad7e3u);
        gp[esp] = this->flags.plus(gp[esp], logic::stack_frame_bytes, 4);
        this->ret(0x1ad7e9u, logic::stack_cleanup_bytes);
        this->publish(0x1ad7e9u);
    }

    void loaded(Access a, std::uint32_t, std::uint32_t v) {
        using enum Access;
        if (a == arg_lead_init_read) this->gp[edx] = v;
        else if (a == players_globals_a_read) this->gp[eax] = v;
        else if (a == local_player_datum_a_read) this->gp[eax] = v;
        else if (a == players_array_a_read) this->gp[ecx] = v;
        else if (a == players_data_a_read) this->gp[edx] = v;
        else if (a == player_unit_a_read) this->gp[eax] = v;
        else if (a == control_globals_a_read) this->gp[eax] = v;
        else if (a == players_globals_b_read) this->gp[ecx] = v;
        else if (a == local_player_datum_b_read) this->gp[eax] = v;
        else if (a == control_globals_b_read) this->gp[edx] = v;
        else if (a == players_array_b_read) this->gp[edx] = v;
        else if (a == players_data_b_read) this->gp[edi] = v;
        else if (a == player_unit_b_read) this->gp[eax] = v;
        else if (a == aim_yaw_cos_read || a == aim_yaw_sin_read || a == aim_pitch_sin_read) x87_push_float(v);
        else if (a == local_player_rec_reload) this->gp[edi] = v;
        else if (a == assist_mag_read) this->s.xmm[0] = scalar(v);
        else if (a == assist_auto_read) this->s.xmm[0] = scalar(v);
        else if (a == unit_one_read) this->s.xmm[0] = scalar(v);
        else if (a == assist_scale_read) this->s.xmm[0] = scalar(v);
        else if (a == arg_lead_reload) this->gp[esi] = v;
        else if (a == player_unit_vel_read) this->gp[ecx] = v;
        else if (a == target_obj_datum_read) this->gp[edi] = v;
        else if (a == tgt_vel_z_read) this->s.xmm[0] = scalar(v);
        else if (a == rel_dir_y_read) this->s.xmm[2] = scalar(v);
        else if (a == tgt_vel_x_read) this->s.xmm[3] = scalar(v);
        else if (a == tgt_vel_y_read) this->s.xmm[4] = scalar(v);
        else if (a == rel_dir_x_read) this->s.xmm[0] = scalar(v);
        else if (a == result_mag_chk_read) this->s.xmm[1] = scalar(v);
        else if (a == result_auto_chk_read) this->s.xmm[1] = scalar(v);
        else if (a == assist_lock_flag_read) this->gp[eax] = (this->gp[eax] & ~0xffu) | (v & 0xffu);
        else if (a == assist_part_read) this->gp[eax] = v;
        else if (a == result_obj_check_read) this->gp[eax] = v;
        else if (a == objects_array_read) this->gp[edx] = v;
        else if (a == objects_data_read) this->gp[eax] = v;
        else if (a == target_type_read) this->gp[ecx] = (this->gp[ecx] & ~0xffu) | (v & 0xffu);
        else if (a == target_obj_ptr_read) this->gp[eax] = v;
        else if (a == target_ctrl_player_read) this->gp[ecx] = v;
    }

    void stored(Access, std::uint32_t, std::uint32_t) {}

    void run() {
        Memory<Adapter> memory{*this};
        const auto outcome = logic::targeting_input_update::run(memory, *this);
        this->reached(unsigned(outcome));
    }
};

template<class State, class Dispatch, class CallVel>
void run_native(State &s, Dispatch dispatch_child, CallVel call_vel) {
    Adapter<State, Dispatch, CallVel, true> owner(s, nullptr, nullptr, dispatch_child, call_vel);
    owner.run();
}

template<class State, class Reference, class Dispatch, class CallVel>
bool bridge(State &s, Reference reference, Dispatch dispatch_child, CallVel call_vel) {
    return run_owner(s, 0x1ad4f0u, 0x1ad7e9u, reference_mode(), verify_mode(), coverage(), summary(), reference,
        [&](State &v, std::uint32_t *c, Trace<State> *t) {
            return Adapter<State, Dispatch, CallVel>(v, c, t, dispatch_child, call_vel);
        });
}
} // namespace halo2::native_targeting_input_update_detail
