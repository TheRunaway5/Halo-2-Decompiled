#pragma once
// Boundary adapter for Halo 2 campaign depth-of-field composite recipe, 21A60
// (native_tu15_campaign_dof_render_composite_recipe_systems.hpp).
// ABI: stdcall(nearWeight=[ESP+4], farWeight=[ESP+8], depthScale=[ESP+C]), RET 0xC.
// HALO2_REFERENCE_CAMPAIGN_DOF_RENDER_COMPOSITE_RECIPE=1 restores the translated body.
// HALO2_VERIFY_CAMPAIGN_DOF_RENDER_COMPOSITE_RECIPE=1 records the native run and
// replays the unmodified translated body against it.
#include "campaign/native_tu15_campaign_dof_render_composite_recipe_systems.hpp"
#include "gameplay/native_tu15_small_queries_common.hpp"
#include <bit>
#include <cstdint>
#include <cstring>
#include <stdexcept>
#include <xmmintrin.h>

namespace halo2::native_campaign_dof_render_composite_recipe_detail {
using native_object_tick_detail::Trace;
using namespace native_object_tick_detail::boundary;
using native_small_queries_detail::flag;
using native_small_queries_detail::VerifySummary;
using native_small_queries_detail::run_owner;
namespace logic = halo2::native_campaign_dof_render_composite_recipe;
using Outcome = logic::campaign_dof_render_composite_recipe::Outcome;

inline bool reference_mode() {
    static const bool v = flag("HALO2_REFERENCE_CAMPAIGN_DOF_RENDER_COMPOSITE_RECIPE");
    return v;
}
inline bool verify_mode() {
    static const bool v = flag("HALO2_VERIFY_CAMPAIGN_DOF_RENDER_COMPOSITE_RECIPE");
    return v;
}
enum Branch : unsigned {
    both_disabled,
    near_zero_pow,
    near_clamped_pow,
    near_scaled_pow,
    far_only_active,
    near_and_far_active,
    branch_count,
};
static_assert(unsigned(Outcome::near_and_far_active) + 1u == Branch::branch_count);
inline std::atomic<std::uint64_t> &coverage() { static std::atomic<std::uint64_t> v{0}; return v; }
inline VerifySummary &summary() { static VerifySummary v{"Campaign DOF render composite recipe"}; return v; }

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

template<class State, class Route>
struct Adapter : Port<State> {
    Route &route;
    Adapter(State &s, std::uint32_t *c, Trace<State> *t, Route &r)
        : Port<State>(s, c, t, {}), route(r) {}

    static float as_f32(std::uint32_t bits) { return std::bit_cast<float>(bits); }
    static std::uint32_t as_u32(float v) { return std::bit_cast<std::uint32_t>(v); }
    static long double ext_f32(std::uint32_t bits) { return static_cast<long double>(as_f32(bits)); }

    double read_f64(std::uint32_t pc, std::uint32_t addr) {
        const __m128 h = this->read_half(pc, addr, _mm_setzero_ps(), 0);
        std::uint64_t bits{};
        std::memcpy(&bits, &h, 8);
        return std::bit_cast<double>(bits);
    }

    void compare_and_pop_st1() {
        this->s.flags = this->flags;
        this->s.compare_and_pop(this->s.fp.st(1));
        this->flags = this->s.flags;
    }

    void rep_stosd_stage_block(std::uint32_t pc) {
        auto &gp = this->gp;
        const std::uint32_t delta = (this->s.other_flags & 1024u) ? 4294967292u : 4u;
        while (gp[ecx]) {
            this->store(pc, gp[edi], 4, gp[eax]);
            gp[edi] += delta;
            --gp[ecx];
        }
    }

    bool any_dof_weight_positive() {
        auto &gp = this->gp;
        auto &flags = this->flags;
        auto &xmm = this->s.xmm;
        xmm[1] = _mm_set_ss(as_f32(this->read(0x21a60u, gp[esp] + 4u, 4)));
        xmm[0] = _mm_xor_ps(xmm[0], xmm[0]);
        flags.scalar_compare(xmm[1], xmm[0], false);
        if (!flags.cf && !flags.zf) return true;
        xmm[1] = _mm_set_ss(as_f32(this->read(0x21a6eu, gp[esp] + 8u, 4)));
        flags.scalar_compare(xmm[1], xmm[0], false);
        return !(flags.cf || flags.zf);
    }

