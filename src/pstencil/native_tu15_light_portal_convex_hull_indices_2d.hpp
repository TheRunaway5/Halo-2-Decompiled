#pragma once
// Boundary adapter for 2D gift-wrapping convex hull index builder, 243140
// (native_tu15_light_portal_convex_hull_indices_2d_systems.hpp).
// ABI: __stdcall([ESP+4]=count, [ESP+8]=vec2[], [ESP+C]=out_indices[]), RET 12.
// HALO2_REFERENCE_LIGHT_PORTAL_CONVEX_HULL_INDICES_2D=1 restores the translated body.
// HALO2_VERIFY_LIGHT_PORTAL_CONVEX_HULL_INDICES_2D=1 records the native run and replays
// the unmodified translated body against it.
#include "pstencil/native_tu15_light_portal_convex_hull_indices_2d_systems.hpp"
#include "gameplay/native_tu15_small_queries_common.hpp"
#include "physics/runtime/physics_solver_internal.hpp"
#include <bit>
#include <cmath>
#include <cstdint>
#include <stdexcept>
#include <xmmintrin.h>

namespace halo2::native_light_portal_convex_hull_indices_2d_detail {
using native_object_tick_detail::Trace;
using namespace native_object_tick_detail::boundary;
using native_small_queries_detail::flag;
using native_small_queries_detail::VerifySummary;
using native_small_queries_detail::run_owner;
namespace logic = halo2::native_light_portal_convex_hull_indices_2d;
using Outcome = logic::light_portal_convex_hull_indices_2d::Outcome;

inline bool reference_mode() {
    static const bool v = flag("HALO2_REFERENCE_LIGHT_PORTAL_CONVEX_HULL_INDICES_2D");
    return v;
}
inline bool verify_mode() {
    static const bool v = flag("HALO2_VERIFY_LIGHT_PORTAL_CONVEX_HULL_INDICES_2D");
    return v;
}
enum Branch : unsigned {
    non_2d_degenerate,
    closed_by_index_match,
    closed_by_epsilon_proximity,
    max_iters_no_duplicate,
    max_iters_dedup_cycle,
    branch_count,
};
static_assert(unsigned(Outcome::max_iters_dedup_cycle) + 1u == Branch::branch_count);
inline std::atomic<std::uint64_t> &coverage() { static std::atomic<std::uint64_t> v{0}; return v; }
inline VerifySummary &summary() { static VerifySummary v{"Light portal convex hull indices 2D"}; return v; }

inline std::uint32_t single_spill(long double x, std::uint16_t &status) {
#if (defined(__i386__) || defined(__x86_64__)) && !defined(_MSC_VER)
    float result;
    std::uint16_t actual;
    asm volatile("fldt %2\n\tfstps %0\n\tfnstsw %1"
                 : "=m"(result), "=m"(actual) : "m"(x) : "st");
    status = std::uint16_t((status & ~0x200u) | (actual & 0x200u));
    return std::bit_cast<std::uint32_t>(result);
#else
    throw std::runtime_error("Required TU1.5 FSTP32 backend unavailable");
#endif
}

inline long double fpatan_ext(long double y, long double x) {
#if (defined(__i386__) || defined(__x86_64__)) && !defined(_MSC_VER)
    long double result;
    asm volatile("fpatan" : "=t"(result) : "0"(x), "u"(y) : "st(1)");
    return result;
#else
    throw std::runtime_error("Required TU1.5 FPATAN backend unavailable");
#endif
}

template<class State, class Route>
struct Adapter : Port<State> {
    static void set_low_word(std::uint32_t &reg, std::uint32_t v) { reg = (reg & 0xffff0000u) | (v & 0xffffu); }
    Route &route;
    std::uint32_t ret_pc = 0x2433d4u;

    Adapter(State &s, std::uint32_t *c, Trace<State> *t, Route &r)
        : Port<State>(s, c, t, {}), route(r) {}

    static float as_f32(std::uint32_t bits) { return std::bit_cast<float>(bits); }
    static std::uint32_t as_u32(float v) { return std::bit_cast<std::uint32_t>(v); }
    static long double ext_f32(std::uint32_t bits) { return static_cast<long double>(as_f32(bits)); }
    static std::uint32_t sign_extend16(std::uint32_t v) {
        return std::uint32_t(std::int32_t(std::int16_t(v & 0xffffu)));
    }

