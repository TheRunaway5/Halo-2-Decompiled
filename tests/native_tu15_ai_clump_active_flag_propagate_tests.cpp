// Validate native TU1.5 AI clump active-prop flag propagation (20A6E0) against
// its source body in source_ai_frame. Covers recursive child clump trees,
// linked prop chains with bit 7 set/clear, clumps already marked active vs
// newly marked, upper-byte preservation in EBX/EAX/EDX, and memory faults.
#include "campaign/ai/native_tu15_ai_clump_active_flag_propagate.hpp"
#include "native_tu15_frame_misc_harness.hpp"

using namespace frame_misc_harness;
namespace owner = halo2::native_ai_clump_active_flag_propagate_detail;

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
    const auto shape = index % 12u;
    const auto stack = 0x20030000u + std::uint32_t(rng() % 16u) * 4u;

    for (auto at = stack - 0x200u; at < stack + 0x40u; at += 4u) m.put(at, std::uint32_t(rng()));
    for (auto at = clumps_hdr; at < clumps_hdr + 0x60u; at += 4u) m.put(at, std::uint32_t(rng()));
    for (auto at = clumps_data; at < clumps_data + 0x38u * 6u; at += 4u) m.put(at, std::uint32_t(rng()));
    for (auto at = props_hdr; at < props_hdr + 0x60u; at += 4u) m.put(at, std::uint32_t(rng()));
    for (auto at = props_data; at < props_data + 0x98u * 6u; at += 4u) m.put(at, std::uint32_t(rng()));

    m.put(0x52be80u, clumps_hdr);
    m.put(clumps_hdr + 0x44u, clumps_data);
    m.put(0x52be7cu, props_hdr);
    m.put(props_hdr + 0x44u, props_data);

    // Initialize 6 clumps (acyclic tree: parent index < child index)
    for (std::uint32_t k = 0; k < 6u; ++k) {
        const std::uint32_t rec = clumps_data + k * 0x38u;
        m.put(rec + 0x04u, 0xffffffffu); // first_child_clump
        m.put(rec + 0x08u, 0xffffffffu); // first_prop
        m.put(rec + 0x0cu, 0xffffffffu); // next_sibling_clump
        m.put(rec + 0x22u, 0u, 1);       // has_active_prop
    }
    // Initialize 6 props
    for (std::uint32_t k = 0; k < 6u; ++k) {
        const std::uint32_t rec = props_data + k * 0x98u;
        m.put(rec + 0x02u, std::uint32_t(rng() & 0x7fu), 1); // bit 7 clear
        m.put(rec + 0x74u, 0xffffu, 2);                      // next_clump_prop = -1
    }

    std::uint32_t root = 0x12340000u;
    if (shape == 0u) {
        // Leaf clump with no children and no props
    } else if (shape == 1u) {
        // Root with 2 child clumps (1 -> sibling 2), child 2 already active -> marks root
        m.put(clumps_data + 0u * 0x38u + 0x04u, 0xaa000001u);
        m.put(clumps_data + 1u * 0x38u + 0x0cu, 0xbb000002u);
        m.put(clumps_data + 2u * 0x38u + 0x22u, 1u, 1);
    } else if (shape == 2u) {
        // 3-level tree: 0 -> 1 -> 3 (with active prop 2 -> prop 4)
        m.put(clumps_data + 0u * 0x38u + 0x04u, 0x11000001u);
        m.put(clumps_data + 1u * 0x38u + 0x04u, 0x22000003u);
        m.put(clumps_data + 3u * 0x38u + 0x08u, 0x33000002u);
        m.put(props_data + 2u * 0x98u + 0x74u, 4u, 2);
        m.put(props_data + 4u * 0x98u + 0x02u, 0x80u, 1);
    } else if (shape == 3u) {
        // Root already active + active prop chain
        m.put(clumps_data + 0u * 0x38u + 0x22u, 1u, 1);
        m.put(clumps_data + 0u * 0x38u + 0x08u, 0x44000001u);
        m.put(props_data + 1u * 0x98u + 0x02u, 0xffu, 1);
    } else if (shape == 4u) {
        // Multi-prop chain all inactive (bit 7 clear, bits 0..6 noisy)
        m.put(clumps_data + 0u * 0x38u + 0x08u, 0x55000001u);
        m.put(props_data + 1u * 0x98u + 0x02u, 0x7fu, 1);
        m.put(props_data + 1u * 0x98u + 0x74u, 3u, 2);
        m.put(props_data + 3u * 0x98u + 0x02u, 0x55u, 1);
    } else if (shape == 5u) {
        // Memory faults at various loads
        m.put(clumps_data + 0u * 0x38u + 0x04u, 0x11000001u);
        m.put(clumps_data + 0u * 0x38u + 0x08u, 0x22000001u);
        m.put(props_data + 1u * 0x98u + 0x02u, 0x80u, 1);
        const auto drop = rng() % 5u;
        if (drop == 0u) m.drop(0x52be80u);
        else if (drop == 1u) m.drop(clumps_data + 0x38u);
        else if (drop == 2u) m.drop(0x52be7cu);
        else if (drop == 3u) m.drop(props_data + 0x98u);
        else m.drop(clumps_hdr);
    } else {
        // Randomized acyclic tree + prop chains
        root = (std::uint32_t(rng()) << 16u) | (rng() % 3u);
        if (rng() % 2u) m.put(clumps_data + 0u * 0x38u + 0x04u, (std::uint32_t(rng()) << 16u) | 1u);
        if (rng() % 2u) m.put(clumps_data + 1u * 0x38u + 0x0cu, (std::uint32_t(rng()) << 16u) | 2u);
        if (rng() % 2u) m.put(clumps_data + 1u * 0x38u + 0x04u, (std::uint32_t(rng()) << 16u) | 3u);
        if (rng() % 2u) m.put(clumps_data + 2u * 0x38u + 0x0cu, (std::uint32_t(rng()) << 16u) | 4u);
        for (std::uint32_t k = 0; k < 5u; ++k) {
            if (rng() % 3u == 0u) m.put(clumps_data + k * 0x38u + 0x22u, rng() % 2u, 1);
            if (rng() % 2u) m.put(clumps_data + k * 0x38u + 0x08u, (std::uint32_t(rng()) << 16u) | (k % 4u));
        }
        for (std::uint32_t k = 0; k < 5u; ++k) {
            m.put(props_data + k * 0x98u + 0x02u, std::uint32_t(rng() & 0xffu), 1);
            if (k + 1u < 5u && (rng() % 2u)) m.put(props_data + k * 0x98u + 0x74u, k + 1u, 2);
        }
    }

    m.put(stack + 0u, 0x22223333u);
    m.put(stack + 4u, root);
    random_abi(rng, c, stack);
    return c;
}

bool native(WorldState &s);
void chain(WorldState &s) {
    if (!native(s)) original::run_20a6e0(s);
}
bool native(WorldState &s) {
    return owner::bridge(s,
        [](auto &v) { original::native_frame_misc_reference_20a6e0(v); },
        [](auto &v) { chain(v); });
}
void reference(WorldState &s) { original::run_20a6e0(s); }
} // namespace

int main(int argc, char **argv) try {
    const unsigned cases = argc > 1 ? unsigned(std::stoul(argv[1])) : 4000;
    const std::string mode = argc > 2 ? argv[2] : "";
    set_mode(mode, "HALO2_VERIFY_AI_CLUMP_ACTIVE_FLAG_PROPAGATE");
    std::mt19937 rng(0x20a6e0u + (census_mode ? 1u : 0u) + (mode == "verify" ? 2u : 0u));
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