    void epilogue_disabled() {
        this->ret(0x2204du, 12u);
        this->publish(0x2204du);
    }

    void setup_initial_depth_pass() {
        auto &gp = this->gp;
        auto &flags = this->flags;
        auto &xmm = this->s.xmm;
        this->push(0x21a7du, gp[ebx]);
        this->push(0x21a7eu, gp[ebp]);
        this->push(0x21a7fu, gp[esi]);
        this->push(0x21a80u, gp[edi]);
        gp[eax] = flags.logic(0u, 4);
        gp[ecx] = logic::kStageBlockDwords;
        gp[edi] = logic::globals::kRenderStateBlock;
        rep_stosd_stage_block(0x21a8du);

        gp[ecx] = this->read(0x21a8fu, logic::globals::kRenderDeviceGlobal, 4);
        this->store(0x21a95u, 0x4917acu, 4, logic::kStageModeInit);
        gp[esi] = logic::kStageFlagsComposite;
        this->store(0x21aa4u, 0x49185cu, 4, gp[esi]);
        gp[eax] = gp[ecx] + 0x924u;
        gp[ebp] = flags.logic(0u, 4);
        this->store(0x21ab2u, gp[eax], 4, 1u);
        this->store(0x21ab8u, gp[ecx] + 0x928u, 4, gp[ebp]);
        this->store(0x21abeu, gp[ecx] + 0x92cu, 4, logic::globals::kRenderStateBlock);
        this->call_routed(route, 0x21ac8u, 0x21acdu, logic::globals::kFlushDeviceTarget);

        xmm[0] = _mm_xor_ps(xmm[0], xmm[0]);
        xmm[0] = _mm_sub_ss(xmm[0], _mm_set_ss(as_f32(this->read(0x21ad0u, gp[esp] + 0x1cu, 4))));
        this->push(0x21ad6u, gp[ebp]);
        this->push(0x21ad7u, gp[ebp]);
        this->push(0x21ad8u, gp[ebp]);
        this->push(0x21ad9u, logic::kFloatOneBits);
        this->push(0x21adeu, gp[ebp]);
        this->push(0x21adfu, gp[ecx]);
        this->store(0x21ae0u, gp[esp], 4, as_u32(_mm_cvtss_f32(xmm[0])));
        this->push(0x21ae5u, gp[ebp]);
        this->push(0x21ae6u, 1u);
        this->push(0x21ae8u, 0x1000000u);
        this->push(0x21aedu, 0xau);
        this->push(0x21aefu, 0x12u);
        this->call_routed(route, 0x21af1u, 0x21af6u, logic::globals::kRenderQuadTarget);
    }

    bool near_weight_positive() {
        auto &gp = this->gp;
        auto &flags = this->flags;
        auto &xmm = this->s.xmm;
        xmm[0] = _mm_set_ss(as_f32(this->read(0x21af6u, gp[esp] + 0x14u, 4)));
        flags.scalar_compare(xmm[0], _mm_set_ss(as_f32(this->read(0x21afcu, logic::globals::kFloatZeroAddr, 4))), false);
        return !(flags.cf || flags.zf);
    }

