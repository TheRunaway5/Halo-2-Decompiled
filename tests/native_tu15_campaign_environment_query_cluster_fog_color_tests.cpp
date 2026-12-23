// Validate native TU1.5 campaign environment query_cluster_fog_color (14DE90).
#include "native_tu15_frame_misc_harness.hpp"
#include "campaign/native_tu15_campaign_environment_query_cluster_fog_color.hpp"
#include <cstdio>
#include <cstdlib>
#include <random>
#include <string>

using namespace frame_misc_harness;
namespace owner = halo2::native_campaign_environment_query_cluster_fog_color_detail;
namespace logic = halo2::native_campaign_environment_query_cluster_fog_color;

namespace original {
using namespace halo2::physics_world_runtime_detail;
#include "body.inc"
#include "reference.inc"
} // namespace original

namespace {
Case author(std::mt19937 &rng, unsigned n) {
    Case c;
    auto &m = c.memory;
    const std::uint32_t stack = 0x20010800u + (std::uint32_t(rng() % 16u) * 4u);
    for (std::uint32_t k = 0; k < 16u; ++k) m.put(stack - 0x20u + k * 4u, std::uint32_t(rng()));
    m.put(stack, 0x00123456u);
    random_abi(rng, c, stack);
    const std::uint32_t scen = 0x20020000u;
    const std::uint32_t bsp = 0x20021000u;
    const std::uint32_t clusters = 0x20022000u;
    const std::uint32_t fog_arr = 0x20023000u;
    const std::uint32_t tags = 0x20024000u;
    const std::uint32_t tdef = 0x20025000u;
    const std::uint32_t out_idx = 0x20026000u;
    const std::uint32_t out_has = 0x20027000u;
    const std::uint32_t out_rgb = 0x20028000u;
    m.put(out_idx, 0u); m.put(out_has, 0u);
    for (std::uint32_t k = 0; k < 4u; ++k) m.put(out_rgb + k * 4u, 0u);
    for (std::uint32_t k = 0; k < 48u; ++k) m.put(tdef + k * 4u, std::uint32_t(rng()));

    const unsigned shape = n % 7u;
    c.abi.gp[1] = (shape == 0u) ? 0xffffffffu : 1u; // ecx = cluster_idx
    c.abi.gp[2] = out_idx;
    c.abi.gp[3] = out_has;
    c.abi.gp[7] = out_rgb;

    m.put(logic::kScenarioPtrAddr, scen);
    m.put(logic::kStructureBspPtrAddr, bsp);
    m.put(logic::kTagInstancesPtrAddr, tags);
    m.put(bsp + 0xa0u, clusters);
    m.put(clusters + 1u * 0xb0u + 0x6eu, (shape == 1u || shape == 2u) ? 0xffu : 0u, 1);
    m.put(scen + 0x12u, (shape == 2u) ? 2u : 0u, 1);
    m.put(scen + 8u, 2u);
    m.put(scen + 0xcu, fog_arr);
    m.put(fog_arr + 4u, (shape == 3u) ? 0xffffffffu : 0x00010002u);
    m.put(tags + 2u * 16u + 8u, (shape == 4u) ? 0u : tdef);
    m.put(tdef + 4u, 0x12345678u);
    m.put(tdef + 0x10u, (shape == 5u) ? 0x00u : 0x20u, 1);
    if (n % 23u == 22u && shape == 6u) m.drop(tdef);
    if (n % 29u == 28u && shape == 6u) m.denied_write = out_rgb + 4u;
    return c;
}
bool native(WorldState &s) { return owner::bridge(s, [](auto &v) { original::native_frame_misc_reference_14de90(v); }); }
void reference(WorldState &s) { original::run_14de90(s); }
} // namespace

int main(int argc, char **argv) try {
    const unsigned cases = argc > 1 ? unsigned(std::stoul(argv[1])) : 4000;
    const std::string mode = argc > 2 ? argv[2] : "";
    set_mode(mode, "HALO2_VERIFY_CAMPAIGN_ENVIRONMENT_QUERY_CLUSTER_FOG_COLOR");
    std::mt19937 rng(0x14de90u + (census_mode ? 1u : 0u) + (mode == "verify" ? 2u : 0u));
    Totals t;
    for (unsigned n = 0; n < cases; ++n) if (!compare(n, author(rng, n), native, reference, t)) return 1;
    if (!census_mode) check_refusals(author(rng, 0u), native);
    report(cases, t, owner::coverage().load(), unsigned(owner::branch_count), mode);
    return 0;
} catch (const std::exception &e) { std::fprintf(stderr, "%s\n", e.what()); return 1; }
