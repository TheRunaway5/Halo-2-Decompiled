#pragma once
// Thin ABI boundary for native TU1.5 character physics step input setup (1EDE60).
// EAX = unit_sub, ECX = desc_ptr, EDX = havok_handle, EDI = out_state, XMM0 = scale.
// 21 stack arguments (RET 84). Direct child: 1D5970 (RET 4).
// HALO2_REFERENCE_CHARACTER_PHYSICS_INPUT=1 restores the translated body.
// HALO2_VERIFY_CHARACTER_PHYSICS_INPUT=1 verifies native execution against it.
#include "gameplay/native_tu15_small_queries_common.hpp"
#include "physics/runtime/native_tu15_character_physics_input_systems.hpp"
#include "physics/runtime/native_tu15_matrix_leaves.hpp"
#include "physics/runtime/native_tu15_world_leaves.hpp"
#include <atomic>
#include <cmath>
#include <cstdint>
#include <iterator>

namespace halo2::native_character_physics_input_detail {

using native_object_tick_detail::Trace;
using namespace native_object_tick_detail::boundary;
using native_small_queries_detail::flag;
using native_small_queries_detail::run_owner;
using native_small_queries_detail::VerifySummary;
using native_tu15_leaves::ordered_mul_ss;
using native_world_leaves_detail::ordered_add_ss;
namespace logic = halo2::native_character_physics_input;
namespace fp_math = halo2::physics_step_detail;
using Access = logic::Access;
using Kept = logic::Kept;

inline bool reference_mode() {
    static const bool value = flag("HALO2_REFERENCE_CHARACTER_PHYSICS_INPUT");
    return value;
}
inline bool verify_mode() {
    static const bool value = flag("HALO2_VERIFY_CHARACTER_PHYSICS_INPUT");
    return value;
}

inline long double x87_fsin(long double x, std::uint16_t &status) {
    long double result;
    asm volatile("fldt %2\n\tfsin\n\tfnstsw %1\n\tfstpt %0"
        : "=m"(result), "=m"(status) : "m"(x) : "st");
    return result;
}

inline long double x87_fcos(long double x, std::uint16_t &status) {
    long double result;
    asm volatile("fldt %2\n\tfcos\n\tfnstsw %1\n\tfstpt %0"
        : "=m"(result), "=m"(status) : "m"(x) : "st");
    return result;
}

enum Branch : unsigned {
    flag_b1_set,
    flag_b1_clr,
    flag_b2_set,
    flag_b2_clr,
    flag_b3_set,
    flag_b3_clr,
    flag_b4_set,
    flag_b4_clr,
    flag_b6_set,
    flag_b6_clr,
    skip_68_none,
    skip_0_none,
    skip_6_none,
    skip_flag_40,
    ang_below_eps,
    no_clamp_3c,
    no_clamp_38,
    dot_too_small,
    diverged_from_desired,
    not_diverged,
    keep_rotated,
    snap_to_desired,
    branch_count,
};

inline std::atomic<std::uint64_t> &coverage() {
    static std::atomic<std::uint64_t> value{0};
    return value;
}
inline VerifySummary &summary() {
    static VerifySummary value{"Character physics input"};
    return value;
}

inline constexpr std::uint32_t sites[]{
    0x1ede6eu, 0x1ede7au, 0x1ede7du, 0x1ede80u, 0x1ede82u, 0x1ede86u, 0x1ede89u, 0x1ede8cu,
    0x1ede8fu, 0x1ede92u, 0x1ede95u, 0x1ede99u, 0x1ede9eu, 0x1edea1u, 0x1edeaau, 0x1edeb2u,
    0x1edeb6u, 0x1edeb9u, 0x1edebeu, 0x1edec1u, 0x1edec7u, 0x1eded4u, 0x1eded7u, 0x1ededdu,
    0x1edeeau, 0x1edeedu, 0x1edef3u, 0x1edf00u, 0x1edf03u, 0x1edf09u, 0x1edf16u, 0x1edf19u,
    0x1edf2du, 0x1edf30u, 0x1edf36u, 0x1edf3eu, 0x1edf44u, 0x1edf54u, 0x1edf58u, 0x1edf5au,
    0x1edf5cu, 0x1edf5fu, 0x1edf62u, 0x1edf65u, 0x1edf68u, 0x1edf6cu, 0x1edf74u, 0x1edf76u,
    0x1edf79u, 0x1edf7cu, 0x1edf7fu, 0x1edf8au, 0x1edf8eu, 0x1edf90u, 0x1edf92u, 0x1edf95u,
    0x1edf98u, 0x1edf9bu, 0x1edf9eu, 0x1edfa2u, 0x1edfacu, 0x1edfaeu, 0x1edfb1u, 0x1edfb4u,
    0x1edfb7u, 0x1edfbau, 0x1edfbeu, 0x1edfc6u, 0x1edfc8u, 0x1edfcbu, 0x1edfceu, 0x1edfd1u,
    0x1edfd5u, 0x1edfd8u, 0x1edfdau, 0x1edfe8u, 0x1edfeau, 0x1edfedu, 0x1edff0u, 0x1edff3u,
    0x1edff6u, 0x1edffeu, 0x1ee000u, 0x1ee003u, 0x1ee006u, 0x1ee009u, 0x1ee00du, 0x1ee010u,
    0x1ee016u, 0x1ee01cu, 0x1ee024u, 0x1ee026u, 0x1ee029u, 0x1ee02cu, 0x1ee02fu, 0x1ee03au,
    0x1ee03du, 0x1ee045u, 0x1ee049u, 0x1ee057u, 0x1ee05fu, 0x1ee069u, 0x1ee075u, 0x1ee087u,
    0x1ee08bu, 0x1ee092u, 0x1ee09cu, 0x1ee0a4u, 0x1ee0aeu, 0x1ee0b4u, 0x1ee0bcu, 0x1ee0cau,
    0x1ee0d8u, 0x1ee0e4u, 0x1ee0e6u, 0x1ee0eau, 0x1ee0edu, 0x1ee0f1u, 0x1ee0f7u, 0x1ee0fau,
    0x1ee0fdu, 0x1ee103u, 0x1ee10au, 0x1ee110u, 0x1ee119u, 0x1ee121u, 0x1ee12au, 0x1ee130u,
    0x1ee139u, 0x1ee142u, 0x1ee151u, 0x1ee156u, 0x1ee15cu, 0x1ee160u, 0x1ee171u, 0x1ee17au,
    0x1ee18eu, 0x1ee19au, 0x1ee1a2u, 0x1ee1abu, 0x1ee1b9u, 0x1ee1c2u, 0x1ee1c8u, 0x1ee1deu,
    0x1ee1f7u, 0x1ee1fdu, 0x1ee209u, 0x1ee215u, 0x1ee219u, 0x1ee21eu, 0x1ee223u, 0x1ee228u,
    0x1ee231u, 0x1ee235u, 0x1ee23du, 0x1ee244u, 0x1ee250u, 0x1ee255u, 0x1ee25au, 0x1ee25fu,
    0x1ee264u, 0x1ee268u, 0x1ee26du, 0x1ee271u, 0x1ee276u, 0x1ee27bu, 0x1ee285u, 0x1ee28au,
    0x1ee292u, 0x1ee296u, 0x1ee29fu, 0x1ee2abu, 0x1ee2b4u, 0x1ee2c0u, 0x1ee2c8u, 0x1ee2ceu,
    0x1ee2d3u, 0x1ee2d9u, 0x1ee2dfu, 0x1ee2e9u, 0x1ee2f1u, 0x1ee2f8u, 0x1ee300u, 0x1ee305u,
    0x1ee309u, 0x1ee313u, 0x1ee31cu, 0x1ee32du, 0x1ee332u, 0x1ee343u, 0x1ee34cu, 0x1ee351u,
    0x1ee35bu, 0x1ee360u, 0x1ee36au, 0x1ee387u, 0x1ee389u, 0x1ee38cu, 0x1ee38fu, 0x1ee392u,
    0x1ee399u, 0x1ee39cu, 0x1ee39fu, 0x1ee3a9u, 0x1ee3adu, 0x1ee3b1u, 0x1ee3b5u, 0x1ee3b7u,
    0x1ee3bau,
};
static_assert(std::size(sites) == unsigned(Access::count));

inline __m128 scalar(std::uint32_t bits) { return _mm_set_ss(fp_math::f(bits)); }

template<class State, class Direct>
struct Adapter : Port<State> {
    Direct &direct;

