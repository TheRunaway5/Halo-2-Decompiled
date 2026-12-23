#pragma once
// Pure domain logic for Havok iterative linear cast sweep (308CA0).
// Performs an initial closest-point query with widened tolerance, optional
// initial-point reporting, conservative advancement / iterative TOI refinement
// loop via transform copy (2F1DA0) and repeated closest-point queries, and final
// hit submission to the cast collector under an SEH-framed stack.
#include <cstdint>

namespace halo2::native_havok_linear_cast_iterative_sweep {

namespace globals {
inline constexpr std::uint32_t kSehHandler = 0x37f196u;
inline constexpr std::uint32_t kCollectorVtable = 0x41ca94u;
inline constexpr std::uint32_t kZeroFloat = 0x46a0e8u;
inline constexpr std::uint32_t kCopyTransformTarget = 0x2f1da0u;
} // namespace globals

inline constexpr std::uint32_t kFrameAllocBytes = 0x128u;
inline constexpr std::uint32_t kFloatMaxBits = 0x7f7fffffu;

namespace havok_linear_cast_iterative_sweep {
enum class Outcome : unsigned {
    initial_miss,
    non_approaching,
    projected_miss,
    direct_fraction_miss,
    direct_fraction_hit,
    zero_distance_hit,
    iterative_abort,
    iterative_hit,
};

template<class Frame>
Outcome run(Frame &frame) {
    frame.install_seh_and_initial_query();
    if (!frame.initial_query_found_point()) {
        frame.restore_seh_and_epilogue_no_hit();
        return Outcome::initial_miss;
    }

    frame.copy_initial_hit_and_maybe_report_start();
    if (!frame.evaluate_approach_and_tolerance()) {
        frame.restore_seh_and_epilogue_no_hit();
        return Outcome::non_approaching;
    }
    if (!frame.evaluate_projected_sweep_overlap()) {
        frame.restore_seh_and_epilogue_no_hit();
        return Outcome::projected_miss;
    }

    if (!frame.initial_distance_exceeds_stop_threshold()) {
        if (!frame.initial_distance_is_positive()) {
            frame.emit_zero_fraction_hit_and_epilogue();
            return Outcome::zero_distance_hit;
        }
        if (!frame.evaluate_direct_toi_fraction_within_limit()) {
            frame.pop_x87_and_epilogue_no_hit();
            return Outcome::direct_fraction_miss;
        }
        frame.emit_direct_fraction_hit_and_epilogue();
        return Outcome::direct_fraction_hit;
    }

    const bool has_iterations = frame.prepare_iterative_advancement();
    if (!has_iterations) {
        frame.reload_collector_after_zero_iters();
        frame.emit_iterative_hit_and_epilogue();
        return Outcome::iterative_hit;
    }

    for (;;) {
        if (!frame.step_query_and_check_positive_dot()) {
            frame.restore_seh_and_epilogue_no_hit();
            return Outcome::iterative_abort;
        }
        if (!frame.check_step_distance_closing()) {
            frame.pop_x87_and_epilogue_no_hit();
            return Outcome::iterative_abort;
        }
        if (!frame.advance_toi_and_check_within_limit()) {
            frame.pop_x87_and_epilogue_no_hit();
            return Outcome::iterative_abort;
        }
        if (!frame.commit_step_and_should_continue()) {
            break;
        }
    }

    frame.emit_iterative_hit_and_epilogue();
    return Outcome::iterative_hit;
}
} // namespace havok_linear_cast_iterative_sweep
} // namespace halo2::native_havok_linear_cast_iterative_sweep
