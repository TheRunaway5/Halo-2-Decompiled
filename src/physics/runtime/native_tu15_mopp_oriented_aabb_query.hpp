#pragma once
// Boundary adapter for Havok MOPP oriented AABB query setup, 30A020
// (native_tu15_mopp_oriented_aabb_query_systems.hpp).
// ECX names the MOPP query cache; stack arguments are [EBP+8] code,
// [EBP+C] transform, [EBP+10] half_extents, [EBP+14] tolerance,
// [EBP+18] key_array (RET 20).
// HALO2_REFERENCE_MOPP_ORIENTED_AABB_QUERY=1 restores the translated body.
// HALO2_VERIFY_MOPP_ORIENTED_AABB_QUERY=1 verifies native execution against it.
#include "gameplay/native_tu15_small_queries_common.hpp"
#include "physics/runtime/native_tu15_mopp_oriented_aabb_query_systems.hpp"
#include "physics/runtime/native_tu15_packed_sse.hpp"
#include "physics/runtime/physics_contact_runtime_internal.hpp"
#include <iterator>

namespace halo2::native_mopp_oriented_aabb_query_detail {

using native_object_tick_detail::Trace;
using namespace native_object_tick_detail::boundary;
using native_small_queries_detail::flag;
using native_small_queries_detail::run_owner;
using native_small_queries_detail::VerifySummary;
namespace logic = halo2::native_mopp_oriented_aabb_query;
namespace fp_math = halo2::physics_step_detail;
using Access = logic::Access;

// 30A0B1..30A15F use FSUB/FMUL m32real for the six intervals. A
// separate FLD could raise the denormal exception when the bound is a
// NaN and can quiet a signaling NaN before arithmetic selects its payload.
template<bool Multiply>
inline long double memory_operand(long double lhs, std::uint32_t bits) {
#if (defined(__i386__) || defined(__x86_64__)) && !defined(_MSC_VER)
    long double value;
    if constexpr (Multiply)
        asm volatile("fldt %1\n\tfmuls %2\n\tfstpt %0" : "=m"(value) : "m"(lhs), "m"(bits) : "st");
    else
        asm volatile("fldt %1\n\tfsubs %2\n\tfstpt %0" : "=m"(value) : "m"(lhs), "m"(bits) : "st");
    return value;
#else
    const auto operand = fp_math::ext(fp_math::f(bits));
    return Multiply ? fp_math::mul(lhs, operand) : fp_math::sub(lhs, operand);
#endif
}

inline bool reference_mode() {
    static const bool value = flag("HALO2_REFERENCE_MOPP_ORIENTED_AABB_QUERY");
    return value;
}
inline bool verify_mode() {
    static const bool value = flag("HALO2_VERIFY_MOPP_ORIENTED_AABB_QUERY");
    return value;
}

enum Branch : unsigned {
    completed,
    branch_count,
};

inline std::atomic<std::uint64_t> &coverage() {
    static std::atomic<std::uint64_t> value{0};
    return value;
}
inline VerifySummary &summary() {
    static VerifySummary value{"MOPP oriented AABB query"};
    return value;
}

inline constexpr std::uint32_t sites[]{
    0x30a02au, 0x30a02du, 0x30a030u, 0x30a032u, 0x30a035u,
    0x30a038u, 0x30a03bu, 0x30a03eu, 0x30a045u, 0x30a049u,
    0x30a04cu, 0x30a050u, 0x30a067u, 0x30a075u, 0x30a088u,
    0x30a0a1u, 0x30a0a8u, 0x30a0adu, 0x30a0b1u, 0x30a0b6u,
    0x30a0bbu, 0x30a0beu, 0x30a0c2u, 0x30a0c6u, 0x30a0cau,
    0x30a0ceu, 0x30a0d3u, 0x30a0d6u, 0x30a0d9u, 0x30a0dbu,
    0x30a0deu, 0x30a0e2u, 0x30a0e6u, 0x30a0eau, 0x30a0eeu,
    0x30a0f3u, 0x30a0f6u, 0x30a0f9u, 0x30a0fcu, 0x30a0ffu,
    0x30a103u, 0x30a107u, 0x30a10bu, 0x30a10fu, 0x30a114u,
    0x30a117u, 0x30a11au, 0x30a11du, 0x30a120u, 0x30a124u,
    0x30a128u, 0x30a12cu, 0x30a130u, 0x30a135u, 0x30a138u,
    0x30a13bu, 0x30a13eu, 0x30a141u, 0x30a145u, 0x30a149u,
    0x30a14du, 0x30a151u, 0x30a156u, 0x30a159u, 0x30a15cu,
    0x30a15fu, 0x30a162u, 0x30a166u, 0x30a16au, 0x30a16eu,
    0x30a172u, 0x30a176u, 0x30a17au, 0x30a180u, 0x30a184u,
    0x30a188u, 0x30a18cu, 0x30a190u, 0x30a19bu, 0x30a19fu,
    0x30a1a4u, 0x30a1afu, 0x30a1b3u, 0x30a1b7u, 0x30a1bbu,
    0x30a1bfu, 0x30a1c3u, 0x30a1c7u,
};
static_assert(std::size(sites) == unsigned(Access::count));

template<class State, class Route>
struct Adapter : Port<State> {
    Route &route;

    Adapter(State &state, std::uint32_t *cursor, Trace<State> *trace, Route &route_in)
        : Port<State>(state, cursor, trace, {}), route(route_in) {}

    std::uint32_t instruction(Access access, std::uint32_t) const { return sites[unsigned(access)]; }