    Adapter(State &state, std::uint32_t *cursor, Trace<State> *trace, Direct &dir)
        : Port<State>(state, cursor, trace, {}), direct(dir) {}

    std::uint32_t instruction(Access access, std::uint32_t) const { return sites[unsigned(access)]; }

    void loaded(Access access, std::uint32_t, std::uint32_t value) {
        auto &gp = this->gp;
        using enum Access;
        switch (access) {
        case arg_vec_5c_ptr:
        case vec_5c_z:
        case arg_vec_60_ptr:
        case vec_60_z:
        case arg_vec_64_ptr:
        case vec_64_z:
        case arg_vec_68_ptr:
        case vec_68_z:
        case arg_vec_70_ptr:
        case vec_70_z:
        case vec_6c_x:
        case vec_6c_y:
        case arg_28_for_1d5:
        case fwd_z_copy:
        case arg_desired_ptr:
        case des_z_snap:
        case rot_z_keep: gp[eax] = value; break;
        case desc_field_c:
        case load_flags_b1:
        case load_flags_b2:
        case load_flags_b3:
        case load_flags_b4:
        case vec_74_x:
        case vec_74_z:
        case load_zero_vec_ptr:
        case zero_vec_z:
        case sub_field_68: gp[ecx] = value; break;
        case desc_field_8:
        case arg_2c:
        case havok_comp_flags:
        case vec_5c_x:
        case vec_5c_y:
        case vec_60_x:
        case vec_60_y:
        case vec_64_x:
        case vec_64_y:
        case vec_68_x:
        case vec_68_y:
        case vec_70_x:
        case vec_70_y:
        case arg_vec_6c_ptr:
        case vec_6c_z:
        case vec_74_y:
        case arg_78:
        case zero_vec_x:
        case zero_vec_y:
        case fwd_x_copy:
        case fwd_y_copy:
        case game_time_ptr:
        case des_y_snap:
        case rot_y_keep: gp[edx] = value; break;
        case load_flags_snap: gp[ebx] = value; break;
        case havok_table:
        case arg_28: gp[ebp] = value; break;
        case desc_byte0: gp[ebp] = value & 0xffu; break;
        case arg_vec_74_ptr:
        case des_x_snap:
        case rot_x_keep: gp[esi] = value; break;
        case arg_flag_30: set_low_byte(gp[edx], value); break;
        case arg_flag_44:
        case arg_flag_48:
        case arg_flag_4c:
        case arg_flag_50: set_low_byte(gp[ecx], value); break;
        case arg_flag_40:
        case arg_flag_3c:
        case arg_flag_38: set_low_byte(gp[eax], value); break;
        default: break;
        }
    }
    void stored(Access, std::uint32_t, std::uint32_t) {}

