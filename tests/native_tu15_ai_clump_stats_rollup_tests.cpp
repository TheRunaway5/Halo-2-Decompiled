// Validate native TU1.5 AI clump statistics rollup (20A830) against its source
// body in source_ai_frame. Covers recursive child clumps, prop chains, signed
// alert-level max, positive vs nonpositive weights, dual-NaN scalar SSE
// weighted sums, initial_count_a snapshot conditions (prev_b = -1 / 0 / >0,
// prev_a = -1 / valid), and memory faults.
#include "campaign/ai/native_tu15_ai_clump_stats_rollup.hpp"
#include "native_tu15_frame_misc_harness.hpp"

using namespace frame_misc_harness;
namespace owner = halo2::native_ai_clump_stats_rollup_detail;

namespace original {
using namespace halo2::physics_world_runtime_detail;
static std::uint32_t selected(std::uint32_t p, SourcePhysicsContactImage) { return p; }
#include "body.inc"
#include "reference.inc"
} // namespace original

namespace {
constexpr std::uint32_t clumps_hdr = 0x10100000u;
constexpr std::uint32_t clumps_data = 0x10101000u;
constexpr std::uint32_t props_hdr = 0x10200000u;
constexpr std::uint32_t props_data = 0x10201000u;

Case author(std::mt19937 &rng, unsigned index) {
    Case c;
    auto &m = c.memory;
    const auto shape = index % 14u;
    const auto stack = 0x20030000u + std::uint32_t(rng() % 16u) * 4u;

    for (auto at = stack - 0x240u; at < stack + 0x40u; at += 4u) m.put(at, std::uint32_t(rng()));
    for (auto at = clumps_hdr; at < clumps_hdr + 0x60u; at += 4u) m.put(at, std::uint32_t(rng()));
    for (auto at = clumps_data; at < clumps_data + 0x38u * 6u; at += 4u) m.put(at, std::uint32_t(rng()));
    for (auto at = props_hdr; at < props_hdr + 0x60u; at += 4u) m.put(at, std::uint32_t(rng()));
    for (auto at = props_data; at < props_data + 0x98u * 6u; at += 4u) m.put(at, std::uint32_t(rng()));

    m.put(0x52be80u, clumps_hdr);
    m.put(clumps_hdr + 0x44u, clumps_data);
    m.put(0x52be7cu, props_hdr);
    m.put(props_hdr + 0x44u, props_data);

    for (std::uint32_t k = 0; k < 6u; ++k) {
        const std::uint32_t rec = clumps_data + k * 0x38u;
        m.put(rec + 0x04u, 0xffffffffu);
        m.put(rec + 0x08u, 0xffffffffu);
        m.put(rec + 0x0cu, 0xffffffffu);
        m.put(rec + 0x24u, 0xffffu, 2);
        m.put(rec + 0x26u, 0u, 2);
        m.put(rec + 0x28u, 0u, 1);
        m.put(rec + 0x2au, 0u, 2);
        m.put(rec + 0x2cu, 0xffffu, 2);
        m.put(rec + 0x30u, u(0.0f));
        m.put(rec + 0x34u, 0u, 2);
    }
    for (std::uint32_t k = 0; k < 6u; ++k) {
        const std::uint32_t rec = props_data + k * 0x98u;
        m.put(rec + 0x02u, std::uint32_t(rng() & 0xffu), 1);
        m.put(rec + 0x08u, (k % 2u) ? 3u : 0u, 2);
        m.put(rec + 0x0au, 2u + k, 2);
        m.put(rec + 0x10u, u(1.25f + float(k) * 0.5f));
        m.put(rec + 0x16u, 1u + k, 2);
        m.put(rec + 0x26u, std::uint32_t(k == 0 ? 0xfdu : (2u + k)), 1); // negative and positive int8
        m.put(rec + 0x74u, 0xffffu, 2);
    }

    std::uint32_t root = 0x12340000u;
    if (shape == 0u) {
        // Empty clump, prev_b = -1, new_b = 0 -> avg_zero + new_b_nonpositive_skip
    } else if (shape == 1u) {
        // 2-level child tree + props, prev_b = -1, prev_a = -1 -> use total_count_a
        m.put(clumps_data + 0u * 0x38u + 0x04u, 0xaa000001u);
        m.put(clumps_data + 1u * 0x38u + 0x0cu, 0xbb000002u);
        m.put(clumps_data + 1u * 0x38u + 0x08u, 0x11000001u);
        m.put(clumps_data + 2u * 0x38u + 0x08u, 0x22000002u);
        m.put(props_data + 1u * 0x98u + 0x74u, 3u, 2);
        m.put(clumps_data + 0u * 0x38u + 0x08u, 0x33000004u);
        m.put(props_data + 4u * 0x98u + 0x74u, 5u, 2);
    } else if (shape == 2u) {
        // prev_b == 0 and prev_a valid (5) -> prev_b_zero + prev_a_valid_use_prev
        m.put(clumps_data + 0u * 0x38u + 0x2cu, 0u, 2);
        m.put(clumps_data + 0u * 0x38u + 0x24u, 5u, 2);
        m.put(clumps_data + 0u * 0x38u + 0x08u, 0x44000001u);
    } else if (shape == 3u) {
        // prev_b > 0 (7) -> prev_b_nonzero_skip
        m.put(clumps_data + 0u * 0x38u + 0x2cu, 7u, 2);
        m.put(clumps_data + 0u * 0x38u + 0x08u, 0x55000001u);
    } else if (shape == 4u || shape == 5u) {
        // Dual-NaN scalar SSE in child and prop weighted accumulation
        m.put(clumps_data + 0u * 0x38u + 0x04u, 0x11000001u);
        m.put(clumps_data + 1u * 0x38u + 0x0cu, 0x22000002u);
        m.put(clumps_data + 1u * 0x38u + 0x08u, 0x33000001u);
        m.put(clumps_data + 2u * 0x38u + 0x08u, 0x44000003u);
        m.put(clumps_data + 0u * 0x38u + 0x08u, 0x55000005u);
        m.put(props_data + 1u * 0x98u + 0x08u, 2u, 2);
        m.put(props_data + 1u * 0x98u + 0x10u, 0x7fc00101u);
        m.put(props_data + 3u * 0x98u + 0x08u, 4u, 2);
        m.put(props_data + 3u * 0x98u + 0x10u, 0x7fc00202u);
        m.put(props_data + 5u * 0x98u + 0x08u, 3u, 2);
        m.put(props_data + 5u * 0x98u + 0x10u, (shape == 4u) ? 0x7fc00303u : u(2.5f));
    } else if (shape == 6u) {
        // Negative weights (signed int16) + zero weights + negative alert_level int8
        m.put(clumps_data + 0u * 0x38u + 0x04u, 0x11000001u);
        m.put(clumps_data + 1u * 0x38u + 0x08u, 0x22000000u);
        m.put(props_data + 0u * 0x98u + 0x08u, 0xfffeu, 2); // -2
        m.put(props_data + 0u * 0x98u + 0x16u, 0u, 2);
        m.put(props_data + 0u * 0x98u + 0x26u, 0xfcu, 1); // -4
        m.put(clumps_data + 0u * 0x38u + 0x08u, 0x33000002u);
        m.put(props_data + 2u * 0x98u + 0x08u, 0u, 2);
    } else if (shape == 7u) {
        // Memory faults
        m.put(clumps_data + 0u * 0x38u + 0x04u, 0x11000001u);
        m.put(clumps_data + 0u * 0x38u + 0x08u, 0x22000001u);
        const auto drop = rng() % 5u;
        if (drop == 0u) m.drop(0x52be80u);
        else if (drop == 1u) m.drop(clumps_data + 0x38u);
        else if (drop == 2u) m.drop(0x52be7cu);
        else if (drop == 3u) m.drop(props_data + 0x98u);
        else m.drop(clumps_hdr);
    } else {
        // Randomized acyclic tree + prop chains
        if (rng() % 2u) m.put(clumps_data + 0u * 0x38u + 0x04u, (std::uint32_t(rng()) << 16u) | 1u);
        if (rng() % 2u) m.put(clumps_data + 1u * 0x38u + 0x0cu, (std::uint32_t(rng()) << 16u) | 2u);
        if (rng() % 2u) m.put(clumps_data + 1u * 0x38u + 0x04u, (std::uint32_t(rng()) << 16u) | 3u);
        for (std::uint32_t k = 0; k < 5u; ++k) {
            const std::uint32_t rec = clumps_data + k * 0x38u;
            const auto prev_b_choice = rng() % 4u;
            m.put(rec + 0x2cu, prev_b_choice == 0u ? 0xffffu : (prev_b_choice == 1u ? 0u : (rng() % 5u + 1u)), 2);
            m.put(rec + 0x24u, (rng() % 2u) ? 0xffffu : (rng() % 10u), 2);
            if (rng() % 2u) m.put(rec + 0x08u, (std::uint32_t(rng()) << 16u) | (rng() % 5u));
        }
        for (std::uint32_t k = 0; k < 5u; ++k) {
            const std::uint32_t rec = props_data + k * 0x98u;
            m.put(rec + 0x02u, std::uint32_t(rng() & 0xffu), 1);
            m.put(rec + 0x08u, std::uint32_t(int(rng() % 9u) - 2) & 0xffffu, 2);
            m.put(rec + 0x0au, rng() % 5u, 2);
            m.put(rec + 0x16u, rng() % 5u, 2);
            m.put(rec + 0x10u, u(float(int(rng() % 41u) - 20) * 0.25f));
            m.put(rec + 0x26u, std::uint32_t(int(rng() % 17u) - 4) & 0xffu, 1);
            if (k + 1u < 5u && (rng() % 2u)) m.put(rec + 0x74u, k + 1u, 2);
        }
    }

    m.put(stack + 0u, 0x22223333u);
    m.put(stack + 4u, root);
    random_abi(rng, c, stack);
    return c;
}

bool native(WorldState &s);
void chain(WorldState &s) {
    if (!native(s)) original::run_20a830(s);
}
bool native(WorldState &s) {
    return owner::bridge(s,
        [](auto &v) { original::native_frame_misc_reference_20a830(v); },
        [](auto &v) { chain(v); });
}
void reference(WorldState &s) { original::run_20a830(s); }
} // namespace

int main(int argc, char **argv) try {
    const unsigned cases = argc > 1 ? unsigned(std::stoul(argv[1])) : 4000;
    const std::string mode = argc > 2 ? argv[2] : "";
    set_mode(mode, "HALO2_VERIFY_AI_CLUMP_STATS_ROLLUP");
    std::mt19937 rng(0x20a830u + (census_mode ? 1u : 0u) + (mode == "verify" ? 2u : 0u));
    Totals t;
    for (unsigned n = 0; n < cases; ++n) {
        const auto c = author(rng, n);
        if (!compare(n, c, native, reference, t)) return 1;
    }
    if (!census_mode) check_refusals(author(rng, 2u), native);
    report(cases, t, owner::coverage().load(), unsigned(owner::branch_count), mode);
    return 0;
} catch (const std::exception &e) {
    std::fprintf(stderr, "%s\n", e.what());
    return 1;
}
