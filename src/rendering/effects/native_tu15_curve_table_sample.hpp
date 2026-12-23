#pragma once
// Boundary adapter for curve lookup-table sampler, 17F8A0
// (native_tu15_curve_table_sample_systems.hpp).
// Register args: XMM0 = t (float), AX = curve table index; returns XMM0; RET 0.
// Calls 37DC0A (__CIfmod) direct in source_ai_frame and dispatched in
// source_sandbox_special and source_lens_draw.
// HALO2_REFERENCE_CURVE_TABLE_SAMPLE=1 restores the translated body.
// HALO2_VERIFY_CURVE_TABLE_SAMPLE=1 verifies native execution against it.
#include "gameplay/native_tu15_small_queries_common.hpp"
#include "physics/runtime/native_tu15_matrix_leaves.hpp"
#include "physics/runtime/native_tu15_world_leaves.hpp"
#include "physics/runtime/physics_solver_internal.hpp"
#include "physics/runtime/physics_world_runtime_internal.hpp"
#include "rendering/effects/native_tu15_curve_table_sample_systems.hpp"
#include "physics/runtime/native_tu15_frame_curve_remainder.hpp"
#include <array>
#include <bit>
#include <iterator>

namespace halo2::native_curve_table_sample_detail {

using native_object_tick_detail::Trace;
using native_object_tick_detail::wide_event;
using namespace native_object_tick_detail::boundary;
using native_small_queries_detail::flag;
using native_small_queries_detail::run_owner;
using native_small_queries_detail::VerifySummary;
using native_tu15_leaves::ordered_mul_ss;
using native_world_leaves_detail::ordered_add_ss;
namespace logic = halo2::native_curve_table_sample;
namespace fp_math = halo2::physics_step_detail;
using Access = logic::Access;

inline bool reference_mode() {
    static const bool value = flag("HALO2_REFERENCE_CURVE_TABLE_SAMPLE");
    return value;
}
inline bool verify_mode() {
    static const bool value = flag("HALO2_VERIFY_CURVE_TABLE_SAMPLE");
    return value;
}

enum Branch : unsigned {
    input_below_zero,
    input_nonneg,
    input_above_one,
    input_le_one,
    identity_curve,
    table_curve,
    last_index_exact,
    interp_adjacent,
    output_below_zero,
    output_above_one,
    output_in_range,
    branch_count,
};

inline std::atomic<std::uint64_t> &coverage() {
    static std::atomic<std::uint64_t> value{0};
    return value;
}
inline VerifySummary &summary() {
    static VerifySummary value{"Curve table sample"};
    return value;
}

inline constexpr std::uint32_t sites[]{
    0x17f8abu, 0x17f8c4u, 0x17f8d0u, 0x17f8d9u, 0x17f8eeu, 0x17f8f4u,
    0x17f8fcu, 0x17f900u, 0x17f906u, 0x17f90au, 0x17f90eu, 0x17f916u,
    0x17f920u, 0x17f92bu, 0x17f935u, 0x17f93du, 0x17f946u, 0x17f94du,
};
static_assert(std::size(sites) == unsigned(Access::count));

inline std::uint32_t sextend16(std::uint32_t raw) {
    return std::uint32_t(std::int32_t(std::int16_t(raw & 0xffffu)));
}

inline std::uint32_t spill_f32_status(long double x, std::uint16_t &status) {
#if (defined(__i386__) || defined(__x86_64__)) && !defined(_MSC_VER)
    float result{};
    std::uint16_t actual{};
    asm volatile("fldt %2\n\tfstps %0\n\tfnstsw %1" : "=m"(result), "=m"(actual) : "m"(x) : "st");
    status = static_cast<std::uint16_t>((status & ~0x200u) | (actual & 0x200u));
    return std::bit_cast<std::uint32_t>(result);
#else
    (void)status;
    return fp_math::u(static_cast<float>(x));
#endif
}

template<class State, class Fmod>
struct Adapter : Port<State> {
    Fmod &fmod_child;

    Adapter(State &state, std::uint32_t *cursor, Trace<State> *trace, Fmod &fmod_in)
        : Port<State>(state, cursor, trace, {}), fmod_child(fmod_in) {}

    std::uint32_t instruction(Access access, std::uint32_t) const { return sites[unsigned(access)]; }

    void loaded(Access access, std::uint32_t, std::uint32_t value) {
        auto &gp = this->gp;
        auto &x = this->s.xmm;
        using enum Access;
        switch (access) {
        case clamp_one_load:
        case interp_inv255_load:
            x[1] = _mm_set_ss(fp_math::f(value));
            break;
        case scaled_reload_sub:
            x[0] = _mm_set_ss(fp_math::f(value));
            break;
        case idx_load:
        case last_byte_load:
        case interp_byte1_load:
            gp[eax] = value;
            break;
        case one_const_load:
            x[3] = _mm_set_ss(fp_math::f(value));
            break;
        case frac_reload:
            x[2] = _mm_set_ss(fp_math::f(value));
            break;
        case interp_byte0_load:
            gp[edx] = value;
            break;
        default:
            break;
        }
    }