    std::uint32_t slot(std::uint32_t offset) const { return this->gp[esp] + offset; }
    std::uint32_t ebp_reg() const { return this->gp[ebp]; }
    std::uint32_t xmm_bits(unsigned reg) const { return fp_math::u(_mm_cvtss_f32(this->s.xmm[reg])); }

    void refresh(Kept &kept) {
        auto &gp = this->gp;
        kept.unit_sub = gp[ebx];
        kept.axis_ptr = gp[ebp];
        kept.out_state = gp[edi];
    }

    void open_frame() { this->gp[esp] = this->flags.minus(this->gp[esp], 0x18u, 4); }
    void save_ebx() { this->push(0x1ede63u, this->gp[ebx]); }
    void save_ebp() { this->push(0x1ede6du, this->gp[ebp]); }
    void save_esi() { this->push(0x1edeb1u, this->gp[esi]); }

    std::uint32_t init_unit_sub_and_mask(std::uint32_t unit_sub, std::uint32_t h) {
        auto &gp = this->gp;
        gp[ebx] = unit_sub;
        gp[eax] = this->flags.logic(h & logic::handle_mask, 4);
        return gp[ebx];
    }

    std::uint32_t havok_entry_offset() {
        auto &gp = this->gp;
        gp[eax] = gp[eax] * 5u;
        return gp[eax] = this->flags.shift(gp[eax], 5u, 4);
    }

