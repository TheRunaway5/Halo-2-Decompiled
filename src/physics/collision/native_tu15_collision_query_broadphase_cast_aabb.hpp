#pragma once
// Boundary adapter for Havok 3-axis sweep-and-prune broadphase castAabb, 2EE660.
// ABI: __thiscall(broadphase=ECX, input=[EBP+8], collector=[EBP+C]), RET 8.
#include "physics/collision/native_tu15_collision_query_broadphase_cast_aabb_systems.hpp"
#include "gameplay/native_tu15_small_queries_common.hpp"
#include "physics/runtime/native_tu15_packed_sse.hpp"
#include <bit>
#include <cmath>
#include <cstdint>
#include <stdexcept>
#include <utility>
#include <xmmintrin.h>

namespace halo2::native_collision_query_broadphase_cast_aabb_detail {
using native_object_tick_detail::Trace;
using namespace native_object_tick_detail::boundary;
using native_small_queries_detail::flag;
using native_small_queries_detail::VerifySummary;
using native_small_queries_detail::run_owner;
namespace logic = halo2::native_collision_query_broadphase_cast_aabb;
using Outcome = logic::collision_query_broadphase_cast_aabb::Outcome;

inline bool reference_mode() {
    static const bool v = flag("HALO2_REFERENCE_COLLISION_QUERY_BROADPHASE_CAST_AABB");
    return v;
}
inline bool verify_mode() {
    static const bool v = flag("HALO2_VERIFY_COLLISION_QUERY_BROADPHASE_CAST_AABB");
    return v;
}
enum Branch : unsigned {
    initial_overlap_only,
    forward_sweep_and_dda_hit,
    backward_sweep_and_dda,
    dda_enter_step_advance,
    dda_exit_sentinel,
    dda_enter_sentinel,
    branch_count,
};
static_assert(unsigned(Outcome::dda_enter_sentinel) + 1u == Branch::branch_count);
inline std::atomic<std::uint64_t> &coverage() { static std::atomic<std::uint64_t> v{0}; return v; }
inline VerifySummary &summary() { static VerifySummary v{"Collision query broadphase castAabb"}; return v; }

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

inline long double x87_divide(long double a, long double b) {
    volatile long double z = a / b;
    return z;
}

template<class State, class Route>
struct Adapter : Port<State> {
    Route &route;
    Adapter(State &s, std::uint32_t *c, Trace<State> *t, Route &r)
        : Port<State>(s, c, t, {}), route(r) {}

    static float as_f32(std::uint32_t bits) { return std::bit_cast<float>(bits); }
    static long double ext_f32(std::uint32_t bits) { return static_cast<long double>(as_f32(bits)); }
    static long double ext_i32(std::uint32_t bits) { return static_cast<long double>(std::bit_cast<std::int32_t>(bits)); }
    static void set_low_word(std::uint32_t &reg, std::uint32_t val) {
        reg = (reg & 0xffff0000u) | (val & 0xffffu);
    }

    void prologue_quantize_and_alloc() {
        auto &gp = this->gp;
        auto &flags = this->flags;
        auto &xmm = this->s.xmm;
        const auto fs = this->s.fs_base;

        this->push(0x2ee660u, gp[ebp]);
        gp[ebp] = gp[esp];
        gp[esp] = flags.logic(gp[esp] & 0xfffffff0u, 4);
        this->push(0x2ee666u, 0xffffffffu);
        this->push(0x2ee668u, logic::kSehHandler);
        gp[eax] = this->read(0x2ee66du, fs, 4);
        this->push(0x2ee673u, gp[eax]);
        this->store(0x2ee674u, fs, 4, gp[esp]);
        gp[esp] = flags.minus(gp[esp], logic::kFrameBytes, 4);
        this->push(0x2ee681u, gp[ebx]);
        this->push(0x2ee682u, gp[esi]);
        this->push(0x2ee683u, gp[edi]);
        gp[edi] = gp[ecx];
        this->store(0x2ee686u, gp[esp] + 0x64u, 4, gp[edi]);

        xmm[5] = this->read_vector(0x2ee68au, logic::globals::kQuantizeMax);
        xmm[4] = this->read_vector(0x2ee691u, logic::globals::kQuantizeMin);
        xmm[6] = this->read_vector(0x2ee698u, logic::globals::kQuantizeBias);
        gp[ebx] = this->read(0x2ee69fu, gp[ebp] + 8u, 4);
        xmm[2] = this->read_vector(0x2ee6a2u, gp[ebx] + 0x20u);
        xmm[1] = this->read_vector(0x2ee6a6u, gp[ebx]);
        xmm[3] = this->read_vector(0x2ee6a9u, gp[edi] + 0x10u);
        xmm[0] = xmm[1];
        xmm[0] = _mm_sub_ps(xmm[0], xmm[2]);
        this->store_vector(0x2ee6b3u, gp[esp] + 0xb0u, xmm[0]);
        xmm[0] = native_packed_sse::add(xmm[0], xmm[3]);
        xmm[1] = native_packed_sse::add(xmm[1], xmm[2]);
        xmm[2] = this->read_vector(0x2ee6c1u, gp[edi] + 0x30u);
        xmm[0] = native_packed_sse::multiply(xmm[0], xmm[2]);
        gp[eax] = gp[edi] + 0x30u;
        xmm[0] = _mm_min_ps(xmm[0], xmm[5]);
        this->store(0x2ee6ceu, gp[esp] + 0x18u, 4, gp[eax]);
        xmm[0] = _mm_max_ps(xmm[0], xmm[4]);
        xmm[0] = native_packed_sse::add(xmm[0], xmm[6]);
        this->store_vector(0x2ee6d8u, gp[esp] + 0x50u, xmm[0]);

        gp[eax] = this->read(0x2ee6ddu, gp[esp] + 0x50u, 4);
        gp[esi] = this->read(0x2ee6e1u, gp[esp] + 0x5cu, 4);
        gp[ecx] = this->read(0x2ee6e5u, gp[esp] + 0x54u, 4);
        gp[edx] = this->read(0x2ee6e9u, gp[esp] + 0x58u, 4);
        gp[eax] = flags.right(gp[eax], 7u, 4, false);
        gp[eax] &= 0xffffu;
        gp[esi] = flags.right(gp[esi], 7u, 4, false);
        this->store(0x2ee6f6u, gp[esp] + 0x30u, 4, gp[eax]);
        this->store_vector(0x2ee6fau, gp[esp] + 0xe0u, xmm[1]);
        gp[ecx] = flags.right(gp[ecx], 7u, 4, false);
        gp[eax] = gp[esi] & 0xffffu;
        gp[ecx] &= 0xffffu;
        xmm[1] = native_packed_sse::add(xmm[1], xmm[3]);
        xmm[1] = native_packed_sse::multiply(xmm[1], xmm[2]);
        xmm[0] = xmm[1];
        xmm[0] = _mm_min_ps(xmm[0], xmm[5]);
        this->store(0x2ee717u, gp[esp] + 0x3cu, 4, gp[eax]);
        xmm[0] = _mm_max_ps(xmm[0], xmm[4]);
        gp[edx] = flags.right(gp[edx], 7u, 4, false);
        this->store(0x2ee721u, gp[esp] + 0x34u, 4, gp[ecx]);
        xmm[0] = native_packed_sse::add(xmm[0], xmm[6]);
        this->store_vector(0x2ee728u, gp[esp] + 0x50u, xmm[0]);

        gp[eax] = this->read(0x2ee72du, gp[esp] + 0x50u, 4);
        gp[ecx] = this->read(0x2ee731u, gp[esp] + 0x54u, 4);
        gp[edx] &= 0xffffu;
        gp[eax] = flags.right(gp[eax], 7u, 4, false);
        this->store(0x2ee73bu, gp[esp] + 0x4eu, 2, gp[esi] & 0xffffu);
        gp[esi] = this->read(0x2ee740u, gp[esp] + 0x5cu, 4);
        gp[ecx] = flags.right(gp[ecx], 7u, 4, false);
        gp[eax] &= 0xffffu;
        this->store(0x2ee74au, gp[esp] + 0x38u, 4, gp[edx]);
        gp[edx] = this->read(0x2ee74eu, gp[esp] + 0x58u, 4);
        gp[ecx] &= 0xffffu;
        gp[esi] = flags.right(gp[esi], 7u, 4, false);
        this->store(0x2ee758u, gp[esp] + 0x20u, 4, gp[eax]);
        gp[eax] = gp[esi] & 0xffffu;
        gp[edx] = flags.right(gp[edx], 7u, 4, false);
        this->store(0x2ee762u, gp[esp] + 0x4eu, 2, gp[esi] & 0xffffu);
        gp[esi] = this->read(0x2ee767u, gp[edi] + 0x44u, 4);
        this->store(0x2ee76au, gp[esp] + 0x24u, 4, gp[ecx]);
        gp[edx] &= 0xffffu;
        gp[ecx] = gp[esi] + 0x10u;
        this->push(0x2ee774u, gp[ecx]);
        gp[ecx] = gp[esp] + 0xd0u;
        this->store(0x2ee77cu, gp[esp] + 0x2cu, 4, gp[edx]);
        this->store(0x2ee780u, gp[esp] + 0x30u, 4, gp[eax]);
        this->call_routed(route, 0x2ee784u, 0x2ee789u, logic::kTempAllocTarget);

        gp[eax] = this->read(0x2ee789u, gp[esp] + 0xccu, 4);
        gp[edx] = flags.logic(gp[edx] ^ gp[edx], 4);
        gp[esi] = flags.right(gp[esi], 4u, 4, true);
        flags.minus(gp[esi], gp[edx], 4);
        this->store(0x2ee797u, gp[esp] + 0x12cu, 4, gp[edx]);
        xmm[0] = _mm_xor_ps(xmm[0], xmm[0]);
        if (flags.sf == flags.of) {
            gp[esi] = flags.increment(gp[esi], 4, false);
            for (;;) {
                gp[ecx] = gp[eax];
                gp[eax] = flags.plus(gp[eax], 0x10u, 4);
                gp[esi] = flags.increment(gp[esi], 4, true);
                this->store_vector(0x2ee7aau, gp[ecx], xmm[0]);
                if (flags.zf) break;
            }
        }
    }

