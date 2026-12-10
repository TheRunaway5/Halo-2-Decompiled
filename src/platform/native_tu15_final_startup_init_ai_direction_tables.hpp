#pragma once
// Boundary adapter for final startup init AI direction tables (29BE40).
#include "gameplay/native_tu15_small_queries_common.hpp"
#include "physics/runtime/native_tu15_matrix_leaves.hpp"
#include "physics/runtime/physics_world_runtime_internal.hpp"
#include "platform/native_tu15_final_startup_init_ai_direction_tables_systems.hpp"
#include <atomic>
#include <bit>
#include <cstdint>
#include <stdexcept>
#include <xmmintrin.h>

namespace halo2::native_final_startup_init_ai_direction_tables_detail {
using native_object_tick_detail::Trace;
using namespace native_object_tick_detail::boundary;
using native_small_queries_detail::flag;
using native_small_queries_detail::run_owner;
using native_small_queries_detail::VerifySummary;
using native_tu15_leaves::ordered_mul_ss;
namespace logic = halo2::native_final_startup_init_ai_direction_tables;
namespace fp_math = halo2::physics_step_detail;
using Access = logic::Access;

inline bool reference_mode() { static const bool v = flag("HALO2_REFERENCE_FINAL_STARTUP_INIT_AI_DIRECTION_TABLES"); return v; }
inline bool verify_mode() { static const bool v = flag("HALO2_VERIFY_FINAL_STARTUP_INIT_AI_DIRECTION_TABLES"); return v; }

enum Branch : unsigned { tables_generated, branch_count };

inline std::atomic<std::uint64_t> &coverage() { static std::atomic<std::uint64_t> v{0}; return v; }
inline VerifySummary &summary() { static VerifySummary v{"Final startup init AI direction tables"}; return v; }

inline long double x87_fsin(long double x, std::uint16_t &status) {
#if (defined(__i386__) || defined(__x86_64__)) && !defined(_MSC_VER)
    long double result;
    asm volatile("fsin\n\tfnstsw %1" : "=t"(result), "=m"(status) : "0"(x));
    return result;
#else
    (void)x; (void)status;
    throw std::runtime_error("Required TU1.5 FSIN backend unavailable");
#endif
}

inline long double x87_fcos(long double x, std::uint16_t &status) {
#if (defined(__i386__) || defined(__x86_64__)) && !defined(_MSC_VER)
    long double result;
    asm volatile("fcos\n\tfnstsw %1" : "=t"(result), "=m"(status) : "0"(x));
    return result;
#else
    (void)x; (void)status;
    throw std::runtime_error("Required TU1.5 FCOS backend unavailable");
#endif
}

inline std::uint32_t x87_single_spill(long double x, std::uint16_t &status) {
#if (defined(__i386__) || defined(__x86_64__)) && !defined(_MSC_VER)
    float result;
    std::uint16_t actual;
    asm volatile("fldt %2\n\tfstps %0\n\tfnstsw %1"
                 : "=m"(result), "=m"(actual) : "m"(x) : "st");
    status = static_cast<std::uint16_t>((status & ~0x200u) | (actual & 0x200u));
    return std::bit_cast<std::uint32_t>(result);
#else
    (void)x; (void)status;
    throw std::runtime_error("Required TU1.5 FSTP32 backend unavailable");
#endif
}

inline constexpr std::uint32_t sites[]{
    0x29be40u, 0x29be60u, 0x29be66u, 0x29be6du, 0x29be78u, 0x29be80u, 0x29be86u, 0x29be90u,
    0x29be95u, 0x29be9bu, 0x29bea1u, 0x29bea6u, 0x29beacu, 0x29beb2u, 0x29beb7u, 0x29bebau,
    0x29bebfu, 0x29bec4u, 0x29bec9u, 0x29bed0u, 0x29bef0u, 0x29bef6u, 0x29bf11u, 0x29bf15u,
    0x29bf1bu, 0x29bf23u, 0x29bf27u, 0x29bf30u, 0x29bf32u, 0x29bf39u, 0x29bf45u, 0x29bf54u,
    0x29bf57u, 0x29bf5cu, 0x29bf5fu, 0x29bf68u, 0x29bf6du, 0x29bf76u, 0x29bf82u, 0x29bf87u,
    0x29bf90u, 0x29bf95u, 0x29bf9eu, 0x29bfa3u,
};
static_assert(sizeof(sites) / sizeof(sites[0]) == unsigned(Access::step_dir_az_overwrite) + 1u);

template<class State>
struct Adapter : Port<State> {
    Adapter(State &s, std::uint32_t *c, Trace<State> *t) : Port<State>(s, c, t, {}) {}