    std::uint32_t havok_entry_addr(std::uint32_t off, std::uint32_t hdata) {
        return this->gp[eax] = this->flags.plus(off, hdata, 4);
    }

    void clear_ecx() { this->gp[ecx] = this->flags.logic(0u, 4); }

    std::uint32_t bool_flag_bit0(std::uint32_t b) {
        this->test8(b);
        set_low_byte(this->gp[ecx], this->flags.zf ? 0u : 1u);
        return this->gp[ecx];
    }

    bool test_flag_byte(std::uint32_t b) { this->test8(b); return !this->flags.zf; }

    std::uint32_t update_flag_bit(std::uint32_t cur, std::uint32_t mask, bool set, int which) {
        auto &gp = this->gp;
        if (set) {
            this->reached(Branch(flag_b1_set + which * 2));
            return gp[ecx] = this->flags.logic(cur | mask, 4);
        }
        this->reached(Branch(flag_b1_clr + which * 2));
        return gp[ecx] = this->flags.logic(cur & ~mask, 4);
    }

    std::uint32_t update_havok_bit6(std::uint32_t hflags, std::uint32_t cur) {
        auto &gp = this->gp;
        gp[edx] = this->flags.right(hflags, 1u, 4, false);
        this->flags.logic((gp[edx] & 0xffu) & 1u, 1);
        if (this->flags.zf) {
            this->reached(flag_b6_set);
            return gp[eax] = this->flags.logic(cur | 0x40u, 4);
        }
        this->reached(flag_b6_clr);
        return gp[eax] = this->flags.logic(cur & ~0x40u, 4);
    }

    void set_xmm0(std::uint32_t bits) { this->s.xmm[0] = scalar(bits); }
    void set_xmm1(std::uint32_t bits) { this->s.xmm[1] = scalar(bits); }
    void set_xmm2(std::uint32_t bits) { this->s.xmm[2] = scalar(bits); }
    void set_xmm3(std::uint32_t bits) { this->s.xmm[3] = scalar(bits); }
    void set_xmm4(std::uint32_t bits) { this->s.xmm[4] = scalar(bits); }
    void set_xmm5(std::uint32_t bits) { this->s.xmm[5] = scalar(bits); }
    void set_xmm7(std::uint32_t bits) { this->s.xmm[7] = scalar(bits); }
    void zero_xmm0() { this->s.xmm[0] = _mm_xor_ps(this->s.xmm[0], this->s.xmm[0]); }

    std::uint32_t set_ecx_out_off(std::uint32_t out, std::uint32_t off) {
        this->gp[eax] = out + off;
        return this->gp[ecx] = this->gp[eax];
    }
    std::uint32_t set_ecx_only(std::uint32_t addr) { return this->gp[ecx] = addr; }
    std::uint32_t set_eax_only(std::uint32_t addr) { return this->gp[eax] = addr; }
    std::uint32_t set_axis_ptr(std::uint32_t addr) {
        this->gp[ebp] = addr;
        return this->gp[ecx] = addr;
    }

