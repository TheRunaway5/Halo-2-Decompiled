#pragma once
// Boundary adapter for shadow cluster light submission, 135EA0
// (native_tu15_shadow_cluster_light_submit_systems.hpp).
// EBX names the shadow cluster context (RET 0). Calls direct children 135E00
// (RET 4) and 2CBD0 (RET 84).
// HALO2_REFERENCE_SHADOW_CLUSTER_LIGHT_SUBMIT=1 restores the translated body.
// HALO2_VERIFY_SHADOW_CLUSTER_LIGHT_SUBMIT=1 verifies native execution against it.
#include "gameplay/native_tu15_small_queries_common.hpp"
#include "physics/runtime/native_tu15_matrix_leaves.hpp"
#include "physics/runtime/native_tu15_world_leaves.hpp"
#include "physics/runtime/physics_solver_internal.hpp"
#include "rendering/shadows/native_tu15_shadow_cluster_light_submit_systems.hpp"
#include <bit>
#include <iterator>
#include <stdexcept>

namespace halo2::native_shadow_cluster_light_submit_detail {

using native_object_tick_detail::Trace;
using namespace native_object_tick_detail::boundary;
using native_small_queries_detail::flag;
using native_small_queries_detail::run_owner;
using native_small_queries_detail::VerifySummary;
using native_tu15_leaves::ordered_mul_ss;
using native_world_leaves_detail::ordered_add_ss;
namespace logic = halo2::native_shadow_cluster_light_submit;
namespace fp_math = halo2::physics_step_detail;
using Access = logic::Access;

inline bool reference_mode() {
    static const bool value = flag("HALO2_REFERENCE_SHADOW_CLUSTER_LIGHT_SUBMIT");
    return value;
}
inline bool verify_mode() {
    static const bool value = flag("HALO2_VERIFY_SHADOW_CLUSTER_LIGHT_SUBMIT");
    return value;
}

enum Branch : unsigned {
    empty_list,
    enter_loop,
    dist_neg_or_nan,
    dist_nonneg,
    clamp_min_dist,
    keep_dist,
    loop_continue,
    loop_done,
    branch_count,
};

inline std::atomic<std::uint64_t> &coverage() {
    static std::atomic<std::uint64_t> value{0};
    return value;
}
inline VerifySummary &summary() {
    static VerifySummary value{"Shadow cluster light submit"};
    return value;
}

inline constexpr std::uint32_t sites[]{
    0x135ea4u, 0x135eaau, 0x135eb5u, 0x135ebbu, 0x135ec5u,
    0x135ec8u, 0x135ecbu, 0x135ed1u, 0x135ee1u, 0x135eeau,
    0x135eefu, 0x135ef4u, 0x135ef9u, 0x135efeu, 0x135f03u,
    0x135f08u, 0x135f0du, 0x135f1eu, 0x135f27u, 0x135f2du,
    0x135f31u, 0x135f39u, 0x135f3fu, 0x135f43u, 0x135f4bu,
    0x135f51u, 0x135f5bu, 0x135f61u, 0x135f69u, 0x135f6du,
    0x135f79u, 0x135f91u, 0x135f9fu, 0x135facu, 0x135fbcu,
    0x135fc7u, 0x135fe4u, 0x135feau, 0x135ff2u, 0x136019u,
    0x13601cu,
};
static_assert(std::size(sites) == unsigned(Access::count));

inline std::uint32_t single_spill_c1(long double x, std::uint16_t &status) {
#if (defined(__i386__) || defined(__x86_64__)) && !defined(_MSC_VER)
    float result;
    std::uint16_t actual;
    asm volatile("fldt %2\n\tfstps %0\n\tfnstsw %1"
                 : "=m"(result), "=m"(actual) : "m"(x) : "st");
    status = static_cast<std::uint16_t>((status & ~0x200u) | (actual & 0x200u));
    return std::bit_cast<std::uint32_t>(result);
#else
    (void)x;
    (void)status;
    throw std::runtime_error("Required TU1.5 FSTP32 backend unavailable");
#endif
}

inline void set_low_word(std::uint32_t &reg, std::uint32_t value) {
    reg = (reg & 0xffff0000u) | (value & 0xffffu);
}
inline std::uint32_t sextend16(std::uint32_t raw) {
    return std::uint32_t(std::int32_t(std::int16_t(raw & 0xffffu)));
}
inline std::uint32_t sextend8(std::uint32_t raw) {
    return std::uint32_t(std::int32_t(std::int8_t(raw & 0xffu)));
}

template<class State, class Direct>
struct Adapter : Port<State> {
    Direct &direct_child;

    Adapter(State &state, std::uint32_t *cursor, Trace<State> *trace, Direct &direct_in)
        : Port<State>(state, cursor, trace, {}), direct_child(direct_in) {}

