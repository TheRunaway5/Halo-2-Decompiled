#pragma once
// Boundary adapter for campaign camera mode frame step (1723d0).
// ABI: stdcall(uint32 player_index), RET 4.
#include "campaign/native_tu15_campaign_camera_step_camera_mode_frame_systems.hpp"
#include "gameplay/native_tu15_small_queries_common.hpp"
#include <bit>
#include <cstdint>
#include <xmmintrin.h>

namespace halo2::native_campaign_camera_step_camera_mode_frame_detail {
using native_object_tick_detail::Trace;
using namespace native_object_tick_detail::boundary;
using native_small_queries_detail::flag;
using native_small_queries_detail::VerifySummary;
using native_small_queries_detail::run_owner;
namespace logic = halo2::native_campaign_camera_step_camera_mode_frame;
using Outcome = logic::campaign_camera_step_camera_mode_frame::Outcome;

inline bool reference_mode() {
    static const bool v = flag("HALO2_REFERENCE_CAMPAIGN_CAMERA_STEP_CAMERA_MODE_FRAME");
    return v;
}
inline bool verify_mode() {
    static const bool v = flag("HALO2_VERIFY_CAMPAIGN_CAMERA_STEP_CAMERA_MODE_FRAME");
    return v;
}
enum Branch : unsigned {
    inactive_mode,
    world_space_copy_only,
    same_relative_frame,
    rebased_camera_vectors,
    branch_count,
};
static_assert(unsigned(Outcome::rebased_camera_vectors) + 1u == Branch::branch_count);
inline std::atomic<std::uint64_t> &coverage() { static std::atomic<std::uint64_t> v{0}; return v; }
inline VerifySummary &summary() { static VerifySummary v{"Campaign camera step camera mode frame"}; return v; }

template<class State, class Dispatch>
struct Adapter : Port<State> {
    Dispatch &dispatch_fn;
    Adapter(State &s, std::uint32_t *c, Trace<State> *t, Dispatch &d)
        : Port<State>(s, c, t, {}), dispatch_fn(d) {}

    static float as_f32(std::uint32_t bits) { return std::bit_cast<float>(bits); }
    static std::uint32_t bits_f32(float v) { return std::bit_cast<std::uint32_t>(v); }
    static void set_low_byte(std::uint32_t &reg, std::uint32_t v) {
        reg = (reg & 0xffffff00u) | (v & 0xffu);
    }
    static void set_high_byte(std::uint32_t &reg, std::uint32_t v) {
        reg = (reg & 0xffff00ffu) | ((v & 0xffu) << 8u);
    }

    void rep_movsd(std::uint32_t site) {
        auto &gp = this->gp;
        while (gp[ecx]) {
            const std::uint32_t x = this->read(site, gp[esi], 4);
            this->store(site, gp[edi], 4, x);
            const std::uint32_t delta = (this->s.other_flags & 1024u) ? 0xfffffffcu : 4u;
            gp[esi] += delta;
            gp[edi] += delta;
            --gp[ecx];
        }
    }

    Outcome finish_epilogue(Outcome outcome) {
        auto &gp = this->gp;
        auto &flags = this->flags;
        gp[edi] = this->pop(0x172ce6u);
        gp[esi] = this->pop(0x172ce7u);
        gp[ebp] = this->pop(0x172ce8u);
        gp[ebx] = this->pop(0x172ce9u);
        gp[esp] = flags.plus(gp[esp], 0x3cu, 4);
        this->ret(0x172cedu, 4u);
        this->publish(0x172cedu);
        return outcome;
    }

    Outcome finish_copy_and_exit(Outcome outcome) {
        auto &gp = this->gp;
        gp[edi] = gp[ebp] + 0x8u;
        gp[ecx] = logic::layout::kModeCopyDwordCount;
        gp[esi] = gp[edx];
        rep_movsd(0x172ce4u);
        return finish_epilogue(outcome);
    }