    bool is_none_68(std::uint32_t v) {
        auto &gp = this->gp;
        gp[eax] = this->flags.logic(gp[eax] | logic::none, 4);
        this->flags.minus(v, gp[eax], 4);
        if (this->flags.zf) { this->reached(skip_68_none); return true; }
        return false;
    }

    bool is_none_0(std::uint32_t v) {
        this->flags.minus(v, this->gp[eax], 4);
        if (this->flags.zf) { this->reached(skip_0_none); return true; }
        return false;
    }

    bool is_none_6(std::uint32_t v) {
        this->flags.minus(v & 0xffffu, this->gp[eax] & 0xffffu, 2);
        if (this->flags.zf) { this->reached(skip_6_none); return true; }
        return false;
    }

    bool flag40_nonzero(std::uint32_t b) {
        this->test8(b);
        if (!this->flags.zf) { this->reached(skip_flag_40); return true; }
        return false;
    }

    void call_1d5970(Kept &kept) {
        auto &gp = this->gp;
        gp[edx] = gp[esp] + 0x34u;
        this->push(0x1ee07du, gp[edx]);
        gp[esi] = gp[esp] + 0x10u;
        this->call(0x1ee082u, 0x1ee087u, 0x1d5970u, [&](State &v) { direct(v, 0x1d5970u); });
        refresh(kept);
    }

    void push_x87(std::uint32_t bits) { this->s.fp.push(fp_math::ext(fp_math::f(bits))); }
    void mul_x87(std::uint32_t bits) {
        auto &top = this->s.fp.st(0);
        top = fp_math::mul(top, fp_math::ext(fp_math::f(bits)));
    }
    void dup_x87_at(std::uint32_t pc) {
        this->at(pc);
        this->s.fp.push(this->s.fp.st(0));
    }

    void set_xmm0_and_fabs(std::uint32_t bits) {
        this->s.xmm[0] = scalar(bits);
        this->s.fp.st(0) = std::fabs(this->s.fp.st(0));
    }

    void scale_vel_x1(std::uint32_t bits) {
        auto &x = this->s.xmm;
        x[1] = ordered_mul_ss(scalar(bits), x[0]);
    }

    bool compare_ang_eps() {
        auto &fp = this->s.fp;
        this->s.flags = this->flags;
        this->s.compare_and_pop(fp.st(1));
        this->flags = this->s.flags;
        fp.pop();
        if (!this->flags.cf && !this->flags.zf) {
            this->reached(ang_below_eps);
            return true;
        }
        return false;
    }

    void compute_fsin() {
        auto &fp = this->s.fp;
        std::uint16_t status;
        fp.st(0) = x87_fsin(fp.st(0), status);
        fp.status = (fp.status & ~0x600u) | (status & 0x600u);
    }

    void compute_fcos() {
        auto &fp = this->s.fp;
        std::uint16_t status;
        fp.st(0) = x87_fcos(fp.st(0), status);
        fp.status = (fp.status & ~0x600u) | (status & 0x600u);
    }

    std::uint32_t spill_pop_x87() {
        const auto bits = fp_math::u(fp_math::spill(this->s.fp.st(0)));
        this->s.fp.pop();
        return bits;
    }