    std::uint32_t instruction(Access access, std::uint32_t) const { return sites[unsigned(access)]; }

    void loaded(Access access, std::uint32_t, std::uint32_t value) {
        auto &gp = this->gp;
        using enum Access;
        switch (access) {
        case list_ptr_init:
        case cluster_id:
        case list_ptr_next:
            gp[esi] = value;
            break;
        case indices_ptr:
            gp[eax] = value;
            break;
        case index_entry:
            set_low_word(gp[edx], value);
            break;
        case cluster_byte_tag:
            set_low_word(gp[edx], sextend8(value));
            break;
        case list_count_next:
            gp[edx] = sextend16(value);
            break;
        case cluster_ids_ptr:
        case default_param_load:
            gp[ecx] = value;
            break;
        case structure_bsp_ptr:
            gp[ebp] = value;
            break;
        default:
            break;
        }
    }

    void stored(Access, std::uint32_t, std::uint32_t) {}

    std::uint32_t context() const { return this->gp[ebx]; }
    std::uint32_t local(std::uint32_t offset) const { return this->gp[esp] + offset; }

    void open_frame() {
        auto &gp = this->gp;
        gp[esp] = this->flags.minus(gp[esp], 0x10u, 4);
        this->push(0x135ea3u, gp[esi]);
    }

    void init_index() {
        auto &gp = this->gp;
        this->push(0x135ea7u, gp[edi]);
        gp[edi] = this->flags.logic(0u, 4);
    }

    bool has_entries(std::uint32_t count) {
        this->flags.minus(count & 0xffffu, this->gp[edi] & 0xffffu, 2);
        if (this->flags.zf || (this->flags.sf != this->flags.of)) {
            this->reached(Branch::empty_list);
            return false;
        }
        this->reached(Branch::enter_loop);
        return true;
    }

    void save_ebp() { this->push(0x135eb4u, this->gp[ebp]); }

    std::uint32_t sign_extend_index_to_ebp() {
        return this->gp[ebp] = sextend16(this->gp[edi]);
    }

    void call_direct(std::uint32_t pc, std::uint32_t next, std::uint32_t target) {
        this->call(pc, next, target, [&](State &v) { direct_child(v, target); });
    }

    void call_135e00() {
        this->push(0x135ebfu, this->gp[ebx]);
        call_direct(0x135ec0u, 0x135ec5u, 0x135e00u);
    }

    std::uint32_t load_xmm(unsigned reg, Access access, std::uint32_t address) {
        const auto bits = this->read(sites[unsigned(access)], address, 4);
        this->s.xmm[reg] = _mm_set_ss(fp_math::f(bits));
        return bits;
    }

    void add_xmm(unsigned reg, std::uint32_t bits) {
        this->s.xmm[reg] = ordered_add_ss(this->s.xmm[reg], _mm_set_ss(fp_math::f(bits)));
    }

    void add_xmm_reg(unsigned dst, unsigned src) {
        this->s.xmm[dst] = ordered_add_ss(this->s.xmm[dst], this->s.xmm[src]);
    }

    void mul_xmm_reg(unsigned dst, unsigned src) {
        this->s.xmm[dst] = ordered_mul_ss(this->s.xmm[dst], this->s.xmm[src]);
    }

    std::uint32_t sub_xmm(unsigned dst, unsigned src) {
        this->s.xmm[dst] = _mm_sub_ss(this->s.xmm[dst], this->s.xmm[src]);
        return fp_math::u(_mm_cvtss_f32(this->s.xmm[dst]));
    }

    void scale_centers_by_half() {
        auto &x = this->s.xmm;
        x[1] = ordered_mul_ss(x[1], x[0]);
        x[3] = ordered_mul_ss(x[3], x[0]);
        x[2] = ordered_mul_ss(x[2], x[0]);
    }

    std::uint32_t mul_cluster_stride(std::uint32_t cid) {
        return this->gp[ecx] = this->flags.product(cid, logic::cluster_stride);
    }

    std::uint32_t add_ecx(std::uint32_t a, std::uint32_t b) {
        return this->gp[ecx] = this->flags.plus(a, b, 4);
    }

    std::uint32_t sign_extend_cid_to_edx(std::uint32_t cid) {
        return this->gp[edx] = sextend16(cid);
    }

    void x87_push_clear_c1(std::uint32_t bits) {
        this->s.fp.push(fp_math::ext(fp_math::f(bits)));
        this->s.fp.status &= ~0x200u;
    }

    void x87_mul(std::uint32_t bits) {
        this->s.fp.st(0) = fp_math::mul(this->s.fp.st(0), fp_math::ext(fp_math::f(bits)));
    }

    void x87_addp() {
        this->s.fp.st(1) = fp_math::add(this->s.fp.st(1), this->s.fp.st(0));
        this->s.fp.pop();
    }