    unsigned execute_near_field_pass() {
        auto &gp = this->gp;
        auto &flags = this->flags;
        auto &xmm = this->s.xmm;
        auto &fp = this->s.fp;

        gp[edi] = 0x12u;
        gp[ebx] = flags.logic(0u, 4);
        this->call_routed(route, 0x21b10u, 0x21b15u, logic::globals::kBindSurfaceTarget);

        gp[eax] = this->read(0x21b15u, logic::globals::kSamplerDirtyFlags, 4);
        for (unsigned i = 0; i < 9u; ++i) gp[eax] = flags.logic(gp[eax] | 1u, 4);
        gp[ecx] = 3u;
        this->store(0x21b3au, 0x40eeb0u, 4, gp[ecx]);
        this->store(0x21b40u, 0x40eeb4u, 4, gp[ecx]);
        this->store(0x21b46u, 0x40eeb8u, 4, gp[ecx]);
        gp[eax] = flags.logic(gp[eax] | 1u, 4);
        gp[ecx] = 2u;
        gp[eax] = flags.logic(gp[eax] | 1u, 4);
        this->store(0x21b57u, 0x40eebcu, 4, gp[ecx]);
        this->store(0x21b5du, 0x40eec0u, 4, gp[ecx]);
        this->store(0x21b63u, logic::globals::kSamplerDirtyFlags, 4, gp[eax]);

        gp[eax] = flags.logic(0u, 4);
        gp[ecx] = logic::kStageBlockDwords;
        gp[edi] = logic::globals::kRenderStateBlock;
        rep_stosd_stage_block(0x21b74u);

        gp[edx] = logic::globals::kRenderStateBlock;
        this->store(0x21b7bu, 0x40eed0u, 4, gp[ebp]);
        this->store(0x21b81u, 0x40eec8u, 4, gp[ebp]);
        this->store(0x21b87u, 0x40eeccu, 4, gp[ebp]);
        this->store(0x21b8du, 0x40eed8u, 4, gp[ebp]);
        this->store(0x21b93u, 0x40eedcu, 4, gp[ebp]);
        this->store(0x21b99u, 0x40eec4u, 4, gp[ebp]);
        this->store(0x21b9fu, 0x491860u, 4, 1u);
        this->store(0x21ba9u, 0x49185cu, 4, gp[esi]);
        this->store(0x21bafu, 0x4917a8u, 4, 8u);
        this->store(0x21bb9u, 0x4917acu, 4, logic::kStageModeBlur);
        this->call_routed(route, 0x21bc3u, 0x21bc8u, logic::globals::kCommitStageTarget);

        this->push(0x21bc8u, gp[ebp]);
        this->push(0x21bc9u, gp[ebp]);
        this->push(0x21bcau, 1u);
        this->push(0x21bccu, logic::kFloatOneBits);
        this->push(0x21bd1u, gp[ebp]);
        this->push(0x21bd2u, logic::kFloatOneBits);
        this->push(0x21bd7u, gp[ebp]);
        this->push(0x21bd8u, gp[ebp]);
        this->push(0x21bd9u, 0x1010101u);
        this->push(0x21bdeu, 0xau);
        this->push(0x21be0u, 5u);
        this->call_routed(route, 0x21be2u, 0x21be7u, logic::globals::kRenderQuadTarget);

        gp[eax] = this->read(0x21be7u, gp[esp] + 0x14u, 4);
        this->push(0x21bebu, gp[ebp]);
        this->push(0x21becu, gp[ebp]);
        this->push(0x21bedu, gp[ebp]);
        this->push(0x21beeu, 1u);
        this->push(0x21bf0u, 0xffffffffu);
        this->push(0x21bf2u, 0xffffffffu);
        this->push(0x21bf4u, 6u);
        this->push(0x21bf6u, gp[ebp]);
        this->push(0x21bf7u, logic::kFloatOneBits);
        this->push(0x21bfcu, gp[eax]);
        gp[eax] = 5u;
        this->call_routed(route, 0x21c02u, 0x21c07u, logic::globals::kBlurPassTarget);

        xmm[0] = _mm_set_ss(as_f32(this->read(0x21c07u, logic::globals::kFloatOneAddr, 4)));
        xmm[1] = _mm_set_ss(as_f32(this->read(0x21c0fu, gp[esp] + 0x14u, 4)));
        flags.scalar_compare(xmm[1], xmm[0], false);
        gp[edi] = gp[eax];
        this->store(0x21c1au, gp[esp] + 0x1cu, 4, as_u32(_mm_cvtss_f32(xmm[0])));
        if (flags.cf || flags.zf) {
            this->store(0x21c22u, gp[esp] + 0x1cu, 4, as_u32(_mm_cvtss_f32(xmm[1])));
        }
        fp.push(ext_f32(this->read(0x21c28u, gp[esp] + 0x1cu, 4)));
        fp.status &= ~0x200u;
        fp.push(static_cast<long double>(read_f64(0x21c2cu, logic::globals::kGammaDoubleAddr)));
        fp.status &= ~0x200u;
        this->call_routed(route, 0x21c32u, 0x21c37u, logic::globals::kPowThunkTarget);
        fp.push(ext_f32(this->read(0x21c37u, logic::globals::kFloatZeroAddr, 4)));
        fp.status &= ~0x200u;
        compare_and_pop_st1();
        fp.status &= ~0x200u;
        fp.pop();

        unsigned pow_kind = 0u;
        if (!flags.cf && !flags.zf) {
            xmm[0] = _mm_xor_ps(xmm[0], xmm[0]);
            this->store(0x21c46u, gp[esp] + 0x14u, 4, as_u32(_mm_cvtss_f32(xmm[0])));
            pow_kind = 0u;
        } else {
            xmm[0] = _mm_set_ss(as_f32(this->read(0x21c4eu, logic::globals::kFloatOneAddr, 4)));
            xmm[1] = _mm_set_ss(as_f32(this->read(0x21c56u, gp[esp] + 0x14u, 4)));
            flags.scalar_compare(xmm[1], xmm[0], false);
            this->store(0x21c5fu, gp[esp] + 0x1cu, 4, as_u32(_mm_cvtss_f32(xmm[0])));
            if (flags.cf || flags.zf) {
                this->store(0x21c67u, gp[esp] + 0x1cu, 4, as_u32(_mm_cvtss_f32(xmm[1])));
            }
            fp.push(ext_f32(this->read(0x21c6du, gp[esp] + 0x1cu, 4)));
            fp.status &= ~0x200u;
            fp.push(static_cast<long double>(read_f64(0x21c71u, logic::globals::kGammaDoubleAddr)));
            fp.status &= ~0x200u;
            this->call_routed(route, 0x21c77u, 0x21c7cu, logic::globals::kPowThunkTarget);
            xmm[0] = _mm_set_ss(as_f32(this->read(0x21c7cu, logic::globals::kFloatOneAddr, 4)));
            fp.push(ext_f32(this->read(0x21c84u, logic::globals::kFloatOneAddr, 4)));
            fp.status &= ~0x200u;
            std::swap(fp.st(0), fp.st(1));
            fp.status &= ~0x200u;
            compare_and_pop_st1();
            fp.status &= ~0x200u;
            fp.pop();
            if (!flags.cf && !flags.zf) {
                this->store(0x21c92u, gp[esp] + 0x14u, 4, as_u32(_mm_cvtss_f32(xmm[0])));
                pow_kind = 1u;
            } else {
                xmm[1] = _mm_set_ss(as_f32(this->read(0x21c9au, gp[esp] + 0x14u, 4)));
                flags.scalar_compare(xmm[1], xmm[0], false);
                this->store(0x21ca3u, gp[esp] + 0x14u, 4, as_u32(_mm_cvtss_f32(xmm[0])));
                if (flags.cf || flags.zf) {
                    this->store(0x21cabu, gp[esp] + 0x14u, 4, as_u32(_mm_cvtss_f32(xmm[1])));
                }
                fp.push(ext_f32(this->read(0x21cb1u, gp[esp] + 0x14u, 4)));
                fp.status &= ~0x200u;
                fp.push(static_cast<long double>(read_f64(0x21cb5u, logic::globals::kGammaDoubleAddr)));
                fp.status &= ~0x200u;
                this->call_routed(route, 0x21cbbu, 0x21cc0u, logic::globals::kPowThunkTarget);
                this->store(0x21cc0u, gp[esp] + 0x14u, 4, single_spill(fp.st(0), fp.status));
                fp.pop();
                pow_kind = 2u;
            }
        }

        gp[ebx] = flags.logic(0u, 4);
        this->call_routed(route, 0x21cc6u, 0x21ccbu, logic::globals::kBindSurfaceTarget);
        this->push(0x21ccbu, 4u);
        gp[ecx] = flags.logic(0u, 4);
        this->call_routed(route, 0x21ccfu, 0x21cd4u, logic::globals::kSetFilterModeTarget);

        xmm[0] = _mm_set_ss(as_f32(this->read(0x21cd4u, logic::globals::kFloatOneAddr, 4)));
        flags.scalar_compare(xmm[0], _mm_set_ss(as_f32(this->read(0x21cdcu, gp[esp] + 0x14u, 4))), false);
        gp[esi] = 0x3bu;
        if (flags.cf || flags.zf) {
            gp[edi] = flags.logic(0u, 4);
        } else {
            gp[edi] = 1u;
            this->call_routed(route, 0x21cedu, 0x21cf2u, logic::globals::kSetRenderStateTarget);
            gp[edi] = 0x8003u;
            gp[esi] = 0x3eu;
            this->call_routed(route, 0x21cfcu, 0x21d01u, logic::globals::kSetRenderStateTarget);
            gp[edi] = 0x8004u;
            gp[esi] = 0x3fu;
            this->call_routed(route, 0x21d0bu, 0x21d10u, logic::globals::kSetRenderStateTarget);
            gp[ecx] = this->read(0x21d10u, gp[esp] + 0x14u, 4);
            this->push(0x21d14u, gp[ecx]);
            this->call_routed(route, 0x21d15u, 0x21d1au, logic::globals::kPackAlphaTarget);
            gp[esp] = flags.plus(gp[esp], 4u, 4);
            gp[edi] = gp[eax];
            gp[esi] = 0x4bu;
            this->call_routed(route, 0x21d24u, 0x21d29u, logic::globals::kSetRenderStateTarget);
            gp[edi] = 0x8006u;
            gp[esi] = 0x4au;
        }
        this->call_routed(route, 0x21d37u, 0x21d3cu, logic::globals::kSetRenderStateTarget);

        gp[eax] = flags.logic(0u, 4);
        gp[ecx] = logic::kStageBlockDwords;
        gp[edi] = logic::globals::kRenderStateBlock;
        rep_stosd_stage_block(0x21d48u);

        gp[edx] = logic::globals::kRenderStateBlock;
        this->store(0x21d4fu, 0x491860u, 4, 1u);
        this->store(0x21d59u, 0x49185cu, 4, logic::kStageFlagsComposite);
        this->store(0x21d63u, 0x4917a8u, 4, 8u);
        this->store(0x21d6du, 0x4917acu, 4, logic::kStageModeBlur);
        this->call_routed(route, 0x21d77u, 0x21d7cu, logic::globals::kCommitStageTarget);

        this->push(0x21d7cu, gp[ebp]);
        this->push(0x21d7du, gp[ebp]);
        this->push(0x21d7eu, 1u);
        this->push(0x21d80u, logic::kFloatOneBits);
        this->push(0x21d85u, gp[ebp]);
        this->push(0x21d86u, logic::kFloatOneBits);
        this->push(0x21d8bu, gp[ebp]);
        this->push(0x21d8cu, gp[ebp]);
        this->push(0x21d8du, 0x1010101u);
        this->push(0x21d92u, 0xffffffffu);
        this->push(0x21d94u, 0x12u);
        this->call_routed(route, 0x21d96u, 0x21d9bu, logic::globals::kRenderQuadTarget);
        gp[esi] = logic::kStageFlagsComposite;
        return pow_kind;
    }