    void rodrigues_x6_init(std::uint32_t rz) { this->s.xmm[6] = scalar(rz); }
    void rodrigues_dot_y(std::uint32_t ay) {
        auto &x = this->s.xmm;
        x[0] = ordered_mul_ss(x[5], scalar(ay));
    }
    void rodrigues_dot_z(std::uint32_t az) {
        auto &x = this->s.xmm;
        x[1] = ordered_mul_ss(x[6], scalar(az));
        x[0] = ordered_add_ss(x[0], x[1]);
    }
    void test_flag3c_and_dot_x_prep(std::uint32_t f3c) {
        this->test8(f3c);
        this->s.xmm[2] = this->s.xmm[1];
    }
    void rodrigues_dot_x(std::uint32_t ax) {
        auto &x = this->s.xmm;
        x[2] = ordered_mul_ss(x[2], scalar(ax));
        x[0] = ordered_add_ss(x[0], x[2]);
    }
    void rodrigues_one_and_cross_a(std::uint32_t one) {
        auto &x = this->s.xmm;
        x[2] = scalar(one);
        x[4] = ordered_mul_ss(x[4], x[1]);
        x[7] = x[5];
    }
    void rodrigues_cross_b(std::uint32_t ax) {
        auto &x = this->s.xmm;
        x[7] = ordered_mul_ss(x[7], scalar(ax));
    }
    void rodrigues_after_cos(std::uint32_t cval) {
        auto &x = this->s.xmm;
        x[3] = scalar(cval);
        x[2] = _mm_sub_ss(x[2], x[3]);
        x[0] = ordered_mul_ss(x[0], x[2]);
        x[2] = x[6];
    }
    void rodrigues_c1(std::uint32_t ax) {
        auto &x = this->s.xmm;
        x[2] = ordered_mul_ss(x[2], scalar(ax));
        x[2] = _mm_sub_ss(x[2], x[4]);
    }
    void rodrigues_c2(std::uint32_t ay) {
        auto &x = this->s.xmm;
        x[4] = ordered_mul_ss(scalar(ay), x[1]);
        x[1] = ordered_mul_ss(x[1], x[3]);
        x[4] = _mm_sub_ss(x[4], x[7]);
        x[3] = x[0];
    }
    void rodrigues_c3(std::uint32_t ax) {
        auto &x = this->s.xmm;
        x[3] = ordered_mul_ss(x[3], scalar(ax));
        x[1] = ordered_add_ss(x[1], x[3]);
        x[3] = x[5];
    }
    void rodrigues_c4(std::uint32_t az) {
        auto &x = this->s.xmm;
        x[3] = ordered_mul_ss(x[3], scalar(az));
        x[7] = x[6];
    }
    void rodrigues_c5(std::uint32_t ay) {
        auto &x = this->s.xmm;
        x[7] = ordered_mul_ss(x[7], scalar(ay));
        x[3] = _mm_sub_ss(x[3], x[7]);
    }
    void rodrigues_c6(std::uint32_t sval) {
        auto &x = this->s.xmm;
        x[7] = scalar(sval);
        x[3] = ordered_mul_ss(x[3], x[7]);
        x[1] = _mm_sub_ss(x[1], x[3]);
    }
    void rodrigues_c7(std::uint32_t ay) {
        auto &x = this->s.xmm;
        x[3] = scalar(ay);
        x[2] = ordered_mul_ss(x[2], x[7]);
    }
    void rodrigues_y_out(std::uint32_t cval) {
        auto &x = this->s.xmm;
        x[1] = scalar(cval);
        x[3] = ordered_mul_ss(x[3], x[0]);
        x[5] = ordered_mul_ss(x[5], x[1]);
        x[3] = ordered_add_ss(x[3], x[5]);
        x[3] = _mm_sub_ss(x[3], x[2]);
    }
    void rodrigues_z_out(std::uint32_t az) {
        auto &x = this->s.xmm;
        x[2] = ordered_mul_ss(scalar(az), x[0]);
        x[6] = ordered_mul_ss(x[6], x[1]);
        x[2] = ordered_add_ss(x[2], x[6]);
        x[4] = ordered_mul_ss(x[4], x[7]);
        x[2] = _mm_sub_ss(x[2], x[4]);
    }

    bool flag3c_zero() {
        if (this->flags.zf) { this->reached(no_clamp_3c); return true; }
        return false;
    }

    bool flag38_zero(std::uint32_t b) {
        this->test8(b);
        if (this->flags.zf) { this->reached(no_clamp_38); return true; }
        return false;
    }