    void stored(Access, std::uint32_t, std::uint32_t) {}

    std::uint32_t local(std::uint32_t offset) const { return this->gp[esp] + offset; }

    void open_frame_and_compare_zero() {
        auto &x = this->s.xmm;
        x[1] = _mm_xor_ps(x[1], x[1]);
        this->gp[esp] = this->flags.minus(this->gp[esp], logic::frame_size, 4);
        this->flags.scalar_compare(x[1], x[0], false);
    }

    bool input_below_zero() {
        if (!this->flags.cf && !this->flags.zf) {
            this->reached(Branch::input_below_zero);
            return true;
        }
        this->reached(Branch::input_nonneg);
        return false;
    }

    bool input_above_one() {
        this->flags.scalar_compare(this->s.xmm[0], this->s.xmm[1], false);
        if (this->flags.cf || this->flags.zf) {
            this->reached(Branch::input_le_one);
            return false;
        }
        this->reached(Branch::input_above_one);
        return true;
    }

    void clamp_input_to_xmm1() {
        this->s.xmm[0] = this->s.xmm[1];
    }

    bool is_identity_curve() {
        this->flags.logic(this->gp[eax] & 0xffffu, 2);
        if (this->flags.zf) {
            this->reached(Branch::identity_curve);
            return true;
        }
        this->reached(Branch::table_curve);
        return false;
    }

    std::uint32_t scale_input(std::uint32_t scale_bits) {
        this->s.xmm[0] = ordered_mul_ss(this->s.xmm[0], _mm_set_ss(fp_math::f(scale_bits)));
        return fp_math::u(_mm_cvtss_f32(this->s.xmm[0]));
    }

    std::uint32_t save_esi_and_sextend_curve() {
        auto &gp = this->gp;
        this->push(0x17f8ccu, gp[esi]);
        gp[esi] = sextend16(gp[eax]);
        return gp[esi];
    }

    void shift_table_offset(std::uint32_t) {
        this->gp[esi] = this->flags.shift(this->gp[esi], logic::lut_shift, 4);
    }

    void x87_push_f32(std::uint32_t bits) {
        this->s.fp.push(fp_math::ext(fp_math::f(bits)));
        this->s.fp.status &= ~0x200u;
    }

    std::uint32_t add_table_base() {
        this->gp[esi] = this->flags.plus(this->gp[esi], logic::lut_table_base, 4);
        return this->gp[esi];
    }

    void x87_push_f64_and_call_fmod(std::uint32_t address) {
        this->at(0x17f8e3u);
        std::array<std::byte, 8> bytes{};
        this->s.memory.read(address, bytes);
        if (this->trace) {
            this->trace->events.push_back(wide_event(0, 0x17f8e3u, address, 8, bytes.data()));
        }
        std::uint64_t bits = 0u;
        for (unsigned i = 0; i < 8u; ++i) {
            bits |= std::uint64_t(std::to_integer<unsigned>(bytes[i])) << (i * 8u);
        }
        this->s.fp.push(static_cast<long double>(std::bit_cast<double>(bits)));
        this->s.fp.status &= ~0x200u;
        if (!this->trace) {
            this->push(0x17f8e9u, 0x17f8eeu);
            this->s.gp = this->gp;
            this->s.flags = this->flags;
            using native_frame_curve_remainder::Sample;
            if (native_frame_curve_remainder::reduce(this->s, Sample::transition, this->cursor)) {
                this->gp = this->s.gp;
                this->flags = this->s.flags;
                return;
            }
            this->enter(0x37dc0au, fmod_child);
            return;
        }
        this->call(0x17f8e9u, 0x17f8eeu, 0x37dc0au, fmod_child);
    }

    std::uint32_t sub_half(std::uint32_t half_bits) {
        this->s.xmm[0] = _mm_sub_ss(this->s.xmm[0], _mm_set_ss(fp_math::f(half_bits)));
        return fp_math::u(_mm_cvtss_f32(this->s.xmm[0]));
    }

    std::uint32_t x87_spill_f32_pop() {
        auto &fp = this->s.fp;
        const std::uint32_t bits = spill_f32_status(fp.st(0), fp.status);
        fp.pop();
        return bits;
    }

    std::uint32_t x87_spill_i32_pop() {
        auto &fp = this->s.fp;
        const std::uint32_t bits = physics_contact_runtime_detail::integer_spill(fp.st(0), fp.status);
        fp.pop();
        return bits;
    }

    void compare_last_index(std::uint32_t idx_val) {
        this->flags.minus(idx_val & 0xffffu, logic::lut_last_index, 2);
    }