    bool prologue_and_check_2d() {
        auto &gp = this->gp;
        auto &flags = this->flags;
        gp[esp] = flags.minus(gp[esp], logic::kFrameBytes, 4);
        this->push(0x243143u, gp[ebx]);
        gp[ebx] = this->read(0x243144u, 0x1cu + gp[esp], 4);
        this->push(0x243148u, gp[ebp]);
        gp[ebp] = this->read(0x243149u, 0x28u + gp[esp], 4);
        this->push(0x24314du, gp[esi]);
        gp[esi] = this->read(0x24314eu, 0x28u + gp[esp], 4);
        this->push(0x243152u, gp[edi]);
        gp[edi] = gp[esi];
        this->store(0x243155u, 0x10u + gp[esp], 4, 0u);
        this->call_routed(route, 0x24315du, 0x243162u, logic::kPointSetDimTarget);
        flags.minus(gp[eax] & 0xffffu, 2u, 2);
        if (flags.zf) return true;
        set_low_word(gp[eax], this->read(0x243441u, 0x10u + gp[esp], 2));
        gp[edi] = this->pop(0x243446u);
        gp[esi] = this->pop(0x243447u);
        gp[ebp] = this->pop(0x243448u);
        gp[ebx] = this->pop(0x243449u);
        gp[esp] = flags.plus(gp[esp], logic::kFrameBytes, 4);
        ret_pc = 0x24344du;
        return false;
    }

    void find_lowest_leftmost_anchor() {
        auto &gp = this->gp;
        auto &flags = this->flags;
        auto &xmm = this->s.xmm;
        xmm[0] = _mm_xor_ps(xmm[0], xmm[0]);
        xmm[2] = _mm_set_ss(as_f32(this->read(0x24316fu, logic::globals::kLargeFloat, 4)));
        xmm[6] = _mm_set_ss(as_f32(this->read(0x243177u, logic::globals::kEpsilonFloat, 4)));
        gp[edi] = this->read(0x24317fu, 0x28u + gp[esp], 4);
        gp[edx] = gp[ebx];
        gp[ecx] = flags.logic(0u, 4);
        flags.logic(gp[edx] & 0xffffu, 2);
        this->store(0x24318au, 0x1cu + gp[esp], 4, as_u32(_mm_cvtss_f32(xmm[0])));
        this->store(0x243190u, 0x30u + gp[esp], 1, 0u);
        xmm[0] = xmm[2];
        xmm[1] = xmm[2];
        if (!flags.zf && (flags.sf == flags.of)) {
            gp[eax] = 4u + gp[esi];
            do {
                bool take = false;
                xmm[3] = _mm_sub_ss(xmm[0], xmm[6]);
                flags.scalar_compare(xmm[3], _mm_set_ss(as_f32(this->read(0x2431a7u, gp[eax], 4))), false);
                if (!flags.cf && !flags.zf) {
                    take = true;
                } else {
                    flags.scalar_compare(xmm[0], _mm_set_ss(as_f32(this->read(0x2431acu, gp[eax], 4))), false);
                    if (!flags.cf && !flags.zf) {
                        xmm[3] = _mm_add_ss(xmm[1], xmm[6]);
                        flags.scalar_compare(xmm[3], _mm_set_ss(as_f32(this->read(0x2431b8u, 0xfffffffcu + gp[eax], 4))), false);
                        if (!flags.cf && !flags.zf) take = true;
                    }
                    if (!take) {
                        xmm[3] = _mm_add_ss(xmm[0], xmm[6]);
                        flags.scalar_compare(xmm[3], _mm_set_ss(as_f32(this->read(0x2431c5u, gp[eax], 4))), false);
                        if (!flags.cf && !flags.zf) {
                            xmm[3] = _mm_sub_ss(xmm[1], xmm[6]);
                            flags.scalar_compare(xmm[3], _mm_set_ss(as_f32(this->read(0x2431d1u, 0xfffffffcu + gp[eax], 4))), false);
                            if (!flags.cf && !flags.zf) take = true;
                        }
                    }
                }
                if (take) {
                    xmm[1] = _mm_set_ss(as_f32(this->read(0x2431d7u, 0xfffffffcu + gp[eax], 4)));
                    xmm[0] = _mm_set_ss(as_f32(this->read(0x2431dcu, gp[eax], 4)));
                    gp[edi] = gp[ecx];
                }
                gp[ecx] = flags.increment(gp[ecx], 4, false);
                gp[eax] = flags.plus(gp[eax], 8u, 4);
                flags.minus(gp[ecx] & 0xffffu, gp[edx] & 0xffffu, 2);
            } while (flags.sf != flags.of);
        }
        xmm[5] = _mm_set_ss(as_f32(this->read(0x2431ebu, logic::globals::kNegEpsilonFloat, 4)));
    }