    logic::SweepSummary sweep_initial_axes() {
        auto &gp = this->gp;
        auto &flags = this->flags;
        logic::SweepSummary summary{};

        gp[ebx] = this->read(0x2ee7afu, gp[ebx] + 0x30u, 4);
        flags.minus(gp[ebx], gp[edx], 4);
        if (!flags.zf) {
            gp[edi] = gp[ebx];
        } else {
            gp[edi] = flags.plus(gp[edi], 0x4cu, 4);
        }
        gp[esi] = this->read(0x2ee7bdu, gp[esp] + 0xccu, 4);
        gp[ecx] = 1u;
        this->store(0x2ee7c9u, gp[esp] + 0x10u, 4, gp[edi]);
        this->store(0x2ee7cdu, gp[esp] + 0x14u, 4, gp[edx]);

        for (;;) {
            gp[eax] = this->read(0x2ee7d1u, gp[esp] + 0x10u, 4);
            gp[edx] = this->read(0x2ee7d5u, gp[eax] + 4u, 4);
            gp[eax] = this->read(0x2ee7d8u, gp[eax], 4);
            gp[ebx] = this->read(0x2ee7dau, gp[esp] + 0x14u, 4);
            gp[ebx] = this->read(0x2ee7deu, gp[esp] + 0x30u + gp[ebx], 4);
            gp[edi] = gp[edx];
            gp[edi] = flags.right(gp[edi], 1u, 4, true);
            gp[edi] = gp[eax] + gp[edi] * 4u;
            gp[edi] = this->read(0x2ee7e9u, gp[edi], 2);
            flags.minus(gp[ebx], gp[edi], 4);
            this->store(0x2ee7eeu, gp[esp] + 0x44u, 4, gp[ebx]);
            if (flags.cf) {
                summary.forward_used = true;
                gp[edi] = gp[eax] + gp[edx] * 4u + 0xfffffff0u;
                gp[eax] = flags.plus(gp[eax], 4u, 4);
                flags.minus(gp[eax], gp[edi], 4);
                if (flags.cf) {
                    for (;;) {
                        gp[edx] = this->read(0x2ee803u, gp[eax] + 0xcu, 2);
                        flags.minus(gp[edx], gp[ebx], 4);
                        if (!flags.cf && !flags.zf) break;
                        gp[edx] = this->read(0x2ee80bu, gp[eax] + 2u, 2);
                        {
                            const auto b0 = this->read(0x2ee80fu, gp[edx] + gp[esi], 1);
                            this->store(0x2ee80fu, gp[edx] + gp[esi], 1, flags.logic(b0 ^ (gp[ecx] & 0xffu), 1));
                        }
                        gp[edx] = flags.plus(gp[edx], gp[esi], 4);
                        gp[edx] = this->read(0x2ee814u, gp[eax] + 6u, 2);
                        {
                            const auto b1 = this->read(0x2ee818u, gp[edx] + gp[esi], 1);
                            this->store(0x2ee818u, gp[edx] + gp[esi], 1, flags.logic(b1 ^ (gp[ecx] & 0xffu), 1));
                        }
                        gp[edx] = flags.plus(gp[edx], gp[esi], 4);
                        gp[edx] = this->read(0x2ee81du, gp[eax] + 0xau, 2);
                        {
                            const auto b2 = this->read(0x2ee821u, gp[edx] + gp[esi], 1);
                            this->store(0x2ee821u, gp[edx] + gp[esi], 1, flags.logic(b2 ^ (gp[ecx] & 0xffu), 1));
                        }
                        gp[edx] = flags.plus(gp[edx], gp[esi], 4);
                        gp[edx] = this->read(0x2ee826u, gp[eax] + 0xeu, 2);
                        {
                            const auto b3 = this->read(0x2ee82au, gp[edx] + gp[esi], 1);
                            this->store(0x2ee82au, gp[edx] + gp[esi], 1, flags.logic(b3 ^ (gp[ecx] & 0xffu), 1));
                        }
                        gp[edx] = flags.plus(gp[edx], gp[esi], 4);
                        gp[eax] = flags.plus(gp[eax], 0x10u, 4);
                        flags.minus(gp[eax], gp[edi], 4);
                        if (!flags.cf) break;
                    }
                }
                gp[edx] = this->read(0x2ee836u, gp[eax], 2);
                flags.minus(gp[edx], gp[ebx], 4);
                if (flags.cf || flags.zf) {
                    for (;;) {
                        gp[edx] = this->read(0x2ee840u, gp[eax] + 2u, 2);
                        {
                            const auto bs = this->read(0x2ee844u, gp[edx] + gp[esi], 1);
                            this->store(0x2ee844u, gp[edx] + gp[esi], 1, flags.logic(bs ^ (gp[ecx] & 0xffu), 1));
                        }
                        gp[edx] = flags.plus(gp[edx], gp[esi], 4);
                        gp[edx] = this->read(0x2ee849u, gp[eax] + 4u, 2);
                        gp[eax] = flags.plus(gp[eax], 4u, 4);
                        flags.minus(gp[edx], gp[ebx], 4);
                        if (!flags.cf && !flags.zf) break;
                    }
                }
                gp[edx] = this->read(0x2ee854u, gp[esp] + 0x14u, 4);
                gp[edi] = this->read(0x2ee858u, gp[eax], 2);
                this->store(0x2ee85bu, gp[esp] + 0x68u + gp[edx], 4, gp[eax]);
                gp[edx] = this->read(0x2ee85fu, gp[esp] + 0x20u + gp[edx], 4);
                flags.minus(gp[edi], gp[edx], 4);
                if (flags.cf || flags.zf) {
                    for (;;) {
                        gp[edi] = this->read(0x2ee867u, gp[eax] + 2u, 2);
                        set_low_byte(gp[ebx], this->read(0x2ee86bu, gp[eax], 1));
                        gp[edi] = flags.plus(gp[edi], gp[esi], 4);
                        set_low_byte(gp[ebx], flags.logic((gp[ebx] & 0xffu) & 1u, 1));
                        set_low_byte(gp[ebx], flags.increment(gp[ebx] & 0xffu, 1, true));
                        set_low_byte(gp[ebx], flags.logic((gp[ebx] & 0xffu) & (gp[ecx] & 0xffu), 1));
                        {
                            const auto bm = this->read(0x2ee876u, gp[edi], 1);
                            this->store(0x2ee876u, gp[edi], 1, flags.logic(bm ^ (gp[ebx] & 0xffu), 1));
                        }
                        gp[edi] = this->read(0x2ee878u, gp[eax] + 4u, 2);
                        gp[eax] = flags.plus(gp[eax], 4u, 4);
                        flags.minus(gp[edi], gp[edx], 4);
                        if (!flags.cf && !flags.zf) break;
                    }
                }
                gp[edx] = this->read(0x2ee883u, gp[esp] + 0x14u, 4);
                this->store(0x2ee887u, gp[esp] + 0x74u + gp[edx], 4, gp[eax]);
            } else {
                summary.backward_used = true;
                gp[edi] = gp[eax] + 0x10u;
                gp[eax] = gp[eax] + gp[edx] * 4u + 0xfffffff8u;
                flags.minus(gp[eax], gp[edi], 4);
                if (!flags.cf) {
                    gp[edx] = this->read(0x2ee89bu, gp[esp] + 0x14u, 4);
                    gp[ebx] = this->read(0x2ee89fu, gp[esp] + 0x20u + gp[edx], 4);
                    for (;;) {
                        gp[edx] = this->read(0x2ee8a3u, gp[eax] + 0xfffffff4u, 2);
                        flags.minus(gp[edx], gp[ebx], 4);
                        if (flags.cf || flags.zf) break;
                        gp[edx] = this->read(0x2ee8abu, gp[eax] + 2u, 2);
                        {
                            const auto b0 = this->read(0x2ee8afu, gp[edx] + gp[esi], 1);
                            this->store(0x2ee8afu, gp[edx] + gp[esi], 1, flags.logic(b0 ^ (gp[ecx] & 0xffu), 1));
                        }
                        gp[edx] = flags.plus(gp[edx], gp[esi], 4);
                        gp[edx] = this->read(0x2ee8b4u, gp[eax] + 0xfffffffeu, 2);
                        {
                            const auto b1 = this->read(0x2ee8b8u, gp[edx] + gp[esi], 1);
                            this->store(0x2ee8b8u, gp[edx] + gp[esi], 1, flags.logic(b1 ^ (gp[ecx] & 0xffu), 1));
                        }
                        gp[edx] = flags.plus(gp[edx], gp[esi], 4);
                        gp[edx] = this->read(0x2ee8bdu, gp[eax] + 0xfffffffau, 2);
                        {
                            const auto b2 = this->read(0x2ee8c1u, gp[edx] + gp[esi], 1);
                            this->store(0x2ee8c1u, gp[edx] + gp[esi], 1, flags.logic(b2 ^ (gp[ecx] & 0xffu), 1));
                        }
                        gp[edx] = flags.plus(gp[edx], gp[esi], 4);
                        gp[edx] = this->read(0x2ee8c6u, gp[eax] + 0xfffffff6u, 2);
                        {
                            const auto b3 = this->read(0x2ee8cau, gp[edx] + gp[esi], 1);
                            this->store(0x2ee8cau, gp[edx] + gp[esi], 1, flags.logic(b3 ^ (gp[ecx] & 0xffu), 1));
                        }
                        gp[edx] = flags.plus(gp[edx], gp[esi], 4);
                        gp[eax] = flags.minus(gp[eax], 0x10u, 4);
                        flags.minus(gp[eax], gp[edi], 4);
                        if (flags.cf) break;
                    }
                    gp[ebx] = this->read(0x2ee8d6u, gp[esp] + 0x44u, 4);
                }
                gp[edx] = this->read(0x2ee8dau, gp[esp] + 0x14u, 4);
                gp[edi] = this->read(0x2ee8deu, gp[esp] + 0x20u + gp[edx], 4);
                gp[edx] = this->read(0x2ee8e2u, gp[eax], 2);
                flags.minus(gp[edx], gp[edi], 4);
                if (!flags.cf && !flags.zf) {
                    for (;;) {
                        gp[edx] = this->read(0x2ee8f0u, gp[eax] + 2u, 2);
                        {
                            const auto bs = this->read(0x2ee8f4u, gp[edx] + gp[esi], 1);
                            this->store(0x2ee8f4u, gp[edx] + gp[esi], 1, flags.logic(bs ^ (gp[ecx] & 0xffu), 1));
                        }
                        gp[edx] = flags.plus(gp[edx], gp[esi], 4);
                        gp[edx] = this->read(0x2ee8f9u, gp[eax] + 0xfffffffcu, 2);
                        gp[eax] = flags.minus(gp[eax], 4u, 4);
                        flags.minus(gp[edx], gp[edi], 4);
                        if (flags.cf || flags.zf) break;
                    }
                }
                gp[edi] = this->read(0x2ee904u, gp[esp] + 0x14u, 4);
                gp[edx] = gp[eax] + 4u;
                this->store(0x2ee90bu, gp[esp] + 0x74u + gp[edi], 4, gp[edx]);
                gp[edx] = this->read(0x2ee90fu, gp[eax], 2);
                flags.minus(gp[edx], gp[ebx], 4);
                if (!flags.cf && !flags.zf) {
                    for (;;) {
                        gp[edx] = this->read(0x2ee916u, gp[eax] + 2u, 2);
                        gp[edi] = gp[edx] + gp[esi];
                        set_low_byte(gp[edx], this->read(0x2ee91du, gp[eax], 1));
                        set_low_byte(gp[edx], flags.logic((gp[edx] & 0xffu) & 1u, 1));
                        set_low_byte(gp[edx], flags.minus(0u, gp[edx] & 0xffu, 1));
                        set_low_byte(gp[edx], flags.logic((gp[edx] & 0xffu) & (gp[ecx] & 0xffu), 1));
                        {
                            const auto bm = this->read(0x2ee926u, gp[edi], 1);
                            this->store(0x2ee926u, gp[edi], 1, flags.logic(bm ^ (gp[edx] & 0xffu), 1));
                        }
                        gp[edx] = this->read(0x2ee928u, gp[eax] + 0xfffffffcu, 2);
                        gp[eax] = flags.minus(gp[eax], 4u, 4);
                        flags.minus(gp[edx], gp[ebx], 4);
                        if (flags.cf || flags.zf) break;
                    }
                }
                gp[edx] = this->read(0x2ee933u, gp[esp] + 0x14u, 4);
                gp[eax] = flags.plus(gp[eax], 4u, 4);
                this->store(0x2ee93au, gp[esp] + 0x68u + gp[edx], 4, gp[eax]);
            }
            gp[eax] = this->read(0x2ee93eu, gp[esp] + 0x14u, 4);
            gp[ebx] = this->read(0x2ee942u, gp[esp] + 0x10u, 4);
            gp[eax] = flags.plus(gp[eax], 4u, 4);
            gp[ebx] = flags.plus(gp[ebx], 0xcu, 4);
            gp[ecx] = flags.shift(gp[ecx], 1u, 4);
            flags.minus(gp[eax], 0xcu, 4);
            this->store(0x2ee951u, gp[esp] + 0x10u, 4, gp[ebx]);
            this->store(0x2ee955u, gp[esp] + 0x14u, 4, gp[eax]);
            if (flags.sf == flags.of) break;
        }
        return summary;
    }