    void x87_sqrt() {
        this->s.fp.st(0) = physics_solver_detail::root(this->s.fp.st(0));
    }

    void compare_dist_zero() {
        this->s.xmm[1] = _mm_xor_ps(this->s.xmm[1], this->s.xmm[1]);
        this->flags.scalar_compare(this->s.xmm[0], this->s.xmm[1], false);
    }

    void x87_single_spill(Access access, std::uint32_t address) {
        const auto pc = sites[unsigned(access)];
        this->at(pc);
        const auto bits = single_spill_c1(this->s.fp.st(0), this->s.fp.status);
        this->store(pc, address, 4, bits);
        this->s.fp.pop();
    }

    void abs_dist_if_neg() {
        if (this->flags.cf) {
            this->reached(Branch::dist_neg_or_nan);
            this->s.xmm[1] = _mm_sub_ss(this->s.xmm[1], this->s.xmm[0]);
            this->s.xmm[0] = this->s.xmm[1];
        } else {
            this->reached(Branch::dist_nonneg);
        }
    }

    void clamp_dist_min() {
        this->flags.scalar_compare(this->s.xmm[0], this->s.xmm[1], false);
        if (this->flags.cf || this->flags.zf) {
            this->reached(Branch::clamp_min_dist);
            this->s.xmm[0] = this->s.xmm[1];
        } else {
            this->reached(Branch::keep_dist);
        }
    }

    void push_prefix_args(std::uint32_t param) {
        this->push(0x135fc2u, 0u);
        this->push(0x135fc4u, param);
        this->push(0x135fc5u, 0u);
    }

    void push_mid_args(std::uint32_t param) {
        this->push(0x135fcfu, 0u);
        this->push(0x135fd1u, 0u);
        this->push(0x135fd3u, 0u);
        this->push(0x135fd5u, 0u);
        this->push(0x135fd7u, 0u);
        this->push(0x135fd9u, 0u);
        this->push(0x135fdbu, 0xffffffffu);
        this->push(0x135fddu, 0xffffffffu);
        this->push(0x135fdfu, param);
    }

    void div_xmm1_by_xmm0() {
        this->s.xmm[1] = _mm_div_ss(this->s.xmm[1], this->s.xmm[0]);
    }

    std::uint32_t mul_xmm1(std::uint32_t bits) {
        this->s.xmm[1] = ordered_mul_ss(this->s.xmm[1], _mm_set_ss(fp_math::f(bits)));
        return fp_math::u(_mm_cvtss_f32(this->s.xmm[1]));
    }

    void push_tail_and_call_2cbd0() {
        auto &gp = this->gp;
        this->push(0x135ff7u, 0xffffffffu);
        this->push(0x135ff9u, 0u);
        this->push(0x135ffbu, 0xffu);
        this->push(0x136000u, gp[edx]);
        this->push(0x136001u, 0u);
        this->push(0x136003u, 0u);
        this->push(0x136005u, 0xffffffffu);
        gp[eax] = this->flags.logic(gp[eax] | logic::submit_flag_bit, 4);
        this->push(0x13600au, 0xffffffffu);
        this->push(0x13600cu, gp[eax]);
        gp[ecx] = this->flags.logic(gp[ecx] | 0xffffffffu, 4);
        gp[edx] = this->flags.logic(0u, 4);
        gp[eax] = gp[esi];
        call_direct(0x136014u, 0x136019u, 0x2cbd0u);
    }

    bool advance_and_continue(std::uint32_t) {
        auto &gp = this->gp;
        gp[edi] = this->flags.increment(gp[edi], 4, false);
        this->flags.minus(gp[edi], gp[edx], 4);
        if (this->flags.sf != this->flags.of) {
            this->reached(Branch::loop_continue);
            return true;
        }
        this->reached(Branch::loop_done);
        return false;
    }

    void finish_empty() {
        auto &gp = this->gp;
        gp[edi] = this->pop(0x13602au);
        gp[esi] = this->pop(0x13602bu);
        gp[esp] = this->flags.plus(gp[esp], 0x10u, 4);
        this->ret(0x13602fu, 0u);
        this->publish(0x13602fu);
    }

    void finish_loop() {
        this->gp[ebp] = this->pop(0x136029u);
        finish_empty();
    }

    void run() {
        Memory<Adapter> memory{*this};
        logic::run(memory, *this);
    }
};

template<class State, class Reference, class Direct>
bool bridge(State &s, Reference reference, Direct direct_child) {
    return run_owner(s, 0x135ea0u, 0x13602fu, reference_mode(), verify_mode(), coverage(), summary(),
                     reference, [&](State &v, std::uint32_t *cursor, Trace<State> *trace) {
                         return Adapter<State, Direct>{v, cursor, trace, direct_child};
                     });
}

} // namespace halo2::native_shadow_cluster_light_submit_detail
