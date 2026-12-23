#pragma once
// Pure native domain logic for Havok 3-axis sweep-and-prune broadphase castAabb, 2EE660.
#include <cstdint>

namespace halo2::native_collision_query_broadphase_cast_aabb {

namespace globals {
inline constexpr std::uint32_t kQuantizeMax = 0x41c6b0u;
inline constexpr std::uint32_t kQuantizeMin = 0x41c690u;
inline constexpr std::uint32_t kQuantizeBias = 0x41c680u;
inline constexpr std::uint32_t kRayAxisEpsilon = 0x41c67cu;
inline constexpr std::uint32_t kZeroFloat = 0x46a0e8u;
inline constexpr std::uint32_t kOneFloat = 0x46a0d0u;
} // namespace globals

inline constexpr std::uint32_t kSehHandler = 0x37e218u;
inline constexpr std::uint32_t kFrameBytes = 0x118u;
inline constexpr std::uint32_t kTempAllocTarget = 0x2ebbe0u;
inline constexpr std::uint32_t kTempFreeTarget = 0x2ebc70u;
inline constexpr std::uint32_t kVtableCastCollectorOff = 0x4u;
inline constexpr std::uint32_t kOneFloatBits = 0x3f800000u;
inline constexpr std::uint32_t kNegTwoFloatBits = 0xc0000000u;
inline constexpr std::uint32_t kPosTwoFloatBits = 0x40000000u;

struct SweepSummary {
    bool forward_used{false};
    bool backward_used{false};
};

struct DdaSummary {
    bool exit_hit_body{false};
    bool exit_sentinel{false};
    bool enter_step{false};
    bool enter_sentinel{false};
};

struct collision_query_broadphase_cast_aabb {
    enum class Outcome : unsigned {
        initial_overlap_only,
        forward_sweep_and_dda_hit,
        backward_sweep_and_dda,
        dda_enter_step_advance,
        dda_exit_sentinel,
        dda_enter_sentinel,
    };

    template<class Boundary>
    static Outcome run(Boundary &b) {
        b.prologue_quantize_and_alloc();
        const auto sweep = b.sweep_initial_axes();
        b.scan_initial_overlaps();
        b.setup_dda_axes();
        const auto dda = b.run_dda_walk();
        b.cleanup_and_epilogue();
        if (dda.enter_sentinel) return Outcome::dda_enter_sentinel;
        if (dda.exit_sentinel) return Outcome::dda_exit_sentinel;
        if (dda.enter_step) return Outcome::dda_enter_step_advance;
        if (sweep.backward_used) return Outcome::backward_sweep_and_dda;
        if (dda.exit_hit_body) return Outcome::forward_sweep_and_dda_hit;
        return Outcome::initial_overlap_only;
    }
};

} // namespace halo2::native_collision_query_broadphase_cast_aabb