    void report_initial_hit(std::uint32_t handle_off,
                            std::uint32_t pc_read_handle, std::uint32_t pc_read_vt,
                            std::uint32_t pc_push0, std::uint32_t pc_push_h,
                            std::uint32_t pc_call, std::uint32_t pc_ret,
                            std::uint32_t pc_read_best, std::uint32_t pc_store_best) {
        auto &gp = this->gp;
        auto &flags = this->flags;
        auto &fp = this->s.fp;
        gp[eax] = this->read(pc_read_handle, gp[ebx] + handle_off, 4);
        flags.logic((gp[eax] & 0xffu) & 1u, 1);
        if (!flags.zf) return;
        gp[edx] = this->read(pc_read_vt, gp[esi], 4);
        this->push(pc_push0, 0u);
        this->push(pc_push_h, gp[eax]);
        gp[ecx] = gp[esi];
        const auto vfn = this->read(pc_call, gp[edx] + logic::kVtableCastCollectorOff, 4);
        this->call_routed(route, pc_call, pc_ret, vfn);
        fp.push(ext_f32(this->read(pc_read_best, gp[esp] + 0x14u, 4)));
        fp.status &= ~0x200u;
        fp.comparison(fp.st(1), 1);
        set_low_word(gp[eax], fp.word());
        flags.logic(((gp[eax] >> 8u) & 0xffu) & 5u, 1);
        if (flags.pf) {
            this->store(pc_store_best, gp[esp] + 0x14u, 4, single_spill(fp.st(0), fp.status));
            fp.pop();
        } else {
            fp.status &= ~0x200u;
            fp.pop();
        }
    }