    void dot_y(std::uint32_t dy) { this->s.xmm[0] = ordered_mul_ss(this->s.xmm[0], scalar(dy)); }
    void dot_z(std::uint32_t dz) {
        auto &x = this->s.xmm;
        x[1] = ordered_mul_ss(x[1], scalar(dz));
        x[0] = ordered_add_ss(x[0], x[1]);
    }
    void dot_x(std::uint32_t fx) {
        auto &x = this->s.xmm;
        x[1] = ordered_mul_ss(x[1], scalar(fx));
        x[0] = ordered_add_ss(x[0], x[1]);
    }

    bool compare_dot_half(std::uint32_t half) {
        this->flags.scalar_compare(this->s.xmm[0], scalar(half), false);
        if (this->flags.cf || this->flags.zf) { this->reached(dot_too_small); return false; }
        return true;
    }

    void cross_step1(std::uint32_t fy) { this->s.xmm[1] = ordered_mul_ss(this->s.xmm[1], scalar(fy)); }
    void cross_step2(std::uint32_t dy) { this->s.xmm[0] = ordered_mul_ss(this->s.xmm[0], scalar(dy)); }
    void cross_step3(std::uint32_t dz) { this->s.xmm[4] = ordered_mul_ss(this->s.xmm[4], scalar(dz)); }
    void cross_step4(std::uint32_t fy) { this->s.xmm[5] = ordered_mul_ss(this->s.xmm[5], scalar(fy)); }
    void cross_step5(std::uint32_t rx) {
        auto &x = this->s.xmm;
        x[7] = ordered_mul_ss(x[7], scalar(rx));
        x[0] = _mm_sub_ss(x[0], x[1]);
    }
    void cross_step6(std::uint32_t dx) {
        auto &x = this->s.xmm;
        x[1] = ordered_mul_ss(x[1], scalar(dx));
        x[4] = _mm_sub_ss(x[4], x[1]);
    }
    void cross_step7(std::uint32_t dy) {
        auto &x = this->s.xmm;
        x[1] = ordered_mul_ss(x[1], scalar(dy));
        x[5] = _mm_sub_ss(x[5], x[1]);
    }
    void cross_step8() {
        auto &x = this->s.xmm;
        x[1] = ordered_mul_ss(x[1], x[3]);
        x[6] = x[2];
    }
    void cross_step9(std::uint32_t dy) {
        auto &x = this->s.xmm;
        x[6] = ordered_mul_ss(x[6], scalar(dy));
        x[6] = _mm_sub_ss(x[6], x[1]);
    }
    void cross_step10() {
        auto &x = this->s.xmm;
        x[1] = ordered_mul_ss(x[1], x[2]);
        x[7] = _mm_sub_ss(x[7], x[1]);
    }
    void cross_step11() {
        auto &x = this->s.xmm;
        x[1] = ordered_mul_ss(x[1], x[3]);
    }
    void cross_step12(std::uint32_t rx) {
        auto &x = this->s.xmm;
        x[1] = ordered_mul_ss(x[1], scalar(rx));
    }
    void cross_step13(std::uint32_t tmp44) {
        auto &x = this->s.xmm;
        x[7] = _mm_sub_ss(scalar(tmp44), x[1]);
    }
    void set_xmm1_and_clear_dl(std::uint32_t df) {
        this->s.xmm[1] = scalar(df);
        set_low_byte(this->gp[edx], this->flags.logic(0u, 1));
    }
    bool compare_align_thresh(std::uint32_t thr) {
        this->flags.scalar_compare(this->s.xmm[1], scalar(thr), false);
        return !this->flags.cf && !this->flags.zf;
    }