    bool far_weight_positive() {
        auto &gp = this->gp;
        auto &flags = this->flags;
        auto &xmm = this->s.xmm;
        xmm[0] = _mm_set_ss(as_f32(this->read(0x21da0u, gp[esp] + 0x18u, 4)));
        flags.scalar_compare(xmm[0], _mm_set_ss(as_f32(this->read(0x21da6u, logic::globals::kFloatZeroAddr, 4))), false);
        return !(flags.cf || flags.zf);
    }

    void execute_far_field_pass() {
        auto &gp = this->gp;
        auto &flags = this->flags;
        auto &xmm = this->s.xmm;
        auto &fp = this->s.fp;

        gp[edi] = this->read(0x21db3u, logic::globals::kFarBlurTargetId, 4);
        gp[ebx] = flags.logic(0u, 4);
        this->call_routed(route, 0x21dbbu, 0x21dc0u, logic::globals::kBindSurfaceTarget);
        this->push(0x21dc0u, 4u);
        gp[ecx] = flags.logic(0u, 4);
        this->call_routed(route, 0x21dc4u, 0x21dc9u, logic::globals::kSetFilterModeTarget);

        gp[eax] = flags.logic(0u, 4);
        gp[ecx] = logic::kStageBlockDwords;
        gp[edi] = logic::globals::kRenderStateBlock;
        rep_stosd_stage_block(0x21dd5u);

        gp[edx] = logic::globals::kRenderStateBlock;
        this->store(0x21ddcu, 0x491860u, 4, 1u);
        this->store(0x21de6u, 0x49185cu, 4, gp[esi]);
        this->store(0x21decu, 0x4917a8u, 4, 8u);
        this->store(0x21df6u, 0x4917acu, 4, logic::kStageModeBlur);
        this->call_routed(route, 0x21e00u, 0x21e05u, logic::globals::kCommitStageTarget);

        this->push(0x21e05u, gp[ebp]);
        this->push(0x21e06u, gp[ebp]);
        this->push(0x21e07u, 1u);
        this->push(0x21e09u, logic::kFloatOneBits);
        this->push(0x21e0eu, gp[ebp]);
        this->push(0x21e0fu, logic::kFloatOneBits);
        this->push(0x21e14u, gp[ebp]);
        this->push(0x21e15u, gp[ebp]);
        this->push(0x21e16u, 0x1010101u);
        this->push(0x21e1bu, 0xau);
        this->push(0x21e1du, 5u);
        this->call_routed(route, 0x21e1fu, 0x21e24u, logic::globals::kRenderQuadTarget);

        gp[edx] = this->read(0x21e24u, gp[esp] + 0x18u, 4);
        this->push(0x21e28u, gp[ebp]);
        this->push(0x21e29u, gp[ebp]);
        this->push(0x21e2au, gp[ebp]);
        this->push(0x21e2bu, 1u);
        this->push(0x21e2du, 0xffffffffu);
        this->push(0x21e2fu, 0xffffffffu);
        this->push(0x21e31u, 6u);
        this->push(0x21e33u, gp[ebp]);
        this->push(0x21e34u, logic::kFloatOneBits);
        this->push(0x21e39u, gp[edx]);
        gp[eax] = 5u;
        this->call_routed(route, 0x21e3fu, 0x21e44u, logic::globals::kBlurPassTarget);

        xmm[0] = _mm_set_ss(as_f32(this->read(0x21e44u, logic::globals::kFloatOneAddr, 4)));
        xmm[1] = _mm_set_ss(as_f32(this->read(0x21e4cu, gp[esp] + 0x18u, 4)));
        flags.scalar_compare(xmm[1], xmm[0], false);
        gp[edi] = gp[eax];
        this->store(0x21e57u, gp[esp] + 0x14u, 4, as_u32(_mm_cvtss_f32(xmm[0])));
        if (flags.cf || flags.zf) {
            this->store(0x21e5fu, gp[esp] + 0x14u, 4, as_u32(_mm_cvtss_f32(xmm[1])));
        }
        fp.push(ext_f32(this->read(0x21e65u, gp[esp] + 0x14u, 4)));
        fp.status &= ~0x200u;
        fp.push(static_cast<long double>(read_f64(0x21e69u, logic::globals::kGammaDoubleAddr)));
        fp.status &= ~0x200u;
        this->call_routed(route, 0x21e6fu, 0x21e74u, logic::globals::kPowThunkTarget);
        fp.push(ext_f32(this->read(0x21e74u, logic::globals::kFloatZeroAddr, 4)));
        fp.status &= ~0x200u;
        compare_and_pop_st1();
        fp.status &= ~0x200u;
        fp.pop();

        if (!flags.cf && !flags.zf) {
            xmm[0] = _mm_xor_ps(xmm[0], xmm[0]);
            this->store(0x21e83u, gp[esp] + 0x14u, 4, as_u32(_mm_cvtss_f32(xmm[0])));
        } else {
            xmm[0] = _mm_set_ss(as_f32(this->read(0x21e8bu, logic::globals::kFloatOneAddr, 4)));
            xmm[1] = _mm_set_ss(as_f32(this->read(0x21e93u, gp[esp] + 0x18u, 4)));
            flags.scalar_compare(xmm[1], xmm[0], false);
            this->store(0x21e9cu, gp[esp] + 0x14u, 4, as_u32(_mm_cvtss_f32(xmm[0])));
            if (flags.cf || flags.zf) {
                this->store(0x21ea4u, gp[esp] + 0x14u, 4, as_u32(_mm_cvtss_f32(xmm[1])));
            }
            fp.push(ext_f32(this->read(0x21eaau, gp[esp] + 0x14u, 4)));
            fp.status &= ~0x200u;
            fp.push(static_cast<long double>(read_f64(0x21eaeu, logic::globals::kGammaDoubleAddr)));
            fp.status &= ~0x200u;
            this->call_routed(route, 0x21eb4u, 0x21eb9u, logic::globals::kPowThunkTarget);
            xmm[0] = _mm_set_ss(as_f32(this->read(0x21eb9u, logic::globals::kFloatOneAddr, 4)));
            fp.push(ext_f32(this->read(0x21ec1u, logic::globals::kFloatOneAddr, 4)));
            fp.status &= ~0x200u;
            std::swap(fp.st(0), fp.st(1));
            fp.status &= ~0x200u;
            compare_and_pop_st1();
            fp.status &= ~0x200u;
            fp.pop();
            this->store(0x21ecdu, gp[esp] + 0x14u, 4, as_u32(_mm_cvtss_f32(xmm[0])));
            if (flags.cf || flags.zf) {
                xmm[1] = _mm_set_ss(as_f32(this->read(0x21ed5u, gp[esp] + 0x18u, 4)));
                flags.scalar_compare(xmm[1], xmm[0], false);
                if (flags.cf || flags.zf) {
                    this->store(0x21ee0u, gp[esp] + 0x14u, 4, as_u32(_mm_cvtss_f32(xmm[1])));
                }
                fp.push(ext_f32(this->read(0x21ee6u, gp[esp] + 0x14u, 4)));
                fp.status &= ~0x200u;
                fp.push(static_cast<long double>(read_f64(0x21eeau, logic::globals::kGammaDoubleAddr)));
                fp.status &= ~0x200u;
                this->call_routed(route, 0x21ef0u, 0x21ef5u, logic::globals::kPowThunkTarget);
                this->store(0x21ef5u, gp[esp] + 0x14u, 4, single_spill(fp.st(0), fp.status));
                fp.pop();
            }
        }

        gp[ebx] = flags.logic(0u, 4);
        this->call_routed(route, 0x21efbu, 0x21f00u, logic::globals::kBindSurfaceTarget);
        this->push(0x21f00u, 4u);
        gp[ecx] = flags.logic(0u, 4);
        this->call_routed(route, 0x21f04u, 0x21f09u, logic::globals::kSetFilterModeTarget);

        xmm[0] = _mm_set_ss(as_f32(this->read(0x21f09u, logic::globals::kFloatOneAddr, 4)));
        flags.scalar_compare(xmm[0], _mm_set_ss(as_f32(this->read(0x21f11u, gp[esp] + 0x14u, 4))), false);
        gp[esi] = 0x3bu;
        if (flags.cf || flags.zf) {
            gp[edi] = flags.logic(0u, 4);
        } else {
            gp[edi] = 1u;
            this->call_routed(route, 0x21f22u, 0x21f27u, logic::globals::kSetRenderStateTarget);
            gp[edi] = 0x8003u;
            gp[esi] = 0x3eu;
            this->call_routed(route, 0x21f31u, 0x21f36u, logic::globals::kSetRenderStateTarget);
            gp[edi] = 0x8004u;
            gp[esi] = 0x3fu;
            this->call_routed(route, 0x21f40u, 0x21f45u, logic::globals::kSetRenderStateTarget);
            gp[eax] = this->read(0x21f45u, gp[esp] + 0x14u, 4);
            this->push(0x21f49u, gp[eax]);
            this->call_routed(route, 0x21f4au, 0x21f4fu, logic::globals::kPackAlphaTarget);
            gp[esp] = flags.plus(gp[esp], 4u, 4);
            gp[edi] = gp[eax];
            gp[esi] = 0x4bu;
            this->call_routed(route, 0x21f59u, 0x21f5eu, logic::globals::kSetRenderStateTarget);
            gp[edi] = 0x8006u;
            gp[esi] = 0x4au;
        }
        this->call_routed(route, 0x21f6cu, 0x21f71u, logic::globals::kSetRenderStateTarget);

        gp[eax] = flags.logic(0u, 4);
        gp[ecx] = logic::kStageBlockDwords;
        gp[edi] = logic::globals::kRenderStateBlock;
        rep_stosd_stage_block(0x21f7du);

        gp[edx] = logic::globals::kRenderStateBlock;
        this->store(0x21f84u, 0x491860u, 4, 1u);
        this->store(0x21f8eu, 0x49185cu, 4, logic::kStageFlagsComposite);
        this->store(0x21f98u, 0x4917a8u, 4, 8u);
        this->store(0x21fa2u, 0x4917acu, 4, logic::kStageModeBlur);
        this->call_routed(route, 0x21facu, 0x21fb1u, logic::globals::kCommitStageTarget);

        gp[ecx] = this->read(0x21fb1u, logic::globals::kFarBlurTargetId, 4);
        this->push(0x21fb7u, gp[ebp]);
        this->push(0x21fb8u, gp[ebp]);
        this->push(0x21fb9u, 1u);
        this->push(0x21fbbu, logic::kFloatOneBits);
        this->push(0x21fc0u, gp[ebp]);
        this->push(0x21fc1u, logic::kFloatOneBits);
        this->push(0x21fc6u, gp[ebp]);
        this->push(0x21fc7u, gp[ebp]);
        this->push(0x21fc8u, 0x1010101u);
        this->push(0x21fcdu, 0xffffffffu);
        this->push(0x21fcfu, gp[ecx]);
        this->call_routed(route, 0x21fd0u, 0x21fd5u, logic::globals::kRenderQuadTarget);
        gp[esi] = logic::kStageFlagsComposite;
    }