    void scan_initial_overlaps() {
        auto &gp = this->gp;
        auto &flags = this->flags;
        gp[eax] = this->read(0x2ee95fu, gp[esp] + 0x64u, 4);
        gp[ecx] = this->read(0x2ee963u, gp[eax] + 0x40u, 4);
        gp[eax] = this->read(0x2ee966u, gp[eax] + 0x44u, 4);
        gp[edi] = this->read(0x2ee969u, gp[esp] + 0xccu, 4);
        gp[esi] = this->read(0x2ee970u, gp[ebp] + 0xcu, 4);
        gp[eax] = flags.right(gp[eax], 2u, 4, true);
        gp[eax] = 4u + gp[edi] + gp[eax] * 4u;
        flags.minus(gp[edi], gp[eax], 4);
        this->store(0x2ee97cu, gp[esp] + 0x14u, 4, logic::kOneFloatBits);
        this->store(0x2ee984u, gp[esp] + 0x48u, 4, gp[eax]);
        if (!flags.cf) return;
        gp[ebx] = gp[ecx] + 0x1cu;
        for (;;) {
            gp[eax] = this->read(0x2ee991u, gp[edi], 4);
            gp[eax] = flags.plus(gp[eax], 0x01010101u, 4);
            flags.logic(gp[eax] & 0x08080808u, 4);
            if (!flags.zf) {
                flags.minus(this->read(0x2ee9a3u, gp[edi], 1), 7u, 1);
                if (flags.zf) {
                    report_initial_hit(0xfffffff0u, 0x2ee9a8u, 0x2ee9afu, 0x2ee9b1u, 0x2ee9b3u,
                                       0x2ee9b6u, 0x2ee9b9u, 0x2ee9b9u, 0x2ee9c6u);
                }
                flags.minus(this->read(0x2ee9ceu, gp[edi] + 1u, 1), 7u, 1);
                if (flags.zf) {
                    report_initial_hit(0u, 0x2ee9d4u, 0x2ee9dau, 0x2ee9dcu, 0x2ee9deu,
                                       0x2ee9e1u, 0x2ee9e4u, 0x2ee9e4u, 0x2ee9f1u);
                }
                flags.minus(this->read(0x2ee9f9u, gp[edi] + 2u, 1), 7u, 1);
                if (flags.zf) {
                    report_initial_hit(0x10u, 0x2ee9ffu, 0x2eea06u, 0x2eea08u, 0x2eea0au,
                                       0x2eea0du, 0x2eea10u, 0x2eea10u, 0x2eea1du);
                }
                flags.minus(this->read(0x2eea25u, gp[edi] + 3u, 1), 7u, 1);
                if (flags.zf) {
                    report_initial_hit(0x20u, 0x2eea2bu, 0x2eea32u, 0x2eea34u, 0x2eea36u,
                                       0x2eea39u, 0x2eea3cu, 0x2eea3cu, 0x2eea49u);
                }
            }
            gp[eax] = this->read(0x2eea51u, gp[esp] + 0x48u, 4);
            gp[edi] = flags.plus(gp[edi], 4u, 4);
            gp[ebx] = flags.plus(gp[ebx], 0x40u, 4);
            flags.minus(gp[edi], gp[eax], 4);
            if (!flags.cf) break;
        }
    }

