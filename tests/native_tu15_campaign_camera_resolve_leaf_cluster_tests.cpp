// Validate native TU1.5 campaign camera leaf-to-cluster lookup (11E720).
#include "native_tu15_frame_misc_harness.hpp"
#include "campaign/native_tu15_campaign_camera_resolve_leaf_cluster.hpp"

using namespace frame_misc_harness;
namespace owner = halo2::native_campaign_camera_resolve_leaf_cluster_detail;

namespace original {
using namespace halo2::physics_world_runtime_detail;
#include "body.inc"
#include "reference.inc"
} // namespace original

namespace {
Case author(std::mt19937 &rng, unsigned n) {
    Case c;
    auto &m = c.memory;
    const std::uint32_t stack = 0x20010800u + (rng() % 8u) * 4u;
    const std::uint32_t bsp = 0x10010000u;
    const std::uint32_t leaves = 0x10020000u;
    for (std::uint32_t a = stack - 0x40u; a < stack + 0x40u; a += 4u) m.put(a, std::uint32_t(rng()));
    m.put(0x4ecc18u, bsp);
    m.put(bsp + 0x30u, leaves);
    for (std::uint32_t i = 0; i < 32u; ++i) {
        m.put(leaves + i * 8u, std::uint32_t(rng()));
        m.put(leaves + i * 8u + 4u, std::uint32_t(rng()));
    }
    m.put(stack, 0x11e740u);
    random_abi(rng, c, stack);
    if ((n % 3u) == 0u) {
        c.abi.gp[0] = 0xffffffffu;
    } else {
        c.abi.gp[0] = rng() % 32u;
        if ((n % 3u) == 1u) m.put(leaves + c.abi.gp[0] * 8u, 0xfffeu, 2);
    }
    return c;
}
bool native(WorldState &s) {
    return owner::bridge(s, [](auto &v) { original::native_frame_misc_reference_11e720(v); });
}
} // namespace

int main(int argc, char **argv) try {
    const unsigned cases = argc > 1 ? unsigned(std::stoul(argv[1])) : 4000;
    const std::string mode = argc > 2 ? argv[2] : "";
    set_mode(mode, "HALO2_VERIFY_CAMPAIGN_CAMERA_RESOLVE_LEAF_CLUSTER");
    std::mt19937 rng(0x11e720u + (census_mode ? 1u : 0u) + (mode == "verify" ? 2u : 0u));
    Totals t;
    for (unsigned n = 0; n < cases; ++n) {
        if (!compare(n, author(rng, n), native, original::run_11e720, t)) return 1;
    }
    auto fc = author(rng, 1u);
    fc.memory.drop(0x10020000u);
    if (!compare(cases, fc, native, original::run_11e720, t)) return 1;
    if (!census_mode) check_refusals(author(rng, 1u), native);
    report(cases, t, owner::coverage().load(), unsigned(owner::branch_count), mode);
    return 0;
} catch (const std::exception &e) {
    std::fprintf(stderr, "%s\n", e.what());
    return 1;
}
