#pragma once
// Pure domain logic for Halo 2 campaign depth-of-field composite recipe (21A60).
// Evaluates near-field and far-field blur weights, resets and configures the
// render stage state block (0x491788), computes pow(min(weight, 1.0), gamma)
// via the CRT x87 pow thunk (37CDE8), dispatches blur/downsample passes
// (21180, 134AD0, 34A80, 14F40, 15760, 1CCD0, 222B0, 4044B0), and composites
// the final depth-of-field output.
#include <cstdint>

namespace halo2::native_campaign_dof_render_composite_recipe {

namespace globals {
inline constexpr std::uint32_t kRenderStateBlock = 0x491788u;
inline constexpr std::uint32_t kRenderDeviceGlobal = 0x411568u;
inline constexpr std::uint32_t kSamplerDirtyFlags = 0x411570u;
inline constexpr std::uint32_t kSamplerStageBase = 0x40eeb0u;
inline constexpr std::uint32_t kFarBlurTargetId = 0x4920d8u;
inline constexpr std::uint32_t kFloatOneAddr = 0x46a0d0u;
inline constexpr std::uint32_t kFloatZeroAddr = 0x46a0e8u;
inline constexpr std::uint32_t kGammaDoubleAddr = 0x46aa58u;

inline constexpr std::uint32_t kFlushDeviceTarget = 0x4044b0u;
inline constexpr std::uint32_t kRenderQuadTarget = 0x34a80u;
inline constexpr std::uint32_t kBindSurfaceTarget = 0x14f40u;
inline constexpr std::uint32_t kSetFilterModeTarget = 0x15760u;
inline constexpr std::uint32_t kCommitStageTarget = 0x1ccd0u;
inline constexpr std::uint32_t kSetRenderStateTarget = 0x222b0u;
inline constexpr std::uint32_t kBlurPassTarget = 0x21180u;
inline constexpr std::uint32_t kPowThunkTarget = 0x37cde8u;
inline constexpr std::uint32_t kPackAlphaTarget = 0x134ad0u;
} // namespace globals

inline constexpr std::uint32_t kStageBlockDwords = 0x3cu;
inline constexpr std::uint32_t kStageModeInit = 0x2000u;
inline constexpr std::uint32_t kStageModeBlur = 0x1800u;
inline constexpr std::uint32_t kStageFlagsComposite = 0x11001u;
inline constexpr std::uint32_t kFloatOneBits = 0x3f800000u;

namespace campaign_dof_render_composite_recipe {
enum class Outcome : unsigned {
    both_disabled,
    near_zero_pow,
    near_clamped_pow,
    near_scaled_pow,
    far_only_active,
    near_and_far_active,
};

template<class Frame>
Outcome run(Frame &frame) {
    if (!frame.any_dof_weight_positive()) {
        frame.epilogue_disabled();
        return Outcome::both_disabled;
    }

    frame.setup_initial_depth_pass();

    bool near_ran = false;
    unsigned near_pow_kind = 0u;
    if (frame.near_weight_positive()) {
        near_ran = true;
        near_pow_kind = frame.execute_near_field_pass();
    }

    bool far_ran = false;
    if (frame.far_weight_positive()) {
        far_ran = true;
        frame.execute_far_field_pass();
    }

    frame.execute_final_composite_and_epilogue();

    if (near_ran && far_ran) return Outcome::near_and_far_active;
    if (far_ran) return Outcome::far_only_active;
    if (near_pow_kind == 0u) return Outcome::near_zero_pow;
    if (near_pow_kind == 1u) return Outcome::near_clamped_pow;
    return Outcome::near_scaled_pow;
}
} // namespace campaign_dof_render_composite_recipe
} // namespace halo2::native_campaign_dof_render_composite_recipe