    bool is_last_index() {
        if (this->flags.zf) {
            this->reached(Branch::last_index_exact);
            return true;
        }
        this->reached(Branch::interp_adjacent);
        return false;
    }

    void convert_and_scale_last(std::uint32_t byte_val, std::uint32_t inv255_bits) {
        auto &x = this->s.xmm;
        x[0] = _mm_cvtsi32_ss(x[0], static_cast<std::int32_t>(byte_val));
        x[0] = ordered_mul_ss(x[0], _mm_set_ss(fp_math::f(inv255_bits)));
    }

    std::uint32_t sextend_index_ecx(std::uint32_t idx_val) {
        this->gp[ecx] = sextend16(idx_val);
        return this->gp[ecx];
    }

    std::uint32_t set_entry_ptr(std::uint32_t ptr) {
        this->gp[eax] = ptr;
        return ptr;
    }

    void blend_adjacent_samples(std::uint32_t b0, std::uint32_t b1) {
        auto &x = this->s.xmm;
        x[0] = _mm_cvtsi32_ss(x[0], static_cast<std::int32_t>(b0));
        x[0] = ordered_mul_ss(x[0], x[1]);
        x[4] = x[3];
        x[4] = _mm_sub_ss(x[4], x[2]);
        x[0] = ordered_mul_ss(x[0], x[4]);
        x[4] = _mm_cvtsi32_ss(x[4], static_cast<std::int32_t>(b1));
        x[4] = ordered_mul_ss(x[4], x[1]);
        x[4] = ordered_mul_ss(x[4], x[2]);
        x[0] = ordered_add_ss(x[0], x[4]);
    }

    void clamp_and_finish() {
        auto &x = this->s.xmm;
        auto &gp = this->gp;
        x[1] = _mm_xor_ps(x[1], x[1]);
        this->flags.scalar_compare(x[1], x[0], false);
        gp[esi] = this->pop(0x17f97au);
        if (!this->flags.cf && !this->flags.zf) {
            this->reached(Branch::output_below_zero);
            x[0] = x[1];
            gp[esp] = this->flags.plus(gp[esp], logic::frame_size, 4);
            this->ret(0x17f983u, 0u);
            this->publish(0x17f983u);
            return;
        }
        this->flags.scalar_compare(x[0], x[3], false);
        if (!this->flags.cf && !this->flags.zf) {
            this->reached(Branch::output_above_one);
            x[0] = x[3];
        } else {
            this->reached(Branch::output_in_range);
        }
        finish_early();
    }

    void finish_early() {
        auto &gp = this->gp;
        gp[esp] = this->flags.plus(gp[esp], logic::frame_size, 4);
        this->ret(0x17f98fu, 0u);
        this->publish(0x17f98fu);
    }

    void run() {
        Memory<Adapter> memory{*this};
        logic::sample_curve_table(memory, *this);
    }
};

template<class State>
void sample_identity_curve(State &s) {
    auto at = [&](std::uint32_t pc) { s.instruction_literal(pc); };
    auto &x = s.xmm;
    auto &gp = s.gp;
    auto &flags = s.flags;
    at(0x17f8a0u); x[1] = _mm_setzero_ps();
    at(0x17f8a3u); gp[esp] = flags.minus(gp[esp], logic::frame_size, 4);
    at(0x17f8a6u); flags.scalar_compare(x[1], x[0], false);
    at(0x17f8a9u);
    bool clamp = !(flags.cf || flags.zf);
    if (!clamp) {
        at(0x17f8abu);
        x[1] = _mm_set_ss(fp_math::f(fp_math::r(s.memory, 0x46a0d0u, 4)));
        at(0x17f8b3u); flags.scalar_compare(x[0], x[1], false);
        at(0x17f8b6u);
        clamp = !(flags.cf || flags.zf);
    }
    if (clamp) {
        at(0x17f8b8u); x[0] = x[1];
    }
    at(0x17f8bbu); flags.logic(gp[eax] & 0xffffu, 2);
    at(0x17f8beu);
    at(0x17f98cu); gp[esp] = flags.plus(gp[esp], logic::frame_size, 4);
    at(0x17f98fu); s.pop();
}

template<class State, class Reference, class Fmod>
bool bridge(State &s, Reference reference, Fmod fmod_child) {
    if constexpr (requires { s.instruction_literal(0u); }) {
        if (s.image == SourcePhysicsContactImage::TitleUpdate15 && !(s.gp[eax] & 0xffffu) &&
            !reference_mode() && !verify_mode()) {
            sample_identity_curve(s);
            return true;
        }
    }
    return run_owner(s, 0x17f8a0u, 0x17f98fu, reference_mode(), verify_mode(), coverage(), summary(),
        reference, [&](State &v, std::uint32_t *cursor, Trace<State> *trace) {
            return Adapter<State, Fmod>{v, cursor, trace, fmod_child};
        });
}

} // namespace halo2::native_curve_table_sample_detail