    void execute_final_composite_and_epilogue() {
        auto &gp = this->gp;
        auto &flags = this->flags;
        gp[edi] = 0x12u;
        gp[ebx] = flags.logic(0u, 4);
        this->call_routed(route, 0x21fe1u, 0x21fe6u, logic::globals::kBindSurfaceTarget);
        this->push(0x21fe6u, 3u);
        gp[ecx] = flags.logic(0u, 4);
        this->call_routed(route, 0x21feau, 0x21fefu, logic::globals::kSetFilterModeTarget);

        gp[eax] = flags.logic(0u, 4);
        gp[ecx] = logic::kStageBlockDwords;
        gp[edi] = logic::globals::kRenderStateBlock;
        rep_stosd_stage_block(0x21ffbu);

        gp[edx] = logic::globals::kRenderStateBlock;
        this->store(0x22002u, 0x491860u, 4, 1u);
        this->store(0x2200cu, 0x49185cu, 4, gp[esi]);
        this->store(0x22012u, 0x4917a8u, 4, 8u);
        this->store(0x2201cu, 0x4917acu, 4, logic::kStageModeBlur);
        this->call_routed(route, 0x22026u, 0x2202bu, logic::globals::kCommitStageTarget);

        this->push(0x2202bu, gp[ebp]);
        this->push(0x2202cu, gp[ebp]);
        this->push(0x2202du, 1u);
        this->push(0x2202fu, logic::kFloatOneBits);
        this->push(0x22034u, gp[ebp]);
        this->push(0x22035u, logic::kFloatOneBits);
        this->push(0x2203au, gp[ebp]);
        this->push(0x2203bu, gp[ebp]);
        this->push(0x2203cu, 0x1010101u);
        this->push(0x22041u, 7u);
        this->push(0x22043u, gp[ebp]);
        this->call_routed(route, 0x22044u, 0x22049u, logic::globals::kRenderQuadTarget);

        gp[edi] = this->pop(0x22049u);
        gp[esi] = this->pop(0x2204au);
        gp[ebp] = this->pop(0x2204bu);
        gp[ebx] = this->pop(0x2204cu);
        this->ret(0x2204du, 12u);
        this->publish(0x2204du);
    }

    void run() {
        const auto outcome = logic::campaign_dof_render_composite_recipe::run(*this);
        this->reached(unsigned(outcome));
    }
};

template<class State, class Reference, class Route>
bool bridge(State &s, Reference reference, Route route) {
    return run_owner(s, 0x21a60u, 0x2204du, reference_mode(), verify_mode(), coverage(), summary(), reference,
        [&](State &v, std::uint32_t *c, Trace<State> *t) { return Adapter<State, Route>(v, c, t, route); });
}
} // namespace halo2::native_campaign_dof_render_composite_recipe_detail