    // Returns 0 = closed by index match or no next, 1 = closed by epsilon proximity, 2 = hit max iters
    int run_jarvis_march() {
        auto &gp = this->gp;
        auto &flags = this->flags;
        auto &fp = this->s.fp;
        auto &xmm = this->s.xmm;

        for (;;) {
            gp[ebx] = this->read(0x243200u, 0x10u + gp[esp], 4);
            flags.minus(gp[ebx] & 0xffffu, this->read(0x243204u, 0x28u + gp[esp], 2), 2);
            if (flags.sf == flags.of) return 2;

            xmm[4] = _mm_set_ss(as_f32(this->read(0x24320fu, logic::globals::kMinInitDistFloat, 4)));
            gp[eax] = sign_extend16(gp[ebx]);
            this->store(0x24321au, gp[ebp] + gp[eax] * 2u, 2, gp[edi] & 0xffffu);
            gp[ebx] = flags.increment(gp[ebx], 4, false);
            gp[eax] = flags.logic(0u, 4);
            gp[edx] = flags.logic(gp[edx] | 0xffffffffu, 4);
            flags.minus(this->read(0x243225u, 0x28u + gp[esp], 2), gp[eax] & 0xffffu, 2);
            this->store(0x24322au, 0x10u + gp[esp], 4, gp[ebx]);
            this->store(0x24322eu, 0x18u + gp[esp], 4, as_u32(_mm_cvtss_f32(xmm[2])));
            xmm[1] = xmm[2];
            if (!flags.zf && (flags.sf == flags.of)) {
                gp[ecx] = sign_extend16(gp[edi]);
                gp[edi] = gp[esi] + gp[ecx] * 8u;
                gp[ecx] = gp[esi];
                do {
                    fp.push(ext_f32(this->read(0x243245u, gp[edi], 4)));
                    fp.status &= ~0x200u;
                    fp.st(0) = physics_step_detail::sub(fp.st(0), ext_f32(this->read(0x243247u, gp[ecx], 4)));
                    fp.push(ext_f32(this->read(0x243249u, 4u + gp[edi], 4)));
                    fp.status &= ~0x200u;
                    fp.st(0) = physics_step_detail::sub(fp.st(0), ext_f32(this->read(0x24324cu, 4u + gp[ecx], 4)));
                    fp.push(fp.st(0));
                    fp.status &= ~0x200u;
                    fp.st(0) = physics_step_detail::mul(fp.st(0), fp.st(1));
                    fp.push(fp.st(2));
                    fp.status &= ~0x200u;
                    fp.st(0) = physics_step_detail::mul(fp.st(0), fp.st(3));
                    fp.st(1) = physics_step_detail::add(fp.st(1), fp.st(0));
                    fp.pop();
                    fp.st(0) = physics_solver_detail::root(fp.st(0));
                    fp.st(2) = fp.st(0);
                    fp.status &= ~0x200u;
                    fp.pop();
                    fp.status &= ~0x200u;
                    fp.pop();
                    this->store(0x24325fu, 0x14u + gp[esp], 4, single_spill(fp.st(0), fp.status));
                    fp.pop();
                    fp.push(ext_f32(this->read(0x243263u, logic::globals::kMinDistFloat, 4)));
                    fp.status &= ~0x200u;
                    fp.push(ext_f32(this->read(0x243269u, 0x14u + gp[esp], 4)));
                    fp.status &= ~0x200u;
                    this->s.flags = flags;
                    this->s.compare_and_pop(fp.st(1));
                    flags = this->s.flags;
                    fp.status &= ~0x200u;
                    fp.pop();
                    if (!flags.cf && !flags.zf) {
                        fp.push(ext_f32(this->read(0x243277u, 4u + gp[ecx], 4)));
                        fp.status &= ~0x200u;
                        fp.st(0) = physics_step_detail::sub(fp.st(0), ext_f32(this->read(0x24327au, 4u + gp[edi], 4)));
                        fp.push(ext_f32(this->read(0x24327du, gp[ecx], 4)));
                        fp.status &= ~0x200u;
                        fp.st(0) = physics_step_detail::sub(fp.st(0), ext_f32(this->read(0x24327fu, gp[edi], 4)));
                        fp.st(1) = fpatan_ext(fp.st(1), fp.st(0));
                        fp.pop();
                        this->store(0x243283u, 0x20u + gp[esp], 4, single_spill(fp.st(0), fp.status));
                        fp.pop();
                        xmm[3] = _mm_set_ss(as_f32(this->read(0x243287u, 0x20u + gp[esp], 4)));
                        xmm[0] = _mm_sub_ss(xmm[3], _mm_set_ss(as_f32(this->read(0x243290u, 0x1cu + gp[esp], 4))));
                        flags.scalar_compare(xmm[5], xmm[0], false);
                        while (!flags.cf && !flags.zf) {
                            xmm[2] = _mm_set_ss(as_f32(this->read(0x2432a0u, logic::globals::kTwoPiFloat, 4)));
                            xmm[2] = _mm_add_ss(xmm[2], xmm[0]);
                            xmm[0] = xmm[2];
                            flags.scalar_compare(xmm[5], xmm[0], false);
                        }
                        xmm[2] = _mm_sub_ss(xmm[1], xmm[6]);
                        flags.scalar_compare(xmm[2], xmm[0], false);
                        xmm[2] = _mm_set_ss(as_f32(this->read(0x2432beu, 0x14u + gp[esp], 4)));
                        bool accept = false;
                        if (!flags.cf && !flags.zf) {
                            accept = true;
                        } else {
                            xmm[7] = _mm_add_ss(xmm[1], xmm[6]);
                            flags.scalar_compare(xmm[0], xmm[7], false);
                            if (flags.cf || flags.zf) {
                                set_low_word(gp[esi], this->read(0x2432d2u, gp[ebp], 2));
                                flags.minus(gp[eax] & 0xffffu, gp[esi] & 0xffffu, 2);
                                if (flags.zf) {
                                    gp[esi] = this->read(0x2432e5u, 0x2cu + gp[esp], 4);
                                    accept = true;
                                } else {
                                    flags.minus(gp[edx] & 0xffffu, gp[esi] & 0xffffu, 2);
                                    if (flags.zf) {
                                        gp[esi] = this->read(0x2432f9u, 0x2cu + gp[esp], 4);
                                    } else {
                                        flags.scalar_compare(xmm[2], xmm[4], false);
                                        if (!flags.cf && !flags.zf) {
                                            gp[esi] = this->read(0x2432e5u, 0x2cu + gp[esp], 4);
                                            accept = true;
                                        } else {
                                            gp[esi] = this->read(0x2432f9u, 0x2cu + gp[esp], 4);
                                        }
                                    }
                                }
                            }
                        }
                        if (accept) {
                            xmm[4] = xmm[2];
                            this->store(0x2432ecu, 0x18u + gp[esp], 4, as_u32(_mm_cvtss_f32(xmm[3])));
                            xmm[1] = xmm[0];
                            gp[edx] = gp[eax];
                        }
                    }
                    gp[eax] = flags.increment(gp[eax], 4, false);
                    gp[ecx] = flags.plus(gp[ecx], 8u, 4);
                    flags.minus(gp[eax] & 0xffffu, this->read(0x243301u, 0x28u + gp[esp], 2), 2);
                } while (flags.sf != flags.of);
                xmm[2] = _mm_set_ss(as_f32(this->read(0x24330cu, logic::globals::kLargeFloat, 4)));
                gp[ebx] = this->read(0x243314u, 0x10u + gp[esp], 4);
            }

            flags.minus(gp[edx] & 0xffffu, 0xffffu, 2);
            xmm[0] = _mm_set_ss(as_f32(this->read(0x24331cu, 0x18u + gp[esp], 4)));
            gp[edi] = gp[edx];
            this->store(0x243324u, 0x1cu + gp[esp], 4, as_u32(_mm_cvtss_f32(xmm[0])));
            if (flags.zf) return 0;

            set_low_byte(gp[eax], this->read(0x243330u, 0x30u + gp[esp], 1));
            flags.logic(gp[eax] & 0xffu, 1);
            if (flags.zf) {
                gp[ecx] = sign_extend16(this->read(0x243338u, gp[ebp], 2));
                gp[eax] = sign_extend16(gp[edx]);
                fp.push(ext_f32(this->read(0x24333fu, gp[esi] + gp[eax] * 8u, 4)));
                fp.status &= ~0x200u;
                gp[eax] = gp[esi] + gp[eax] * 8u;
                fp.st(0) = physics_step_detail::sub(fp.st(0), ext_f32(this->read(0x243345u, gp[esi] + gp[ecx] * 8u, 4)));
                gp[ecx] = gp[esi] + gp[ecx] * 8u;
                fp.st(0) = std::fabs(fp.st(0));
                fp.status &= ~0x200u;
                fp.push(ext_f32(this->read(0x24334du, logic::globals::kEpsilonFloat, 4)));
                fp.status &= ~0x200u;
                this->s.flags = flags;
                this->s.compare_and_pop(fp.st(1));
                flags = this->s.flags;
                fp.status &= ~0x200u;
                fp.pop();
                if (flags.cf || flags.zf) {
                    this->store(0x243374u, 0x30u + gp[esp], 1, 1u);
                } else {
                    fp.push(ext_f32(this->read(0x243359u, 4u + gp[eax], 4)));
                    fp.status &= ~0x200u;
                    this->store(0x24335cu, 0x30u + gp[esp], 1, 0u);
                    fp.st(0) = physics_step_detail::sub(fp.st(0), ext_f32(this->read(0x243361u, 4u + gp[ecx], 4)));
                    fp.st(0) = std::fabs(fp.st(0));
                    fp.status &= ~0x200u;
                    fp.push(ext_f32(this->read(0x243366u, logic::globals::kEpsilonFloat, 4)));
                    fp.status &= ~0x200u;
                    std::swap(fp.st(0), fp.st(1));
                    fp.status &= ~0x200u;
                    this->s.flags = flags;
                    this->s.compare_and_pop(fp.st(1));
                    flags = this->s.flags;
                    fp.status &= ~0x200u;
                    fp.pop();
                    if (!flags.cf) {
                        this->store(0x243374u, 0x30u + gp[esp], 1, 1u);
                    }
                }
            }

            set_low_word(gp[ecx], this->read(0x243379u, gp[ebp], 2));
            flags.minus(gp[edx] & 0xffffu, gp[ecx] & 0xffffu, 2);
            if (flags.zf) return 0;
            set_low_byte(gp[eax], this->read(0x243382u, 0x30u + gp[esp], 1));
            flags.logic(gp[eax] & 0xffu, 1);
            if (flags.zf) continue;

            gp[edx] = sign_extend16(gp[edx]);
            fp.push(ext_f32(this->read(0x243391u, gp[esi] + gp[edx] * 8u, 4)));
            fp.status &= ~0x200u;
            gp[ecx] = sign_extend16(gp[ecx]);
            fp.st(0) = physics_step_detail::sub(fp.st(0), ext_f32(this->read(0x243397u, gp[esi] + gp[ecx] * 8u, 4)));
            gp[eax] = gp[esi] + gp[edx] * 8u;
            gp[ecx] = gp[esi] + gp[ecx] * 8u;
            fp.st(0) = std::fabs(fp.st(0));
            fp.status &= ~0x200u;
            fp.push(ext_f32(this->read(0x2433a2u, logic::globals::kEpsilonFloat, 4)));
            fp.status &= ~0x200u;
            this->s.flags = flags;
            this->s.compare_and_pop(fp.st(1));
            flags = this->s.flags;
            fp.status &= ~0x200u;
            fp.pop();
            if (flags.cf || flags.zf) continue;

            fp.push(ext_f32(this->read(0x2433b2u, 4u + gp[eax], 4)));
            fp.status &= ~0x200u;
            fp.st(0) = physics_step_detail::sub(fp.st(0), ext_f32(this->read(0x2433b5u, 4u + gp[ecx], 4)));
            fp.st(0) = std::fabs(fp.st(0));
            fp.status &= ~0x200u;
            fp.push(ext_f32(this->read(0x2433bau, logic::globals::kEpsilonFloat, 4)));
            fp.status &= ~0x200u;
            this->s.flags = flags;
            this->s.compare_and_pop(fp.st(1));
            flags = this->s.flags;
            fp.status &= ~0x200u;
            fp.pop();
            if (flags.cf || flags.zf) continue;
            return 1;
        }
    }

