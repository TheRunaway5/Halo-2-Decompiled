// Validate native TU1.5 portal cluster bounding-box merge (175AD0).
#include "native_tu15_frame_misc_harness.hpp"
#include "pstencil/native_tu15_light_portal_merge_cluster_bounds.hpp"
#include <bit>

using namespace frame_misc_harness;
namespace owner = halo2::native_light_portal_merge_cluster_bounds_detail;

namespace {
void put_f32(Memory &m, std::uint32_t addr, float v) {
    m.put(addr, std::bit_cast<std::uint32_t>(v));
}
} // namespace

namespace original {
using namespace halo2::physics_world_runtime_detail;
#include "body.inc"
#include "reference.inc"
} // namespace original

namespace {
Case author(std::mt19937 &rng, unsigned n) {
    Case c;
    auto &m = c.memory;
    const auto pick = [&](std::uint32_t k) { return std::uint32_t(rng() % k); };

    const std::uint32_t stack = 0x20010800u + pick(16u) * 4u;
    for (std::uint32_t at = stack - 0x60u; at < stack + 0x40u; at += 4u) m.put(at, std::uint32_t(rng()));
    m.put(stack, 0x175e00u);

    const std::uint32_t world = 0x10010000u;
    const std::uint32_t bucket = 0x10011000u;
    const std::uint32_t pool = 0x10012000u;
    for (std::uint32_t at = 0x10010000u; at < 0x10014000u; at += 0x1000u) m.put(at, 0u);

    m.put(0x4ecc18u, world);
    put_f32(m, 0x449fd4u, 1.25f);
    m.put(stack + 4u, pool);

    auto set_node = [&](unsigned idx, float x0, float x1, float y0, float y1, float depth) {
        const std::uint32_t node = pool + 4u + idx * 0x6cu;
        put_f32(m, node + 0xcu, x0);
        put_f32(m, node + 0x10u, x1);
        put_f32(m, node + 0x14u, y0);
        put_f32(m, node + 0x18u, y1);
        put_f32(m, node + 0x24u, depth);
        m.put(node + 0x28u, 0xffffffffu);
    };

    const unsigned scenario = n % 5u;
    if (scenario == 0u) { // zero_clusters
        m.put(world + 0x9cu, 0u);
    } else if (scenario == 1u) { // no_occupied_buckets
        m.put(world + 0x9cu, 3u);
    } else if (scenario == 2u) { // single_node_buckets_only
        m.put(world + 0x9cu, 2u);
        m.put(bucket + 0u, 1u); // cluster 0 occupied
        m.put(bucket + 0x40u + 0u, 0u, 2);
        m.put(bucket + 0x440u + 0u, 0xffffu, 2);
        set_node(0, 0.0f, 1.0f, 0.0f, 1.0f, 1.0f);
    } else if (scenario == 3u) { // pairs_tested_no_merge (far-apart small boxes)
        m.put(world + 0x9cu, 2u);
        m.put(bucket + 0u, 1u);
        m.put(bucket + 0x40u + 0u, 0u, 2);
        m.put(bucket + 0x440u + 0u, 1u, 2);
        m.put(bucket + 0x440u + 2u, 0xffffu, 2);
        set_node(0, 0.0f, 1.0f, 0.0f, 1.0f, 1.0f);
        set_node(1, 10.0f, 11.0f, 10.0f, 11.0f, 2.0f);
    } else { // merged_nodes (overlapping boxes)
        m.put(world + 0x9cu, 2u);
        m.put(bucket + 0u, 1u);
        m.put(bucket + 0x40u + 0u, 0u, 2);
        m.put(bucket + 0x440u + 0u, 1u, 2);
        m.put(bucket + 0x440u + 2u, 2u, 2);
        m.put(bucket + 0x440u + 4u, 0xffffu, 2);
        set_node(0, 0.0f, 2.0f, 0.0f, 2.0f, (n & 8u) ? 0.5f : 3.0f);
        set_node(1, 0.5f, 2.5f, 0.5f, 2.5f, 1.5f);
        set_node(2, 0.2f, 2.2f, 0.2f, 2.2f, 2.5f);
    }

    random_abi(rng, c, stack);
    c.abi.gp[6] = bucket;
    return c;
}

bool native(WorldState &s) {
    return owner::bridge(s, [](auto &v) { original::native_frame_misc_reference_175ad0(v); });
}
void reference(WorldState &s) { original::run_175ad0(s); }
} // namespace

int main(int argc, char **argv) try {
    const unsigned cases = argc > 1 ? unsigned(std::stoul(argv[1])) : 4000;
    const std::string mode = argc > 2 ? argv[2] : "";
    set_mode(mode, "HALO2_VERIFY_LIGHT_PORTAL_MERGE_CLUSTER_BOUNDS");
    std::mt19937 rng(0x175ad0u + (census_mode ? 1u : 0u) + (mode == "verify" ? 2u : 0u));
    Totals t;
    for (unsigned n = 0; n < cases; ++n) {
        if (!compare(n, author(rng, n), native, reference, t)) return 1;
    }
    auto fc = author(rng, 4u);
    fc.memory.drop(0x10010000u);
    if (!compare(cases, fc, native, reference, t)) return 1;
    if (!census_mode) check_refusals(author(rng, 4u), native);
    report(cases, t, owner::coverage().load(), unsigned(owner::branch_count), mode);
    return 0;
} catch (const std::exception &e) {
    std::fprintf(stderr, "%s\n", e.what());
    return 1;
}
