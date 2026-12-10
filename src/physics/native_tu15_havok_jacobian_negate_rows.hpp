#pragma once
// Boundary adapter for Havok constraint Jacobian row negator, 2FC7F0
// (native_tu15_havok_jacobian_negate_rows_systems.hpp).
// ABI: stdcall(4 args, RET 16).
// HALO2_REFERENCE_HAVOK_JACOBIAN_NEGATE_ROWS=1 restores the translated body.
// HALO2_VERIFY_HAVOK_JACOBIAN_NEGATE_ROWS=1 records the native run and replays
// the unmodified translated body against it.
#include "gameplay/native_tu15_small_queries_common.hpp"
#include "physics/native_tu15_havok_jacobian_negate_rows_systems.hpp"

namespace halo2::native_havok_jacobian_negate_rows_detail {
using native_object_tick_detail::Trace;
using namespace native_object_tick_detail::boundary;
using native_small_queries_detail::flag;
using native_small_queries_detail::VerifySummary;
using native_small_queries_detail::run_owner;
namespace logic = halo2::native_havok_jacobian_negate_rows;
using Access = logic::havok_jacobian_negate_rows::Access;
using Outcome = logic::havok_jacobian_negate_rows::Outcome;

inline bool reference_mode() { static const bool v = flag("HALO2_REFERENCE_HAVOK_JACOBIAN_NEGATE_ROWS"); return v; }
inline bool verify_mode() { static const bool v = flag("HALO2_VERIFY_HAVOK_JACOBIAN_NEGATE_ROWS"); return v; }
enum Branch : unsigned { no_new_rows, negated_rows, branch_count };
static_assert(unsigned(Outcome::negated_rows) == Branch::negated_rows);
inline std::atomic<std::uint64_t> &coverage() { static std::atomic<std::uint64_t> v{0}; return v; }
inline VerifySummary &summary() { static VerifySummary v{"Havok jacobian negate rows"}; return v; }

template<class State, class BuildJacobians> struct Adapter : Port<State> {
    BuildJacobians build_jacobians;
    Adapter(State &s, std::uint32_t *c, Trace<State> *t, BuildJacobians b)
        : Port<State>(s, c, t, {}), build_jacobians(b) {}

    std::uint32_t ebp_off(std::uint32_t off) const { return this->gp[ebp] + off; }

    std::uint32_t instruction(Access a, std::uint32_t) const {
        switch (a) {
        case Access::arg3_read: return 0x2fc7f9u;
        case Access::arg4_out_read: return 0x2fc7feu;
        case Access::init_arr_ptr_read: return 0x2fc801u;
        case Access::init_count_read: return 0x2fc803u;
        case Access::arg1_read: return 0x2fc806u;
        case Access::arg2_read: return 0x2fc80bu;
        case Access::post_arr_ptr_read: return 0x2fc815u;
        case Access::post_count_read: return 0x2fc817u;
        case Access::loop_data_ptr_read: return 0x2fc822u;
        case Access::row_vec_read: return 0x2fc824u;
        case Access::sign_mask_read: return 0x2fc829u;
        case Access::row_vec_write: return 0x2fc837u;
        case Access::next_arr_ptr_read: return 0x2fc83au;
        case Access::next_count_read: return 0x2fc83cu;
        }
        return 0x2fc7f0u;
    }

    void prologue_align_stack() {
        this->push(0x2fc7f0u, this->gp[ebp]);
        this->gp[ebp] = this->gp[esp];
        this->gp[esp] = this->flags.logic(this->gp[esp] & 0xfffffff0u, 4);
        this->gp[esp] = this->flags.minus(this->gp[esp], 8u, 4);
    }

    void push_esi_edi() {
        this->push(0x2fc7fcu, this->gp[esi]);
        this->push(0x2fc7fdu, this->gp[edi]);
    }

    void push_out_and_arg3(std::uint32_t out_ptr, std::uint32_t arg3) {
        this->push(0x2fc809u, out_ptr);
        this->push(0x2fc80au, arg3);
    }

    void push_arg1_arg2_and_call(std::uint32_t arg1, std::uint32_t arg2) {
        this->push(0x2fc80eu, arg1);
        this->push(0x2fc80fu, arg2);
        this->call(0x2fc810u, 0x2fc815u, logic::build_jacobians_target, build_jacobians);
    }

    bool has_more_rows(std::uint32_t start_count, std::uint32_t end_count) {
        this->flags.minus(start_count, end_count, 4);
        return this->flags.sf != this->flags.of;
    }

    std::uint32_t compute_initial_row_offset(std::uint32_t start_count) {
        this->gp[ecx] = start_count + start_count * 2u;
        this->gp[ecx] = this->flags.shift(this->gp[ecx], 4u, 4);
        return this->gp[ecx];
    }

    __m128 xor_row_vec(std::uint32_t vec_addr, __m128 row_vec, __m128 mask_vec) {
        this->gp[eax] = vec_addr;
        this->s.xmm[1] = _mm_xor_ps(row_vec, mask_vec);
        return this->s.xmm[1];
    }

    bool advance_and_check(std::uint32_t &byte_off, std::uint32_t row_stride, std::uint32_t cur_end) {
        this->gp[esi] = this->flags.increment(this->gp[esi], 4, false);
        this->gp[ecx] = this->flags.plus(this->gp[ecx], row_stride, 4);
        byte_off = this->gp[ecx];
        this->flags.minus(this->gp[esi], cur_end, 4);
        return this->flags.sf != this->flags.of;
    }

    void loaded(Access a, std::uint32_t, std::uint32_t value) {
        switch (a) {
        case Access::arg3_read: this->gp[edx] = value; break;
        case Access::arg4_out_read: this->gp[edi] = value; break;
        case Access::init_arr_ptr_read: this->gp[eax] = value; break;
        case Access::init_count_read: this->gp[esi] = value; break;
        case Access::arg1_read: this->gp[eax] = value; break;
        case Access::arg2_read: this->gp[edx] = value; break;
        case Access::post_arr_ptr_read: this->gp[eax] = value; break;
        case Access::loop_data_ptr_read: this->gp[eax] = value; break;
        case Access::next_arr_ptr_read: this->gp[eax] = value; break;
        case Access::next_count_read: this->gp[edx] = value; break;
        default: break;
        }
    }

    void loaded_vector(Access a, std::uint32_t, __m128 value) {
        if (a == Access::row_vec_read) this->s.xmm[1] = value;
        else if (a == Access::sign_mask_read) this->s.xmm[0] = value;
    }

    void stored(Access, std::uint32_t, std::uint32_t) {}

    void finish(std::uint32_t cleanup_bytes) {
        this->gp[edi] = this->pop(0x2fc847u);
        this->gp[esi] = this->pop(0x2fc848u);
        this->gp[esp] = this->gp[ebp];
        this->gp[ebp] = this->pop(0x2fc84bu);
        this->ret(0x2fc84cu, cleanup_bytes);
        this->publish(0x2fc84cu);
    }

    void run() {
        Memory<Adapter> memory{*this};
        const auto outcome = logic::havok_jacobian_negate_rows::run(memory, *this);
        this->reached(unsigned(outcome));
    }
};

template<class State, class Reference, class BuildJacobians>
bool bridge(State &s, Reference reference, BuildJacobians build_jacobians) {
    return run_owner(s, 0x2fc7f0u, 0x2fc84cu, reference_mode(), verify_mode(), coverage(), summary(), reference,
        [&](State &v, std::uint32_t *c, Trace<State> *t) {
            return Adapter<State, BuildJacobians>(v, c, t, build_jacobians);
        });
}
} // namespace halo2::native_havok_jacobian_negate_rows_detail