    void setup_dda_axes() {
        auto &gp = this->gp;
        auto &flags = this->flags;
        auto &xmm = this->s.xmm;
        auto &fp = this->s.fp;

        gp[eax] = this->read(0x2eea63u, gp[ebp] + 8u, 4);
        xmm[0] = this->read_vector(0x2eea66u, gp[eax]);
        xmm[1] = this->read_vector(0x2eea69u, gp[eax] + 0x10u);
        gp[edi] = this->read(0x2eea6du, gp[esp] + 0x64u, 4);
        gp[edx] = this->read(0x2eea71u, gp[esp] + 0x18u, 4);
        gp[eax] = flags.minus(gp[eax], gp[edi], 4);
        xmm[1] = _mm_sub_ps(xmm[1], xmm[0]);
        gp[esi] = flags.logic(gp[esi] ^ gp[esi], 4);
        this->store_vector(0x2eea7cu, gp[esp] + 0x110u, xmm[1]);
        this->store(0x2eea84u, gp[esp] + 0x18u, 4, gp[eax]);
        gp[ecx] = flags.logic(gp[ecx] ^ gp[ecx], 4);
        gp[ebx] = 0xfffffffcu;

        for (;;) {
            fp.push(ext_f32(this->read(0x2eea90u, gp[esp] + 0x110u + gp[ecx], 4)));
            fp.status &= ~0x200u;
            fp.st(0) = physics_step_detail::mul(fp.st(0), ext_f32(this->read(0x2eea97u, gp[edx], 4)));
            this->store(0x2eea99u, gp[esp] + 0x10u, 4, single_spill(fp.st(0), fp.status));
            fp.st(0) = std::fabs(fp.st(0));
            fp.status &= ~0x200u;
            fp.push(ext_f32(this->read(0x2eea9fu, gp[esp] + 0x10u, 4)));
            fp.status &= ~0x200u;
            fp.comparison(ext_f32(this->read(0x2eeaa3u, logic::globals::kZeroFloat, 4)), 1);
            set_low_word(gp[eax], fp.word());
            flags.logic(((gp[eax] >> 8u) & 0xffu) & 0x41u, 1);
            if (flags.zf) {
                this->store(0x2eeab0u, gp[esp] + 0xa4u + gp[ecx], 4, 4u);
                this->store(0x2eeabbu, gp[esp] + 0x104u + gp[ecx], 4, gp[esi]);
                this->store(0x2eeac2u, gp[esp] + 0xf8u + gp[ecx], 4, 1u);
            } else {
                gp[eax] = this->read(0x2eeacfu, gp[esp] + 0x68u + gp[ecx], 4);
                fp.push(ext_f32(this->read(0x2eead3u, gp[esp] + 0xb0u + gp[ecx], 4)));
                fp.status &= ~0x200u;
                this->store(0x2eeadau, gp[esp] + 0xa4u + gp[ecx], 4, gp[ebx]);
                gp[ebx] = this->read(0x2eeae1u, gp[esp] + 0x74u + gp[ecx], 4);
                this->store(0x2eeae5u, gp[esp] + 0x74u + gp[ecx], 4, gp[eax]);
                gp[eax] = this->read(0x2eeae9u, gp[esp] + 0xe0u + gp[ecx], 4);
                this->store(0x2eeaf0u, gp[esp] + 0xe0u + gp[ecx], 4, single_spill(fp.st(0), fp.status));
                fp.pop();
                this->store(0x2eeaf7u, gp[esp] + 0xb0u + gp[ecx], 4, gp[eax]);
                gp[eax] = this->read(0x2eeafeu, gp[esp] + 0x30u + gp[ecx], 4);
                this->store(0x2eeb02u, gp[esp] + 0x68u + gp[ecx], 4, gp[ebx]);
                gp[ebx] = this->read(0x2eeb06u, gp[esp] + 0x20u + gp[ecx], 4);
                this->store(0x2eeb0au, gp[esp] + 0x20u + gp[ecx], 4, gp[eax]);
                gp[eax] = this->read(0x2eeb0eu, gp[esp] + 0x68u + gp[ecx], 4);
                this->store(0x2eeb12u, gp[esp] + 0x30u + gp[ecx], 4, gp[ebx]);
                gp[ebx] = 0xfffffffcu;
                gp[eax] = flags.plus(gp[eax], gp[ebx], 4);
                this->store(0x2eeb1du, gp[esp] + 0x68u + gp[ecx], 4, gp[eax]);
                {
                    const auto cur = this->read(0x2eeb21u, gp[esp] + 0x74u + gp[ecx], 4);
                    this->store(0x2eeb21u, gp[esp] + 0x74u + gp[ecx], 4, flags.plus(cur, gp[ebx], 4));
                }
                this->store(0x2eeb25u, gp[esp] + 0x104u + gp[ecx], 4, 1u);
                this->store(0x2eeb30u, gp[esp] + 0xf8u + gp[ecx], 4, gp[esi]);
            }

            fp.push(ext_f32(this->read(0x2eeb37u, gp[esp] + 0xb0u + gp[ecx], 4)));
            fp.status &= ~0x200u;
            gp[eax] = this->read(0x2eeb3eu, gp[esp] + 0x18u, 4);
            fp.st(0) = physics_step_detail::add(fp.st(0), ext_f32(this->read(0x2eeb42u, gp[edx] + 0xffffffe0u, 4)));
            fp.st(0) = physics_step_detail::mul(fp.st(0), ext_f32(this->read(0x2eeb45u, gp[edx], 4)));
            fp.push(ext_f32(this->read(0x2eeb47u, gp[edx] + gp[eax] + 0xffffffe0u, 4)));
            fp.status &= ~0x200u;
            fp.st(0) = physics_step_detail::add(fp.st(0), ext_f32(this->read(0x2eeb4bu, gp[edx] + 0xffffffe0u, 4)));
            fp.st(0) = physics_step_detail::mul(fp.st(0), ext_f32(this->read(0x2eeb4eu, gp[edx], 4)));
            this->store(0x2eeb50u, gp[esp] + 0x48u, 4, single_spill(fp.st(0), fp.status));
            fp.pop();
            fp.push(ext_f32(this->read(0x2eeb54u, logic::globals::kRayAxisEpsilon, 4)));
            fp.status &= ~0x200u;
            fp.st(0) = physics_step_detail::mul(fp.st(0), fp.st(1));
            fp.push(fp.st(2));
            fp.status &= ~0x200u;
            fp.comparison(fp.st(1), 2);
            set_low_word(gp[eax], fp.word());
            fp.status &= ~0x200u;
            fp.pop();
            flags.logic(((gp[eax] >> 8u) & 0xffu) & 5u, 1);
            bool axis_active = false;
            if (!flags.pf) {
                fp.status &= ~0x200u;
                fp.pop();
            } else {
                fp.push(ext_f32(this->read(0x2eeb69u, gp[esp] + 0x48u, 4)));
                fp.status &= ~0x200u;
                fp.st(0) = physics_step_detail::mul(fp.st(0), ext_f32(this->read(0x2eeb6du, logic::globals::kRayAxisEpsilon, 4)));
                std::swap(fp.st(0), fp.st(1));
                fp.status &= ~0x200u;
                fp.comparison(fp.st(1), 2);
                set_low_word(gp[eax], fp.word());
                flags.logic(((gp[eax] >> 8u) & 0xffu) & 5u, 1);
                if (flags.pf) {
                    axis_active = true;
                    fp.push(ext_f32(this->read(0x2eeb7eu, logic::globals::kOneFloat, 4)));
                    fp.status &= ~0x200u;
                    fp.st(0) = x87_divide(fp.st(0), ext_f32(this->read(0x2eeb84u, gp[esp] + 0x10u, 4)));
                    this->store(0x2eeb88u, gp[esp] + 0x80u + gp[ecx], 4, single_spill(fp.st(0), fp.status));
                    fp.push(ext_f32(this->read(0x2eeb8fu, gp[esp] + 0xb0u + gp[ecx], 4)));
                    fp.status &= ~0x200u;
                    fp.st(0) = physics_step_detail::add(fp.st(0), ext_f32(this->read(0x2eeb96u, gp[edx] + 0xffffffe0u, 4)));
                    fp.st(0) = physics_step_detail::mul(fp.st(0), ext_f32(this->read(0x2eeb99u, gp[edx], 4)));
                    fp.st(0) = physics_step_detail::sub(fp.st(0), ext_f32(this->read(0x2eeb9bu, gp[edi] + 0x7cu, 4)));
                    fp.st(0) = physics_step_detail::mul(fp.st(0), fp.st(1));
                    this->store(0x2eeba0u, gp[esp] + 0x50u + gp[ecx], 4, single_spill(fp.st(0), fp.status));
                    fp.pop();
                    fp.push(ext_f32(this->read(0x2eeba4u, gp[esp] + 0xe0u + gp[ecx], 4)));
                    fp.status &= ~0x200u;
                    fp.st(0) = physics_step_detail::add(fp.st(0), ext_f32(this->read(0x2eebabu, gp[edx] + 0xffffffe0u, 4)));
                    fp.st(0) = physics_step_detail::mul(fp.st(0), ext_f32(this->read(0x2eebaeu, gp[edx], 4)));
                    fp.st(0) = physics_step_detail::sub(fp.st(0), ext_f32(this->read(0x2eebb0u, gp[edi] + 0x7cu, 4)));
                    fp.st(0) = physics_step_detail::mul(fp.st(0), fp.st(1));
                    this->store(0x2eebb5u, gp[esp] + 0x90u + gp[ecx], 4, single_spill(fp.st(0), fp.status));
                    fp.pop();
                    fp.status &= ~0x200u;
                    fp.pop();
                }
            }
            if (!axis_active) {
                gp[eax] = logic::kNegTwoFloatBits;
                this->store(0x2eebc7u, gp[esp] + 0x80u + gp[ecx], 4, gp[esi]);
                this->store(0x2eebceu, gp[esp] + 0x50u + gp[ecx], 4, gp[eax]);
                this->store(0x2eebd2u, gp[esp] + 0x90u + gp[ecx], 4, gp[eax]);
            }
            gp[ecx] = flags.plus(gp[ecx], 4u, 4);
            gp[edx] = flags.plus(gp[edx], 4u, 4);
            flags.minus(gp[ecx], 0xcu, 4);
            if (flags.sf == flags.of) break;
        }
    }