    Outcome finish_relative_sync_and_exit(Outcome outcome) {
        auto &gp = this->gp;
        auto &flags = this->flags;
        gp[edx] = this->read(0x172cb8u, gp[ebp] + 0x4u, 4);
        gp[eax] = this->read(0x172cbbu, gp[edx], 4);
        gp[eax] = flags.right(gp[eax], 0x6u, 4, false);
        set_low_byte(gp[eax], flags.logic((gp[eax] & 0xffu) & 0x1u, 1));
        this->store(0x172cc2u, gp[ebp] + 0xb6u, 1, gp[eax] & 0xffu);
        if (!flags.zf) {
            gp[esi] = gp[edx] + 0x50u;
            gp[edi] = gp[ebp] + 0x14cu;
            gp[ecx] = logic::layout::kTransformDwordCount;
            rep_movsd(0x172cd8u);
        }
        return finish_copy_and_exit(outcome);
    }

    // Transforms a camera vector at base_off using the stack delta transform,
    // preserving exact stack spill slots (y_spill, z_spill) and interleaved ucomiss.
    void transform_vector_block(std::uint32_t base_off,
                                std::uint32_t y_spill,
                                std::uint32_t z_spill,
                                std::uint32_t site_base) {
        auto &gp = this->gp;
        auto &flags = this->flags;
        auto &xmm = this->s.xmm;

        xmm[7] = _mm_set_ss(as_f32(this->read(site_base, gp[ebp] + base_off, 4)));
        xmm[5] = _mm_set_ss(as_f32(this->read(site_base + 0x8u, gp[ebp] + base_off + 0x4u, 4)));
        xmm[6] = _mm_set_ss(as_f32(this->read(site_base + 0x10u, gp[ebp] + base_off + 0x8u, 4)));
        set_high_byte(gp[eax], flags.bits() | 2u);
        flags.logic(((gp[eax] >> 8u) & 0xffu) & 0x44u, 1);
        this->store(site_base + 0x1cu, gp[esp] + 0x50u, 4, bits_f32(_mm_cvtss_f32(xmm[7])));
        this->store(site_base + 0x22u, gp[esp] + y_spill, 4, bits_f32(_mm_cvtss_f32(xmm[5])));
        this->store(site_base + 0x28u, gp[esp] + z_spill, 4, bits_f32(_mm_cvtss_f32(xmm[6])));
        if (flags.pf) {
            xmm[7] = _mm_mul_ss(xmm[7], xmm[0]);
            xmm[5] = _mm_mul_ss(xmm[5], xmm[0]);
            xmm[6] = _mm_mul_ss(xmm[6], xmm[0]);
            this->store(site_base + 0x3cu, gp[esp] + 0x50u, 4, bits_f32(_mm_cvtss_f32(xmm[7])));
            this->store(site_base + 0x42u, gp[esp] + y_spill, 4, bits_f32(_mm_cvtss_f32(xmm[5])));
            this->store(site_base + 0x48u, gp[esp] + z_spill, 4, bits_f32(_mm_cvtss_f32(xmm[6])));
        }
        flags.scalar_compare(xmm[0], _mm_set_ss(as_f32(this->read(site_base + 0x4eu, logic::globals::kFloatOne, 4))), true);
        xmm[7] = xmm[1];
        xmm[7] = _mm_mul_ss(xmm[7], xmm[6]);
        xmm[6] = xmm[4];
        xmm[6] = _mm_mul_ss(xmm[6], xmm[5]);
        xmm[5] = _mm_set_ss(as_f32(this->read(site_base + 0x63u, gp[esp] + 0x1cu, 4)));
        xmm[5] = _mm_mul_ss(xmm[5], _mm_set_ss(as_f32(this->read(site_base + 0x69u, gp[esp] + 0x50u, 4))));
        xmm[7] = _mm_add_ss(xmm[7], xmm[6]);
        xmm[6] = _mm_set_ss(as_f32(this->read(site_base + 0x73u, gp[esp] + 0x2cu, 4)));
        xmm[6] = _mm_mul_ss(xmm[6], _mm_set_ss(as_f32(this->read(site_base + 0x79u, gp[esp] + y_spill, 4))));
        xmm[7] = _mm_add_ss(xmm[7], xmm[5]);
        xmm[5] = xmm[2];
        xmm[5] = _mm_mul_ss(xmm[5], _mm_set_ss(as_f32(this->read(site_base + 0x86u, gp[esp] + z_spill, 4))));
        xmm[5] = _mm_add_ss(xmm[5], xmm[6]);
        xmm[6] = _mm_set_ss(as_f32(this->read(site_base + 0x90u, gp[esp] + 0x20u, 4)));
        xmm[6] = _mm_mul_ss(xmm[6], _mm_set_ss(as_f32(this->read(site_base + 0x96u, gp[esp] + 0x50u, 4))));
        xmm[5] = _mm_add_ss(xmm[5], xmm[6]);
        xmm[6] = _mm_set_ss(as_f32(this->read(site_base + 0xa0u, gp[esp] + 0x30u, 4)));
        xmm[6] = _mm_mul_ss(xmm[6], _mm_set_ss(as_f32(this->read(site_base + 0xa6u, gp[esp] + y_spill, 4))));
        this->store(site_base + 0xacu, gp[ebp] + base_off + 0x4u, 4, bits_f32(_mm_cvtss_f32(xmm[5])));
        xmm[5] = xmm[3];
        xmm[5] = _mm_mul_ss(xmm[5], _mm_set_ss(as_f32(this->read(site_base + 0xb7u, gp[esp] + z_spill, 4))));
        xmm[5] = _mm_add_ss(xmm[5], xmm[6]);
        xmm[6] = _mm_set_ss(as_f32(this->read(site_base + 0xc1u, gp[esp] + 0x24u, 4)));
        xmm[6] = _mm_mul_ss(xmm[6], _mm_set_ss(as_f32(this->read(site_base + 0xc7u, gp[esp] + 0x50u, 4))));
        xmm[5] = _mm_add_ss(xmm[5], xmm[6]);
    }