    void rot_dot_y(std::uint32_t dy) { this->s.xmm[3] = ordered_mul_ss(this->s.xmm[3], scalar(dy)); }
    void rot_dot_x(std::uint32_t rx) {
        auto &x = this->s.xmm;
        x[1] = ordered_mul_ss(x[1], scalar(rx));
        x[1] = ordered_add_ss(x[1], x[3]);
    }
    void rot_dot_z(std::uint32_t df) {
        auto &x = this->s.xmm;
        x[3] = ordered_mul_ss(x[3], x[2]);
        x[2] = scalar(df);
        x[1] = ordered_add_ss(x[1], x[3]);
        this->flags.scalar_compare(x[2], x[1], false);
        if (!this->flags.cf && !this->flags.zf) {
            this->reached(diverged_from_desired);
            set_low_byte(this->gp[edx], 1u);
        } else {
            this->reached(not_diverged);
        }
    }

    void side_s1_a(std::uint32_t az) { this->s.xmm[1] = scalar(az); }
    void side_s1_b(std::uint32_t ay) {
        auto &x = this->s.xmm;
        x[2] = ordered_mul_ss(scalar(ay), x[4]);
        x[1] = ordered_mul_ss(x[1], x[5]);
        x[1] = ordered_add_ss(x[1], x[2]);
    }
    void side_s1_c(std::uint32_t ax) {
        auto &x = this->s.xmm;
        x[2] = ordered_mul_ss(scalar(ax), x[0]);
    }
    void side_s2_a(std::uint32_t cz) {
        auto &x = this->s.xmm;
        x[0] = ordered_mul_ss(x[0], scalar(cz));
        x[1] = ordered_add_ss(x[1], x[2]);
    }
    void side_s2_b(std::uint32_t cy) {
        auto &x = this->s.xmm;
        x[2] = ordered_mul_ss(x[2], scalar(cy));
        x[0] = ordered_add_ss(x[0], x[2]);
    }

    bool side_s2_finish(std::uint32_t ax) {
        auto &x = this->s.xmm;
        x[2] = ordered_mul_ss(scalar(ax), x[6]);
        x[0] = ordered_add_ss(x[0], x[2]);
        x[1] = ordered_mul_ss(x[1], x[0]);
        x[0] = _mm_xor_ps(x[0], x[0]);
        this->flags.scalar_compare(x[0], x[1], false);
        if (this->flags.cf) {
            this->test8(this->gp[edx]);
            if (this->flags.zf) {
                this->reached(keep_rotated);
                return false;
            }
        }
        this->reached(snap_to_desired);
        return true;
    }

    std::uint32_t snap_pop_esi_or_pop_ebp(std::uint32_t fls) {
        auto &gp = this->gp;
        gp[esi] = this->pop(0x1ee394u);
        const auto out = gp[ebx] = this->flags.logic(fls | 0x20u, 4);
        gp[ebp] = this->pop(0x1ee398u);
        return out;
    }

    void finish_snap() {
        auto &gp = this->gp;
        gp[ebx] = this->pop(0x1ee3a2u);
        gp[esp] = this->flags.plus(gp[esp], 0x18u, 4);
        this->ret(0x1ee3a6u, 84u);
        this->publish(0x1ee3a6u);
    }

    void finish_default() {
        auto &gp = this->gp;
        gp[esi] = this->pop(0x1ee3bdu);
        gp[ebp] = this->pop(0x1ee3beu);
        gp[ebx] = this->pop(0x1ee3bfu);
        gp[esp] = this->flags.plus(gp[esp], 0x18u, 4);
        this->ret(0x1ee3c3u, 84u);
        this->publish(0x1ee3c3u);
    }

    void run() {
        Memory<Adapter> memory{*this};
        logic::setup_character_input(memory, *this, this->gp[eax], this->gp[ecx], this->gp[edx], this->gp[edi]);
    }
};

template<class State, class Reference, class Direct>
bool bridge(State &state, Reference reference, Direct direct) {
    return run_owner(state, 0x1ede60u, 0x1ee3c3u, reference_mode(), verify_mode(), coverage(), summary(), reference,
        [&](State &v, std::uint32_t *cursor, Trace<State> *trace) {
            return Adapter<State, Direct>{v, cursor, trace, direct};
        });
}

} // namespace halo2::native_character_physics_input_detail