    logic::DdaSummary run_dda_walk() {
        auto &gp = this->gp;
        auto &flags = this->flags;
        auto &fp = this->s.fp;
        logic::DdaSummary summary{};

        gp[ecx] = this->read(0x2eebe8u, gp[esp] + 0x68u, 4);
        gp[edx] = this->read(0x2eebecu, gp[ecx], 2);
        gp[eax] = this->read(0x2eebefu, gp[esp] + 0x6cu, 4);
        gp[ecx] = this->read(0x2eebf3u, gp[eax], 2);
        this->store(0x2eebf6u, gp[esp] + 0x18u, 4, gp[edx]);
        gp[edx] = this->read(0x2eebfau, gp[esp] + 0x70u, 4);
        gp[eax] = this->read(0x2eebfeu, gp[edx], 2);
        fp.push(ext_i32(this->read(0x2eec01u, gp[esp] + 0x18u, 4)));
        fp.status &= ~0x200u;
        this->store(0x2eec05u, gp[esp] + 0x18u, 4, gp[ecx]);
        fp.st(0) = physics_step_detail::mul(fp.st(0), ext_f32(this->read(0x2eec09u, gp[esp] + 0x80u, 4)));
        gp[ecx] = this->read(0x2eec10u, gp[esp] + 0x74u, 4);
        gp[edx] = this->read(0x2eec14u, gp[ecx], 2);
        fp.st(0) = physics_step_detail::sub(fp.st(0), ext_f32(this->read(0x2eec17u, gp[esp] + 0x50u, 4)));
        gp[edi] = this->read(0x2eec1bu, gp[esp] + 0xccu, 4);
        this->store(0x2eec22u, gp[esp] + 0x20u, 4, single_spill(fp.st(0), fp.status));
        fp.pop();

        fp.push(ext_i32(this->read(0x2eec26u, gp[esp] + 0x18u, 4)));
        fp.status &= ~0x200u;
        this->store(0x2eec2au, gp[esp] + 0x18u, 4, gp[eax]);
        gp[eax] = this->read(0x2eec2eu, gp[esp] + 0x78u, 4);
        gp[ecx] = this->read(0x2eec32u, gp[eax], 2);
        fp.st(0) = physics_step_detail::mul(fp.st(0), ext_f32(this->read(0x2eec35u, gp[esp] + 0x84u, 4)));
        fp.st(0) = physics_step_detail::sub(fp.st(0), ext_f32(this->read(0x2eec3cu, gp[esp] + 0x54u, 4)));
        this->store(0x2eec40u, gp[esp] + 0x24u, 4, single_spill(fp.st(0), fp.status));
        fp.pop();

        fp.push(ext_i32(this->read(0x2eec44u, gp[esp] + 0x18u, 4)));
        fp.status &= ~0x200u;
        this->store(0x2eec48u, gp[esp] + 0x18u, 4, gp[edx]);
        gp[edx] = this->read(0x2eec4cu, gp[esp] + 0x7cu, 4);
        gp[eax] = this->read(0x2eec50u, gp[edx], 2);
        fp.st(0) = physics_step_detail::mul(fp.st(0), ext_f32(this->read(0x2eec53u, gp[esp] + 0x88u, 4)));
        this->store(0x2eec5au, gp[edi], 1, 8u);
        fp.st(0) = physics_step_detail::sub(fp.st(0), ext_f32(this->read(0x2eec5du, gp[esp] + 0x58u, 4)));
        this->store(0x2eec61u, gp[esp] + 0x28u, 4, single_spill(fp.st(0), fp.status));
        fp.pop();

        fp.push(ext_i32(this->read(0x2eec65u, gp[esp] + 0x18u, 4)));
        fp.status &= ~0x200u;
        this->store(0x2eec69u, gp[esp] + 0x18u, 4, gp[ecx]);
        gp[ecx] = 2u;
        fp.st(0) = physics_step_detail::mul(fp.st(0), ext_f32(this->read(0x2eec72u, gp[esp] + 0x80u, 4)));
        fp.st(0) = physics_step_detail::sub(fp.st(0), ext_f32(this->read(0x2eec79u, gp[esp] + 0x90u, 4)));
        this->store(0x2eec80u, gp[esp] + 0x30u, 4, single_spill(fp.st(0), fp.status));
        fp.pop();

        fp.push(ext_i32(this->read(0x2eec84u, gp[esp] + 0x18u, 4)));
        fp.status &= ~0x200u;
        this->store(0x2eec88u, gp[esp] + 0x18u, 4, gp[eax]);
        fp.st(0) = physics_step_detail::mul(fp.st(0), ext_f32(this->read(0x2eec8cu, gp[esp] + 0x84u, 4)));
        fp.st(0) = physics_step_detail::sub(fp.st(0), ext_f32(this->read(0x2eec93u, gp[esp] + 0x94u, 4)));
        this->store(0x2eec9au, gp[esp] + 0x34u, 4, single_spill(fp.st(0), fp.status));
        fp.pop();

        fp.push(ext_i32(this->read(0x2eec9eu, gp[esp] + 0x18u, 4)));
        fp.status &= ~0x200u;
        fp.st(0) = physics_step_detail::mul(fp.st(0), ext_f32(this->read(0x2eeca2u, gp[esp] + 0x88u, 4)));
        fp.st(0) = physics_step_detail::sub(fp.st(0), ext_f32(this->read(0x2eeca9u, gp[esp] + 0x98u, 4)));
        this->store(0x2eecb0u, gp[esp] + 0x38u, 4, single_spill(fp.st(0), fp.status));
        fp.pop();

        // Pick initial min_enter_axis -> [esp+0x10]
        fp.push(ext_f32(this->read(0x2eecb4u, gp[esp] + 0x20u, 4)));
        fp.status &= ~0x200u;
        fp.comparison(ext_f32(this->read(0x2eecb8u, gp[esp] + 0x24u, 4)), 1);
        set_low_word(gp[eax], fp.word());
        flags.logic(((gp[eax] >> 8u) & 0xffu) & 5u, 1);
        if (!flags.pf) {
            fp.push(ext_f32(this->read(0x2eecc3u, gp[esp] + 0x20u, 4)));
            fp.status &= ~0x200u;
            fp.comparison(ext_f32(this->read(0x2eecc7u, gp[esp] + 0x28u, 4)), 1);
            set_low_word(gp[eax], fp.word());
            flags.logic(((gp[eax] >> 8u) & 0xffu) & 5u, 1);
            if (!flags.pf) {
                this->store(0x2eecd2u, gp[esp] + 0x10u, 4, gp[esi]);
            } else {
                this->store(0x2eecefu, gp[esp] + 0x10u, 4, gp[ecx]);
            }
        } else {
            fp.push(ext_f32(this->read(0x2eecd8u, gp[esp] + 0x24u, 4)));
            fp.status &= ~0x200u;
            this->store(0x2eecdcu, gp[esp] + 0x10u, 4, 1u);
            fp.comparison(ext_f32(this->read(0x2eece4u, gp[esp] + 0x28u, 4)), 1);
            set_low_word(gp[eax], fp.word());
            flags.logic(((gp[eax] >> 8u) & 0xffu) & 5u, 1);
            if (flags.pf) {
                this->store(0x2eecefu, gp[esp] + 0x10u, 4, gp[ecx]);
            }
        }

        // Pick initial min_exit_axis -> ebx
        fp.push(ext_f32(this->read(0x2eecf3u, gp[esp] + 0x30u, 4)));
        fp.status &= ~0x200u;
        fp.comparison(ext_f32(this->read(0x2eecf7u, gp[esp] + 0x34u, 4)), 1);
        set_low_word(gp[eax], fp.word());
        flags.logic(((gp[eax] >> 8u) & 0xffu) & 5u, 1);
        if (!flags.pf) {
            fp.push(ext_f32(this->read(0x2eed02u, gp[esp] + 0x30u, 4)));
            fp.status &= ~0x200u;
            fp.comparison(ext_f32(this->read(0x2eed06u, gp[esp] + 0x38u, 4)), 1);
            set_low_word(gp[eax], fp.word());
            flags.logic(((gp[eax] >> 8u) & 0xffu) & 5u, 1);
            if (!flags.pf) {
                gp[ebx] = flags.logic(gp[ebx] ^ gp[ebx], 4);
            } else {
                gp[ebx] = 2u;
            }
        } else {
            fp.push(ext_f32(this->read(0x2eed15u, gp[esp] + 0x34u, 4)));
            fp.status &= ~0x200u;
            gp[ebx] = 1u;
            fp.comparison(ext_f32(this->read(0x2eed1eu, gp[esp] + 0x38u, 4)), 1);
            set_low_word(gp[eax], fp.word());
            flags.logic(((gp[eax] >> 8u) & 0xffu) & 5u, 1);
            if (flags.pf) {
                gp[ebx] = 2u;
            }
        }

        // Main DDA loop
        for (;;) {
            gp[esi] = this->read(0x2eed30u, gp[esp] + 0x10u, 4);
            fp.push(ext_f32(this->read(0x2eed34u, gp[esp] + 0x30u + gp[ebx] * 4u, 4)));
            fp.status &= ~0x200u;
            fp.comparison(ext_f32(this->read(0x2eed38u, gp[esp] + 0x20u + gp[esi] * 4u, 4)), 1);
            gp[ecx] = gp[esp] + 0x30u + gp[ebx] * 4u;
            gp[edx] = gp[esp] + 0x20u + gp[esi] * 4u;
            this->store(0x2eed44u, gp[esp] + 0x44u, 4, gp[ecx]);
            this->store(0x2eed48u, gp[esp] + 0x48u, 4, gp[edx]);
            set_low_word(gp[eax], fp.word());
            flags.logic(((gp[eax] >> 8u) & 0xffu) & 5u, 1);

            if (!flags.pf) {
                // Exit step
                fp.push(ext_f32(this->read(0x2eed57u, gp[ecx], 4)));
                fp.status &= ~0x200u;
                fp.comparison(ext_f32(this->read(0x2eed59u, gp[esp] + 0x14u, 4)), 1);
                set_low_word(gp[eax], fp.word());
                flags.logic(((gp[eax] >> 8u) & 0xffu) & 0x41u, 1);
                if (flags.zf) break;

                bool hit_sentinel = false;
                for (;;) {
                    gp[esi] = this->read(0x2eed70u, gp[esp] + 0x74u + gp[ebx] * 4u, 4);
                    set_low_byte(gp[edx], this->read(0x2eed74u, gp[esi], 1));
                    set_low_byte(gp[ecx], this->read(0x2eed76u, gp[esp] + 0xf8u + gp[ebx] * 4u, 1));
                    gp[eax] = this->read(0x2eed7du, gp[esi] + 2u, 2);
                    set_low_byte(gp[edx], flags.logic((gp[edx] & 0xffu) & 1u, 1));
                    set_low_byte(gp[edx], flags.logic((gp[edx] & 0xffu) ^ (gp[ecx] & 0xffu), 1));
                    gp[ecx] = gp[ebx];
                    set_low_byte(gp[edx], flags.shift(gp[edx] & 0xffu, gp[ecx] & 0xffu, 1));
                    set_low_byte(gp[ecx], this->read(0x2eed8au, gp[eax] + gp[edi], 1));
                    set_low_byte(gp[ecx], flags.logic((gp[ecx] & 0xffu) ^ (gp[edx] & 0xffu), 1));
                    flags.minus(gp[ecx] & 0xffu, 7u, 1);
                    this->store(0x2eed92u, gp[eax] + gp[edi], 1, gp[ecx] & 0xffu);
                    if (!flags.cf) {
                        flags.logic(gp[eax] & gp[eax], 4);
                        if (flags.zf) {
                            summary.exit_sentinel = true;
                            hit_sentinel = true;
                            gp[ecx] = this->read(0x2eee2fu, gp[esp] + 0x44u, 4);
                            this->store(0x2eee33u, gp[ecx], 4, logic::kPosTwoFloatBits);
                            break;
                        }
                        gp[ecx] = this->read(0x2eed9fu, gp[esp] + 0x64u, 4);
                        gp[edx] = this->read(0x2eeda3u, gp[ecx] + 0x40u, 4);
                        gp[eax] = flags.shift(gp[eax], 4u, 4);
                        gp[eax] = flags.plus(gp[eax], gp[edx], 4);
                        gp[eax] = this->read(0x2eedabu, gp[eax] + 0xcu, 4);
                        flags.logic((gp[eax] & 0xffu) & 1u, 1);
                        if (flags.zf) {
                            summary.exit_hit_body = true;
                            gp[ecx] = this->read(0x2eedb2u, gp[ebp] + 0xcu, 4);
                            gp[edx] = this->read(0x2eedb5u, gp[ecx], 4);
                            this->push(0x2eedb7u, 0u);
                            this->push(0x2eedb9u, gp[eax]);
                            const auto vfn = this->read(0x2eedbau, gp[edx] + logic::kVtableCastCollectorOff, 4);
                            this->call_routed(route, 0x2eedbau, 0x2eedbdu, vfn);
                            fp.push(ext_f32(this->read(0x2eedbdu, gp[esp] + 0x14u, 4)));
                            fp.status &= ~0x200u;
                            fp.comparison(fp.st(1), 1);
                            set_low_word(gp[eax], fp.word());
                            flags.logic(((gp[eax] >> 8u) & 0xffu) & 5u, 1);
                            if (flags.pf) {
                                this->store(0x2eedcau, gp[esp] + 0x14u, 4, single_spill(fp.st(0), fp.status));
                                fp.pop();
                            } else {
                                fp.status &= ~0x200u;
                                fp.pop();
                            }
                        }
                    }
                    gp[eax] = this->read(0x2eedd2u, gp[esp] + 0xa4u + gp[ebx] * 4u, 4);
                    set_low_word(gp[ecx], this->read(0x2eedd9u, gp[esi], 2));
                    gp[eax] = flags.plus(gp[eax], gp[esi], 4);
                    flags.minus(gp[ecx] & 0xffffu, this->read(0x2eeddeu, gp[eax], 2), 2);
                    this->store(0x2eede1u, gp[esp] + 0x74u + gp[ebx] * 4u, 4, gp[eax]);
                    if (!flags.zf) break;
                }
                if (!hit_sentinel) {
                    gp[edx] = this->read(0x2eede7u, gp[eax], 2);
                    gp[eax] = this->read(0x2eedeau, gp[esp] + 0x44u, 4);
                    this->store(0x2eedeeu, gp[esp] + 0x18u, 4, gp[edx]);
                    fp.push(ext_i32(this->read(0x2eedf2u, gp[esp] + 0x18u, 4)));
                    fp.status &= ~0x200u;
                    fp.st(0) = physics_step_detail::mul(fp.st(0), ext_f32(this->read(0x2eedf6u, gp[esp] + 0x80u + gp[ebx] * 4u, 4)));
                    fp.st(0) = physics_step_detail::sub(fp.st(0), ext_f32(this->read(0x2eedfdu, gp[esp] + 0x90u + gp[ebx] * 4u, 4)));
                    this->store(0x2eee04u, gp[eax], 4, single_spill(fp.st(0), fp.status));
                    fp.pop();
                }
                // Recompute min_exit_axis -> ebx
                fp.push(ext_f32(this->read(0x2eee06u, gp[esp] + 0x30u, 4)));
                fp.status &= ~0x200u;
                fp.comparison(ext_f32(this->read(0x2eee0au, gp[esp] + 0x34u, 4)), 1);
                set_low_word(gp[eax], fp.word());
                flags.logic(((gp[eax] >> 8u) & 0xffu) & 5u, 1);
                if (!flags.pf) {
                    fp.push(ext_f32(this->read(0x2eee15u, gp[esp] + 0x30u, 4)));
                    fp.status &= ~0x200u;
                    fp.comparison(ext_f32(this->read(0x2eee19u, gp[esp] + 0x38u, 4)), 1);
                    set_low_word(gp[eax], fp.word());
                    flags.logic(((gp[eax] >> 8u) & 0xffu) & 5u, 1);
                    if (!flags.pf) {
                        gp[ebx] = flags.logic(gp[ebx] ^ gp[ebx], 4);
                    } else {
                        gp[ebx] = 2u;
                    }
                } else {
                    fp.push(ext_f32(this->read(0x2eee3bu, gp[esp] + 0x34u, 4)));
                    fp.status &= ~0x200u;
                    fp.comparison(ext_f32(this->read(0x2eee3fu, gp[esp] + 0x38u, 4)), 1);
                    set_low_word(gp[eax], fp.word());
                    flags.logic(((gp[eax] >> 8u) & 0xffu) & 5u, 1);
                    if (!flags.pf) {
                        gp[ebx] = 1u;
                    } else {
                        gp[ebx] = 2u;
                    }
                }
            } else {
                // Enter step
                fp.push(ext_f32(this->read(0x2eee58u, gp[edx], 4)));
                fp.status &= ~0x200u;
                fp.comparison(ext_f32(this->read(0x2eee5au, gp[esp] + 0x14u, 4)), 1);
                set_low_word(gp[eax], fp.word());
                flags.logic(((gp[eax] >> 8u) & 0xffu) & 0x41u, 1);
                if (flags.zf) break;
                summary.enter_step = true;
                set_low_byte(gp[ecx], this->read(0x2eee69u, gp[esp] + 0x104u + gp[esi] * 4u, 1));
                this->store(0x2eee70u, gp[esp] + 0x1fu, 1, gp[ecx] & 0xffu);

                bool hit_sentinel = false;
                for (;;) {
                    gp[edx] = this->read(0x2eee74u, gp[esp] + 0x10u, 4);
                    gp[eax] = this->read(0x2eee78u, gp[esp] + 0x68u + gp[edx] * 4u, 4);
                    set_low_byte(gp[edx], this->read(0x2eee7cu, gp[eax], 1));
                    set_low_byte(gp[ecx], this->read(0x2eee7eu, gp[esp] + 0x1fu, 1));
                    gp[esi] = this->read(0x2eee82u, gp[eax] + 2u, 2);
                    set_low_byte(gp[edx], flags.logic((gp[edx] & 0xffu) & 1u, 1));
                    set_low_byte(gp[edx], flags.logic((gp[edx] & 0xffu) ^ (gp[ecx] & 0xffu), 1));
                    gp[ecx] = this->read(0x2eee8bu, gp[esp] + 0x10u, 4);
                    set_low_byte(gp[edx], flags.shift(gp[edx] & 0xffu, gp[ecx] & 0xffu, 1));
                    set_low_byte(gp[ecx], this->read(0x2eee91u, gp[esi] + gp[edi], 1));
                    set_low_byte(gp[ecx], flags.logic((gp[ecx] & 0xffu) ^ (gp[edx] & 0xffu), 1));
                    flags.minus(gp[ecx] & 0xffu, 8u, 1);
                    this->store(0x2eee99u, gp[esi] + gp[edi], 1, gp[ecx] & 0xffu);
                    if (!flags.cf && !flags.zf) {
                        summary.enter_sentinel = true;
                        hit_sentinel = true;
                        gp[eax] = this->read(0x2eeed5u, gp[esp] + 0x48u, 4);
                        this->store(0x2eeed9u, gp[eax], 4, logic::kPosTwoFloatBits);
                        break;
                    }
                    gp[ecx] = this->read(0x2eee9eu, gp[esp] + 0x10u, 4);
                    set_low_word(gp[edx], this->read(0x2eeea2u, gp[eax], 2));
                    gp[esi] = this->read(0x2eeea5u, gp[esp] + 0xa4u + gp[ecx] * 4u, 4);
                    gp[eax] = flags.plus(gp[eax], gp[esi], 4);
                    flags.minus(gp[edx] & 0xffffu, this->read(0x2eeeaeu, gp[eax], 2), 2);
                    this->store(0x2eeeb1u, gp[esp] + 0x68u + gp[ecx] * 4u, 4, gp[eax]);
                    if (!flags.zf) break;
                }
                if (!hit_sentinel) {
                    gp[edx] = this->read(0x2eeeb7u, gp[eax], 2);
                    gp[eax] = this->read(0x2eeebau, gp[esp] + 0x48u, 4);
                    this->store(0x2eeebeu, gp[esp] + 0x18u, 4, gp[edx]);
                    fp.push(ext_i32(this->read(0x2eeec2u, gp[esp] + 0x18u, 4)));
                    fp.status &= ~0x200u;
                    fp.st(0) = physics_step_detail::mul(fp.st(0), ext_f32(this->read(0x2eeec6u, gp[esp] + 0x80u + gp[ecx] * 4u, 4)));
                    fp.st(0) = physics_step_detail::sub(fp.st(0), ext_f32(this->read(0x2eeecdu, gp[esp] + 0x50u + gp[ecx] * 4u, 4)));
                    this->store(0x2eeed1u, gp[eax], 4, single_spill(fp.st(0), fp.status));
                    fp.pop();
                }
                // Recompute min_enter_axis -> [esp+0x10]
                fp.push(ext_f32(this->read(0x2eeedfu, gp[esp] + 0x20u, 4)));
                fp.status &= ~0x200u;
                fp.comparison(ext_f32(this->read(0x2eeee3u, gp[esp] + 0x24u, 4)), 1);
                set_low_word(gp[eax], fp.word());
                flags.logic(((gp[eax] >> 8u) & 0xffu) & 5u, 1);
                if (!flags.pf) {
                    fp.push(ext_f32(this->read(0x2eeeeeu, gp[esp] + 0x20u, 4)));
                    fp.status &= ~0x200u;
                    fp.comparison(ext_f32(this->read(0x2eeef2u, gp[esp] + 0x28u, 4)), 1);
                    set_low_word(gp[eax], fp.word());
                    flags.logic(((gp[eax] >> 8u) & 0xffu) & 5u, 1);
                    if (!flags.pf) {
                        this->store(0x2eeefdu, gp[esp] + 0x10u, 4, 0u);
                    } else {
                        this->store(0x2eef0au, gp[esp] + 0x10u, 4, 2u);
                    }
                } else {
                    fp.push(ext_f32(this->read(0x2eef17u, gp[esp] + 0x24u, 4)));
                    fp.status &= ~0x200u;
                    fp.comparison(ext_f32(this->read(0x2eef1bu, gp[esp] + 0x28u, 4)), 1);
                    set_low_word(gp[eax], fp.word());
                    flags.logic(((gp[eax] >> 8u) & 0xffu) & 5u, 1);
                    if (!flags.pf) {
                        this->store(0x2eef26u, gp[esp] + 0x10u, 4, 1u);
                    } else {
                        this->store(0x2eef0au, gp[esp] + 0x10u, 4, 2u);
                    }
                }
            }
        }
        return summary;
    }