    Outcome step_camera_mode_frame() {
        auto &gp = this->gp;
        auto &flags = this->flags;
        auto &xmm = this->s.xmm;

        gp[esp] = flags.minus(gp[esp], 0x3cu, 4);
        this->push(0x1723d3u, gp[ebx]);
        this->push(0x1723d4u, gp[ebp]);
        gp[ebp] = this->read(0x1723d5u, gp[esp] + 0x48u, 4);
        gp[ebp] = flags.product(gp[ebp], logic::layout::kCameraSlotStride);
        this->push(0x1723dfu, gp[esi]);
        gp[ebp] = flags.plus(gp[ebp], logic::globals::kCameraSlotsBase, 4);
        gp[eax] = this->read(0x1723e6u, gp[ebp] + 0x4u, 4);
        this->push(0x1723e9u, gp[edi]);
        gp[edi] = gp[eax] + 0x94u;
        gp[esi] = gp[ebp] + 0x9cu;
        gp[ebx] = gp[eax] + 0x8cu;
        this->call(0x1723fcu, 0x172401u, logic::kTickActiveModeTarget,
                   [&](auto &v) { dispatch_fn(v, logic::kTickActiveModeTarget, 0x1723fcu); });

        gp[eax] = this->read(0x172401u, gp[ebp] + 0x4u, 4);
        flags.logic(this->read(0x172404u, gp[eax], 1) & 0x1u, 1);
        if (flags.zf) {
            return finish_epilogue(Outcome::inactive_mode);
        }

        xmm[1] = _mm_set_ss(as_f32(this->read(0x17240du, logic::globals::kWeightClampMax, 4)));
        gp[ecx] = logic::layout::kWeightSlotCount;
        do {
            set_low_byte(gp[eax], this->read(0x172420u, gp[ebx], 1));
            flags.logic((gp[eax] & 0xffu) & 0x1u, 1);
            bool write_clamped_source = false;
            if (!flags.zf) {
                flags.logic((gp[eax] & 0xffu) & 0x2u, 1);
                if (flags.zf) {
                    xmm[0] = _mm_set_ss(as_f32(this->read(0x17242au, gp[esi], 4)));
                    flags.scalar_compare(xmm[0], _mm_set_ss(as_f32(this->read(0x17242eu, gp[edi], 4))), false);
                    if (!flags.cf && !flags.zf) {
                        write_clamped_source = true;
                    }
                }
            } else {
                gp[eax] = this->read(0x172449u, gp[ebp] + 0x4u, 4);
                xmm[0] = _mm_set_ss(as_f32(this->read(0x17244cu, gp[esi], 4)));
                flags.scalar_compare(xmm[0], _mm_set_ss(as_f32(this->read(0x172450u, gp[eax] + 0x88u, 4))), false);
                bool use_default = (flags.cf || flags.zf);
                if (!use_default) {
                    flags.logic(this->read(0x172459u, gp[eax], 1) & 0x8u, 1);
                    if (flags.zf) {
                        write_clamped_source = true;
                    } else {
                        use_default = true;
                    }
                }
                if (use_default) {
                    gp[edx] = this->read(0x17245eu, gp[eax] + 0x88u, 4);
                    this->store(0x172464u, gp[edi], 4, gp[edx]);
                }
            }
            if (write_clamped_source) {
                xmm[0] = _mm_set_ss(as_f32(this->read(0x172433u, gp[esi], 4)));
                flags.scalar_compare(xmm[0], xmm[1], false);
                xmm[0] = xmm[1];
                if (flags.cf || flags.zf) {
                    xmm[0] = _mm_set_ss(as_f32(this->read(0x17243fu, gp[esi], 4)));
                }
                this->store(0x172443u, gp[edi], 4, bits_f32(_mm_cvtss_f32(xmm[0])));
            }
            gp[edi] = flags.plus(gp[edi], 0x4u, 4);
            gp[esi] = flags.plus(gp[esi], 0x4u, 4);
            gp[ebx] = flags.increment(gp[ebx], 4, false);
            gp[ecx] = flags.increment(gp[ecx], 4, true);
        } while (!flags.zf);

        set_low_byte(gp[ebx], this->read(0x172470u, gp[ebp] + 0xb6u, 1));
        flags.logic((gp[ebx] & 0xffu) & (gp[ebx] & 0xffu), 1);
        if (flags.zf) {
            gp[edx] = this->read(0x17247au, gp[ebp] + 0x4u, 4);
            flags.logic(this->read(0x17247du, gp[edx], 1) & 0x40u, 1);
            if (flags.zf) {
                return finish_copy_and_exit(Outcome::world_space_copy_only);
            }
        }

        gp[eax] = this->read(0x172486u, gp[ebp] + 0x4u, 4);
        gp[ecx] = this->read(0x172489u, gp[eax], 4);
        gp[ecx] = flags.right(gp[ecx], 0x6u, 4, false);
        gp[ecx] = flags.logic(gp[ecx] & 0x1u, 4);
        flags.minus(gp[ecx] & 0xffu, gp[ebx] & 0xffu, 1);
        if (flags.zf) {
            gp[edx] = this->read(0x172495u, gp[eax] + 0x84u, 4);
            flags.minus(gp[edx], this->read(0x17249bu, gp[ebp] + 0x8cu, 4), 4);
            if (flags.zf) {
                return finish_relative_sync_and_exit(Outcome::same_relative_frame);
            }
        }

        flags.logic(this->read(0x1724a7u, gp[eax], 1) & 0x40u, 1);
        if (!flags.zf) {
            gp[ecx] = gp[eax] + 0x50u;
            gp[eax] = gp[esp] + 0x18u;
            this->call(0x1724b3u, 0x1724b8u, logic::kInvertRelativeTransformTarget,
                       [&](auto &v) { dispatch_fn(v, logic::kInvertRelativeTransformTarget, 0x1724b3u); });
        } else {
            gp[esi] = this->read(0x1724bau, logic::globals::kIdentityTransformPtr, 4);
            gp[ecx] = logic::layout::kTransformDwordCount;
            gp[edi] = gp[esp] + 0x18u;
            rep_movsd(0x1724c9u);
        }

        flags.logic((gp[ebx] & 0xffu) & (gp[ebx] & 0xffu), 1);
        if (!flags.zf) {
            gp[eax] = gp[esp] + 0x18u;
            this->push(0x1724d3u, gp[eax]);
            gp[edx] = gp[ebp] + 0x14cu;
            gp[ecx] = gp[eax];
            this->call(0x1724dcu, 0x1724e1u, logic::kMultiplyRelativeTransformTarget,
                       [&](auto &v) { dispatch_fn(v, logic::kMultiplyRelativeTransformTarget, 0x1724dcu); });
        }

        // Transform 1: camera position point at ebp + 0x10c..0x114
        xmm[0] = _mm_set_ss(as_f32(this->read(0x1724e1u, gp[esp] + 0x18u, 4)));
        flags.scalar_compare(xmm[0], _mm_set_ss(as_f32(this->read(0x1724e7u, logic::globals::kFloatOne, 4))), true);
        xmm[3] = _mm_set_ss(as_f32(this->read(0x1724eeu, gp[ebp] + 0x10cu, 4)));
        xmm[6] = _mm_set_ss(as_f32(this->read(0x1724f6u, gp[ebp] + 0x114u, 4)));
        xmm[5] = _mm_set_ss(as_f32(this->read(0x1724feu, gp[ebp] + 0x110u, 4)));
        set_high_byte(gp[eax], flags.bits() | 2u);
        flags.logic(((gp[eax] >> 8u) & 0xffu) & 0x44u, 1);
        this->store(0x17250au, gp[esp] + 0x14u, 4, bits_f32(_mm_cvtss_f32(xmm[3])));
        this->store(0x172510u, gp[esp] + 0x50u, 4, bits_f32(_mm_cvtss_f32(xmm[6])));
        if (flags.pf) {
            xmm[1] = xmm[0];
            xmm[1] = _mm_mul_ss(xmm[1], xmm[3]);
            xmm[3] = xmm[1];
            xmm[1] = xmm[0];
            xmm[1] = _mm_mul_ss(xmm[1], xmm[5]);
            xmm[5] = xmm[1];
            xmm[1] = xmm[0];
            xmm[1] = _mm_mul_ss(xmm[1], xmm[6]);
            xmm[6] = xmm[1];
            this->store(0x172536u, gp[esp] + 0x14u, 4, bits_f32(_mm_cvtss_f32(xmm[3])));
            this->store(0x17253cu, gp[esp] + 0x50u, 4, bits_f32(_mm_cvtss_f32(xmm[6])));
        }
        xmm[1] = _mm_set_ss(as_f32(this->read(0x172542u, gp[esp] + 0x34u, 4)));
        xmm[4] = _mm_set_ss(as_f32(this->read(0x172548u, gp[esp] + 0x28u, 4)));
        flags.scalar_compare(xmm[0], _mm_set_ss(as_f32(this->read(0x17254eu, logic::globals::kFloatOne, 4))), true);
        xmm[2] = xmm[1];
        xmm[2] = _mm_mul_ss(xmm[2], xmm[6]);
        xmm[7] = xmm[4];
        xmm[7] = _mm_mul_ss(xmm[7], xmm[5]);
        xmm[2] = _mm_add_ss(xmm[2], xmm[7]);
        xmm[7] = _mm_set_ss(as_f32(this->read(0x172567u, gp[esp] + 0x1cu, 4)));
        xmm[7] = _mm_mul_ss(xmm[7], xmm[3]);
        xmm[2] = _mm_add_ss(xmm[2], xmm[7]);
        xmm[2] = _mm_add_ss(xmm[2], _mm_set_ss(as_f32(this->read(0x172575u, gp[esp] + 0x40u, 4))));
        this->store(0x17257bu, gp[ebp] + 0x10cu, 4, bits_f32(_mm_cvtss_f32(xmm[2])));
        xmm[2] = _mm_set_ss(as_f32(this->read(0x172583u, gp[esp] + 0x38u, 4)));
        xmm[7] = xmm[2];
        xmm[7] = _mm_mul_ss(xmm[7], xmm[6]);
        xmm[6] = _mm_set_ss(as_f32(this->read(0x172590u, gp[esp] + 0x2cu, 4)));
        xmm[6] = _mm_mul_ss(xmm[6], xmm[5]);
        xmm[7] = _mm_add_ss(xmm[7], xmm[6]);
        xmm[6] = _mm_set_ss(as_f32(this->read(0x17259eu, gp[esp] + 0x20u, 4)));
        xmm[6] = _mm_mul_ss(xmm[6], xmm[3]);
        xmm[3] = _mm_set_ss(as_f32(this->read(0x1725a8u, gp[esp] + 0x3cu, 4)));
        xmm[7] = _mm_add_ss(xmm[7], xmm[6]);
        xmm[7] = _mm_add_ss(xmm[7], _mm_set_ss(as_f32(this->read(0x1725b2u, gp[esp] + 0x44u, 4))));
        this->store(0x1725b8u, gp[ebp] + 0x110u, 4, bits_f32(_mm_cvtss_f32(xmm[7])));
        xmm[7] = _mm_set_ss(as_f32(this->read(0x1725c0u, gp[esp] + 0x30u, 4)));
        xmm[7] = _mm_mul_ss(xmm[7], xmm[5]);
        xmm[5] = _mm_set_ss(as_f32(this->read(0x1725cau, gp[esp] + 0x24u, 4)));
        xmm[5] = _mm_mul_ss(xmm[5], _mm_set_ss(as_f32(this->read(0x1725d0u, gp[esp] + 0x14u, 4))));
        xmm[6] = xmm[3];
        xmm[6] = _mm_mul_ss(xmm[6], _mm_set_ss(as_f32(this->read(0x1725d9u, gp[esp] + 0x50u, 4))));
        xmm[6] = _mm_add_ss(xmm[6], xmm[7]);
        xmm[6] = _mm_add_ss(xmm[6], xmm[5]);
        xmm[6] = _mm_add_ss(xmm[6], _mm_set_ss(as_f32(this->read(0x1725e7u, gp[esp] + 0x48u, 4))));
        this->store(0x1725edu, gp[ebp] + 0x114u, 4, bits_f32(_mm_cvtss_f32(xmm[6])));

        // Transform 2..7: camera basis/velocity vectors (note 0x134 uses y_spill=0x14, z_spill=0x10)
        transform_vector_block(0x134u, 0x14u, 0x10u, 0x1725f5u);
        this->store(0x1726c6u, gp[ebp] + 0x134u, 4, bits_f32(_mm_cvtss_f32(xmm[7])));
        this->store(0x1726ceu, gp[ebp] + 0x13cu, 4, bits_f32(_mm_cvtss_f32(xmm[5])));

        transform_vector_block(0x140u, 0x10u, 0x14u, 0x1726d6u);
        this->store(0x1727a7u, gp[ebp] + 0x140u, 4, bits_f32(_mm_cvtss_f32(xmm[7])));
        this->store(0x1727afu, gp[ebp] + 0x148u, 4, bits_f32(_mm_cvtss_f32(xmm[5])));

        transform_vector_block(0x180u, 0x10u, 0x14u, 0x1727b7u);
        this->store(0x172888u, gp[ebp] + 0x180u, 4, bits_f32(_mm_cvtss_f32(xmm[7])));
        this->store(0x172890u, gp[ebp] + 0x188u, 4, bits_f32(_mm_cvtss_f32(xmm[5])));

        transform_vector_block(0x1a8u, 0x10u, 0x14u, 0x172898u);
        this->store(0x172969u, gp[ebp] + 0x1a8u, 4, bits_f32(_mm_cvtss_f32(xmm[7])));
        this->store(0x172971u, gp[ebp] + 0x1b0u, 4, bits_f32(_mm_cvtss_f32(xmm[5])));

        transform_vector_block(0x1b4u, 0x10u, 0x14u, 0x172979u);
        this->store(0x172a4au, gp[ebp] + 0x1b4u, 4, bits_f32(_mm_cvtss_f32(xmm[7])));
        this->store(0x172a52u, gp[ebp] + 0x1bcu, 4, bits_f32(_mm_cvtss_f32(xmm[5])));

        transform_vector_block(0x1dcu, 0x10u, 0x14u, 0x172a5au);
        this->store(0x172b2bu, gp[ebp] + 0x1dcu, 4, bits_f32(_mm_cvtss_f32(xmm[7])));
        this->store(0x172b33u, gp[ebp] + 0x1e4u, 4, bits_f32(_mm_cvtss_f32(xmm[5])));

        // Transform 8: 0x320..0x328 (interleaves lahf/test before storing x and z)
        transform_vector_block(0x320u, 0x10u, 0x14u, 0x172b3bu);
        set_high_byte(gp[eax], flags.bits() | 2u);
        flags.logic(((gp[eax] >> 8u) & 0xffu) & 0x44u, 1);
        this->store(0x172c10u, gp[ebp] + 0x320u, 4, bits_f32(_mm_cvtss_f32(xmm[7])));
        this->store(0x172c18u, gp[ebp] + 0x328u, 4, bits_f32(_mm_cvtss_f32(xmm[5])));

        // Transform 9: 0x348..0x350
        xmm[5] = _mm_set_ss(as_f32(this->read(0x172c20u, gp[ebp] + 0x348u, 4)));
        xmm[6] = _mm_set_ss(as_f32(this->read(0x172c28u, gp[ebp] + 0x34cu, 4)));
        xmm[7] = _mm_set_ss(as_f32(this->read(0x172c30u, gp[ebp] + 0x350u, 4)));
        if (flags.pf) {
            xmm[5] = _mm_mul_ss(xmm[5], xmm[0]);
            xmm[6] = _mm_mul_ss(xmm[6], xmm[0]);
            xmm[7] = _mm_mul_ss(xmm[7], xmm[0]);
        }
        xmm[0] = _mm_set_ss(as_f32(this->read(0x172c46u, gp[esp] + 0x1cu, 4)));
        xmm[0] = _mm_mul_ss(xmm[0], xmm[5]);
        xmm[1] = _mm_mul_ss(xmm[1], xmm[7]);
        xmm[4] = _mm_mul_ss(xmm[4], xmm[6]);
        xmm[1] = _mm_add_ss(xmm[1], xmm[4]);
        xmm[1] = _mm_add_ss(xmm[1], xmm[0]);
        xmm[0] = _mm_set_ss(as_f32(this->read(0x172c60u, gp[esp] + 0x2cu, 4)));
        xmm[0] = _mm_mul_ss(xmm[0], xmm[6]);
        xmm[2] = _mm_mul_ss(xmm[2], xmm[7]);
        xmm[2] = _mm_add_ss(xmm[2], xmm[0]);
        xmm[0] = _mm_set_ss(as_f32(this->read(0x172c72u, gp[esp] + 0x20u, 4)));
        xmm[0] = _mm_mul_ss(xmm[0], xmm[5]);
        xmm[2] = _mm_add_ss(xmm[2], xmm[0]);
        xmm[0] = _mm_set_ss(as_f32(this->read(0x172c80u, gp[esp] + 0x30u, 4)));
        xmm[0] = _mm_mul_ss(xmm[0], xmm[6]);
        xmm[3] = _mm_mul_ss(xmm[3], xmm[7]);
        xmm[3] = _mm_add_ss(xmm[3], xmm[0]);
        xmm[0] = _mm_set_ss(as_f32(this->read(0x172c92u, gp[esp] + 0x24u, 4)));
        xmm[0] = _mm_mul_ss(xmm[0], xmm[5]);
        xmm[3] = _mm_add_ss(xmm[3], xmm[0]);
        this->store(0x172ca0u, gp[ebp] + 0x348u, 4, bits_f32(_mm_cvtss_f32(xmm[1])));
        this->store(0x172ca8u, gp[ebp] + 0x34cu, 4, bits_f32(_mm_cvtss_f32(xmm[2])));
        this->store(0x172cb0u, gp[ebp] + 0x350u, 4, bits_f32(_mm_cvtss_f32(xmm[3])));

        return finish_relative_sync_and_exit(Outcome::rebased_camera_vectors);
    }

    void run() { this->reached(unsigned(step_camera_mode_frame())); }
};

template<class State, class Reference, class Dispatch>
bool bridge(State &s, Reference &&reference, Dispatch &&dispatch) {
    return run_owner(
        s, logic::kEntryAddress, logic::kMaxSiteAddress,
        reference_mode(), verify_mode(), coverage(), summary(),
        std::forward<Reference>(reference),
        [&](State &v, std::uint32_t *c, Trace<State> *t) {
            return Adapter<State, Dispatch>{v, c, t, dispatch};
        });
}

} // namespace halo2::native_campaign_camera_step_camera_mode_frame_detail