    void loaded(Access access, std::uint32_t, std::uint32_t value) {
        auto &gp = this->gp;
        using enum Access;
        switch (access) {
        case arg_code: gp[edx] = value; break;
        case arg_key_array:
        case arg_half_extents:
        case arg_tolerance:
        case arg_transform:
        case load_int_0:
        case cache_code_1:
        case load_int_1:
        case cache_code_2:
        case load_int_2:
        case cache_code_3:
        case load_int_3:
        case cache_code_4:
        case load_int_4:
        case cache_code_5:
        case load_int_5:
            gp[eax] = value;
            break;
        default: break;
        }
    }

    void loaded_vector(Access access, std::uint32_t, __m128 value) {
        using enum Access;
        switch (access) {
        case half_extents_vec: this->s.xmm[0] = value; break;
        case abs_mask_vec:
        case sign_mask_vec:
        case translation_vec:
            this->s.xmm[2] = value;
            break;
        case basis_z_vec:
        case basis_y_vec:
        case basis_x_vec:
            this->s.xmm[3] = value;
            break;
        default: break;
        }
    }

    void stored(Access, std::uint32_t, std::uint32_t) {}

    std::uint32_t cache_address() const { return this->gp[ecx]; }
    std::uint32_t arg(std::uint32_t offset) const { return this->gp[ebp] + offset; }
    std::uint32_t local(std::uint32_t offset) const { return this->gp[esp] + offset; }

    void open_frame() {
        auto &gp = this->gp;
        this->push(0x30a020u, gp[ebp]);
        gp[ebp] = gp[esp];
        gp[esp] = this->flags.logic(gp[esp] & 0xfffffff0u, 4);
        gp[esp] = this->flags.minus(gp[esp], 0x6cu, 4);
        this->push(0x30a029u, gp[esi]);
    }

    __m128 set_xmm(unsigned reg, __m128 value) { return this->s.xmm[reg] = value; }

    __m128 load_scalar_ss(Access access, std::uint32_t address) {
        const auto bits = this->read(sites[unsigned(access)], address, 4);
        return this->s.xmm[1] = _mm_set_ss(fp_math::f(bits));
    }

    void x87_push(std::uint32_t bits) { this->s.fp.push(fp_math::ext(fp_math::f(bits))); }
    void x87_sub(std::uint32_t bits) { this->s.fp.st(0) = memory_operand<false>(this->s.fp.st(0), bits); }
    void x87_mul(std::uint32_t bits) { this->s.fp.st(0) = memory_operand<true>(this->s.fp.st(0), bits); }

    void x87_spill_float(Access access, std::uint32_t address) {
        const auto pc = sites[unsigned(access)];
        this->at(pc);
        const auto bits = fp_math::u(fp_math::spill(this->s.fp.st(0)));
        this->store(pc, address, 4, bits);
        this->s.fp.pop();
    }

    void x87_spill_int(Access access, std::uint32_t address) {
        const auto pc = sites[unsigned(access)];
        this->at(pc);
        const auto bits = physics_contact_runtime_detail::integer_spill(this->s.fp.st(0), this->s.fp.status);
        this->store(pc, address, 4, bits);
        this->s.fp.pop();
    }

    std::uint32_t decrement_eax(std::uint32_t v) { return this->gp[eax] = this->flags.increment(v, 4, true); }
    std::uint32_t increment_eax(std::uint32_t v) { return this->gp[eax] = this->flags.increment(v, 4, false); }
    std::uint32_t increment_esi(std::uint32_t v) { return this->gp[esi] = this->flags.increment(v, 4, false); }
    std::uint32_t sign_extend16_to_esi(std::uint32_t raw) {
        return this->gp[esi] = std::uint32_t(std::int32_t(std::int16_t(raw & 0xffffu)));
    }
    std::uint32_t sar16_eax(std::uint32_t v) { return this->gp[eax] = this->flags.right(v, 0x10u, 4, true); }
    std::uint32_t add_edx(std::uint32_t v, std::uint32_t imm) { return this->gp[edx] = this->flags.plus(v, imm, 4); }
    std::uint32_t zero_eax() { return this->gp[eax] = this->flags.logic(0u, 4); }

    void push_code_data(std::uint32_t code_data) { this->push(0x30a1a3u, code_data); }
    void push_vars_pointer() {
        this->gp[edx] = this->gp[esp] + 0x34u;
        this->push(0x30a1aeu, this->gp[edx]);
    }

    void traverse_mopp() {
        this->call_routed(route, 0x30a1cbu, 0x30a1d0u, logic::mopp_traverse_aabb);
    }

    void finish() {
        auto &gp = this->gp;
        gp[esi] = this->pop(0x30a1d0u);
        gp[esp] = gp[ebp];
        gp[ebp] = this->pop(0x30a1d3u);
        this->ret(0x30a1d4u, 20u);
        this->reached(Branch::completed);
        this->publish(0x30a1d4u);
    }

    void run() {
        Memory<Adapter> memory{*this};
        logic::run(memory, *this);
    }
};

template<class State, class Reference, class Route>
bool bridge(State &s, Reference reference, Route route) {
    return run_owner(s, 0x30a020u, 0x30a1d4u, reference_mode(), verify_mode(), coverage(), summary(),
                     reference, [&](State &v, std::uint32_t *cursor, Trace<State> *trace) {
                         return Adapter<State, Route>{v, cursor, trace, route};
                     });
}

} // namespace halo2::native_mopp_oriented_aabb_query_detail