    std::uint32_t instruction(Access a, std::uint32_t) const { return sites[unsigned(a)]; }
    std::uint32_t esp_off(std::uint32_t off) const { return this->gp[Register::esp] + off; }
    std::uint32_t current_eax() const { return this->gp[Register::eax]; }
    std::uint32_t current_ecx() const { return this->gp[Register::ecx]; }
    std::uint32_t current_edx() const { return this->gp[Register::edx]; }
    std::uint32_t current_esi() const { return this->gp[Register::esi]; }
    std::uint32_t xmm_bits(unsigned idx) const { return std::bit_cast<std::uint32_t>(_mm_cvtss_f32(this->s.xmm[idx])); }
    bool loop_not_done() const { return !this->flags.zf; }

    void init_sector_loop(std::uint32_t one_bits) {
        auto &gp = this->gp;
        this->s.xmm[0] = _mm_set_ss(fp_math::f(one_bits));
        this->s.xmm[2] = _mm_xor_ps(this->s.xmm[2], this->s.xmm[2]);
        gp[Register::esp] = this->flags.minus(gp[Register::esp], logic::frame_bytes, 4);
        gp[Register::eax] = logic::sector_out_base_addr;
        gp[Register::ecx] = this->flags.logic(gp[Register::ecx] ^ gp[Register::ecx], 4);
        gp[Register::edx] = logic::sector_count;
    }
    void fp_push_f32(std::uint32_t bits) { this->s.fp.push(fp_math::ext(fp_math::f(bits))); }
    void fp_sin_st0() {
        std::uint16_t status{};
        this->s.fp.st(0) = x87_fsin(this->s.fp.st(0), status);
        this->s.fp.status = static_cast<std::uint16_t>((this->s.fp.status & ~0x600u) | (status & 0x600u));
    }
    void fp_cos_st0() {
        std::uint16_t status{};
        this->s.fp.st(0) = x87_fcos(this->s.fp.st(0), status);
        this->s.fp.status = static_cast<std::uint16_t>((this->s.fp.status & ~0x600u) | (status & 0x600u));
    }
    std::uint32_t advance_sector_regs() {
        auto &gp = this->gp;
        gp[Register::ecx] = this->flags.plus(gp[Register::ecx], 4u, 4);
        gp[Register::eax] = this->flags.plus(gp[Register::eax], 0x1cu, 4);
        gp[Register::edx] = this->flags.increment(gp[Register::edx], 4, true);
        return gp[Register::ecx];
    }
    void fp_mul_st0_f32(std::uint32_t bits) {
        this->s.fp.st(0) = fp_math::mul(this->s.fp.st(0), fp_math::ext(fp_math::f(bits)));
    }
    void fp_dup_st0_and_sin() {
        this->s.fp.push(this->s.fp.st(0));
        fp_sin_st0();
    }
    std::uint32_t fp_spill_pop() {
        const auto v = x87_single_spill(this->s.fp.st(0), this->s.fp.status);
        this->s.fp.pop();
        return v;
    }
    void fp_push_st(unsigned idx) { this->s.fp.push(this->s.fp.st(idx)); }
    void fp_push_f32_mul_st1(std::uint32_t bits) {
        this->s.fp.push(fp_math::ext(fp_math::f(bits)));
        this->s.fp.st(0) = fp_math::mul(this->s.fp.st(0), this->s.fp.st(1));
    }
    void fp_drop() { this->s.fp.pop(); }
    void init_ring_outer_loop(std::uint32_t scale_bits) {
        auto &gp = this->gp;
        this->s.xmm[4] = _mm_set_ss(fp_math::f(scale_bits));
        this->push(0x29bed8u, gp[Register::ebx]);
        this->push(0x29bed9u, gp[Register::ebp]);
        this->push(0x29bedau, gp[Register::esi]);
        this->push(0x29bedbu, gp[Register::edi]);
        gp[Register::ebx] = logic::ring_dir_out_base_addr;
        gp[Register::esi] = this->flags.logic(gp[Register::esi] ^ gp[Register::esi], 4);
        gp[Register::ebp] = logic::ring_count;
    }
    void set_xmm0(std::uint32_t bits) { this->s.xmm[0] = _mm_set_ss(fp_math::f(bits)); }
    void set_xmm1(std::uint32_t bits) { this->s.xmm[1] = _mm_set_ss(fp_math::f(bits)); }
    void set_xmm3(std::uint32_t bits) { this->s.xmm[3] = _mm_set_ss(fp_math::f(bits)); }
    void init_ring_inner_regs() {
        auto &gp = this->gp;
        gp[Register::edx] = logic::ring_yaw_table_addr;
        gp[Register::eax] = logic::ring_unit_out_base_addr;
        gp[Register::ecx] = gp[Register::ebx];
        gp[Register::edi] = logic::ring_steps;
    }
    std::uint32_t mul_xmm2_xmm1() {
        this->s.xmm[5] = ordered_mul_ss(this->s.xmm[2], this->s.xmm[1]);
        return xmm_bits(5);
    }
    std::uint32_t mul_xmm2_xmm0() {
        this->s.xmm[5] = ordered_mul_ss(this->s.xmm[2], this->s.xmm[0]);
        return xmm_bits(5);
    }
    std::uint32_t mul_f32_xmm1(std::uint32_t bits) {
        this->s.xmm[5] = ordered_mul_ss(_mm_set_ss(fp_math::f(bits)), this->s.xmm[1]);
        return xmm_bits(5);
    }
    std::uint32_t mul_f32_xmm0(std::uint32_t bits) {
        this->s.xmm[5] = ordered_mul_ss(_mm_set_ss(fp_math::f(bits)), this->s.xmm[0]);
        return xmm_bits(5);
    }
    void advance_ring_inner_regs() {
        auto &gp = this->gp;
        gp[Register::edx] = this->flags.plus(gp[Register::edx], 4u, 4);
        gp[Register::eax] = this->flags.plus(gp[Register::eax], 0xcu, 4);
        gp[Register::ecx] = this->flags.plus(gp[Register::ecx], 0x38u, 4);
        gp[Register::edi] = this->flags.increment(gp[Register::edi], 4, true);
    }
    bool advance_ring_outer_regs() {
        auto &gp = this->gp;
        gp[Register::esi] = this->flags.plus(gp[Register::esi], 4u, 4);
        gp[Register::ebx] = this->flags.plus(gp[Register::ebx], 0x1cu, 4);
        gp[Register::ebp] = this->flags.increment(gp[Register::ebp], 4, true);
        return !this->flags.zf;
    }
    void epilogue_and_return() {
        this->reached(Branch::tables_generated);
        auto &gp = this->gp;
        gp[Register::edi] = this->pop(0x29bfb7u);
        gp[Register::esi] = this->pop(0x29bfb8u);
        gp[Register::ebp] = this->pop(0x29bfb9u);
        gp[Register::ebx] = this->pop(0x29bfbau);
        gp[Register::esp] = this->flags.plus(gp[Register::esp], logic::frame_bytes, 4);
        this->ret(0x29bfbeu, 0u);
        this->publish(0x29bfbeu);
    }
    using Port<State>::read;
    template<unsigned N, class A>
    std::uint32_t read(A a, std::uint32_t addr) {
        const auto v = Port<State>::read(this->instruction(a, addr), addr, N);
        if constexpr (requires(Adapter &self) { self.loaded(a, addr, N, v); }) this->loaded(a, addr, N, v);
        return v;
    }
    template<unsigned N, class A>
    void write(A a, std::uint32_t addr, std::uint32_t val) {
        Port<State>::store(this->instruction(a, addr), addr, N, val);
    }
    void run() {
        logic::Runtime::run(*this);
    }
};

template<class State, class Reference>
bool bridge(State &s, Reference reference) {
    return run_owner(s, 0x29be40u, 0x29bfbeu, reference_mode(), verify_mode(), coverage(), summary(), reference,
                     [&](State &v, std::uint32_t *c, Trace<State> *t) { return Adapter<State>(v, c, t); });
}

} // namespace halo2::native_final_startup_init_ai_direction_tables_detail