    void epilogue_closed() {
        auto &gp = this->gp;
        gp[edi] = this->pop(0x2433cau);
        gp[esi] = this->pop(0x2433cbu);
        gp[ebp] = this->pop(0x2433ccu);
        set_low_word(gp[eax], gp[ebx]);
        gp[ebx] = this->pop(0x2433d0u);
        gp[esp] = this->flags.plus(gp[esp], logic::kFrameBytes, 4);
        ret_pc = 0x2433d4u;
    }

    bool scan_and_collapse_duplicate_cycle() {
        auto &gp = this->gp;
        auto &flags = this->flags;
        gp[edi] = flags.logic(0u, 4);
        flags.logic(gp[ebx] & 0xffffu, 2);
        if (flags.zf || (flags.sf != flags.of)) {
            epilogue_closed();
            return false;
        }
        for (;;) {
            gp[esi] = flags.logic(0u, 4);
            flags.logic(gp[edi] & 0xffffu, 2);
            bool found_dup = false;
            if (!flags.zf && (flags.sf == flags.of)) {
                gp[edx] = sign_extend16(gp[edi]);
                set_low_word(gp[eax], this->read(0x2433eau, gp[ebp] + gp[edx] * 2u, 2));
                do {
                    gp[ecx] = sign_extend16(gp[esi]);
                    flags.minus(this->read(0x2433f3u, gp[ebp] + gp[ecx] * 2u, 2), gp[eax] & 0xffffu, 2);
                    if (flags.zf) {
                        found_dup = true;
                        break;
                    }
                    gp[esi] = flags.increment(gp[esi], 4, false);
                    flags.minus(gp[esi] & 0xffffu, gp[edi] & 0xffffu, 2);
                } while (flags.sf != flags.of);
            }
            if (found_dup) {
                gp[ebx] = flags.minus(gp[edi], gp[esi], 4);
                gp[edx] = sign_extend16(gp[ebx]);
                gp[eax] = sign_extend16(gp[esi]);
                gp[edx] = flags.shift(gp[edx], 1u, 4);
                this->push(0x243427u, gp[edx]);
                gp[ecx] = gp[ebp] + gp[eax] * 2u;
                this->push(0x24342cu, gp[ecx]);
                this->push(0x24342du, gp[ebp]);
                this->store(0x24342eu, 0x1cu + gp[esp], 4, gp[ebx]);
                this->call_routed(route, 0x243432u, 0x243437u, logic::kMemmoveTarget);
                gp[esp] = flags.plus(gp[esp], 0xcu, 4);
                flags.minus(gp[esi] & 0xffffu, gp[edi] & 0xffffu, 2);
                if (flags.sf != flags.of) {
                    epilogue_closed();
                    return true;
                }
            } else {
                gp[ebx] = this->read(0x243400u, 0x10u + gp[esp], 4);
            }
            gp[edi] = flags.increment(gp[edi], 4, false);
            flags.minus(gp[edi] & 0xffffu, gp[ebx] & 0xffffu, 2);
            if (flags.sf == flags.of) break;
        }
        gp[ebx] = this->read(0x24340au, 0x10u + gp[esp], 4);
        gp[edi] = this->pop(0x24340eu);
        gp[esi] = this->pop(0x24340fu);
        gp[ebp] = this->pop(0x243410u);
        set_low_word(gp[eax], gp[ebx]);
        gp[ebx] = this->pop(0x243414u);
        gp[esp] = flags.plus(gp[esp], logic::kFrameBytes, 4);
        ret_pc = 0x243418u;
        return false;
    }

    void run() {
        const auto outcome = logic::light_portal_convex_hull_indices_2d::build_indices(*this);
        this->reached(unsigned(outcome));
        this->ret(ret_pc, 12u);
        this->publish(ret_pc);
    }
};

template<class State, class Reference, class Route>
inline bool bridge(State &s, Reference &&reference, Route &&route) {
    return run_owner(
        s, 0x243140u, 0x24344du, reference_mode(), verify_mode(), coverage(), summary(),
        std::forward<Reference>(reference),
        [&](State &v, std::uint32_t *c, Trace<State> *t) {
            return Adapter<State, std::decay_t<Route>>{v, c, t, route};
        });
}
} // namespace halo2::native_light_portal_convex_hull_indices_2d_detail