    void cleanup_and_epilogue() {
        auto &gp = this->gp;
        const auto fs = this->s.fs_base;
        gp[ecx] = gp[esp] + 0xccu;
        this->store(0x2eef3au, gp[esp] + 0x12cu, 4, 0xffffffffu);
        this->call_routed(route, 0x2eef45u, 0x2eef4au, logic::kTempFreeTarget);
        gp[ecx] = this->read(0x2eef4au, gp[esp] + 0x124u, 4);
        gp[edi] = this->pop(0x2eef51u);
        gp[esi] = this->pop(0x2eef52u);
        this->store(0x2eef53u, fs, 4, gp[ecx]);
        gp[ebx] = this->pop(0x2eef5au);
        gp[esp] = gp[ebp];
        gp[ebp] = this->pop(0x2eef5du);
        this->ret(0x2eef5eu, 8u);
        this->publish(0x2eef5eu);
    }

    void run() {
        const auto outcome = logic::collision_query_broadphase_cast_aabb::run(*this);
        this->reached(unsigned(outcome));
    }
};

template<class State, class Reference, class Route>
inline bool bridge(State &s, Reference reference, Route route) {
    return run_owner(
        s, 0x2ee660u, 0x2eef5eu, reference_mode(), verify_mode(), coverage(), summary(), reference,
        [&](State &v, std::uint32_t *c, Trace<State> *t) { return Adapter<State, Route>{v, c, t, route}; });
}
} // namespace halo2::native_collision_query_broadphase_cast_aabb_detail
