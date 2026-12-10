// Validate native TU1.5 point-vs-convex-prism containment test (24F090).
#include "native_tu15_frame_misc_harness.hpp"
#include "gameplay/world/native_tu15_point_in_prism_test.hpp"

using namespace frame_misc_harness;
namespace owner = halo2::native_point_in_prism_test_detail;

namespace original {
using namespace halo2::physics_world_runtime_detail;
using frame_misc_harness::sign_extend;
#include "body.inc"
#include "reference.inc"
} // namespace original

namespace {
Case author(std::mt19937 &rng, unsigned n) {
    Case c;
    auto &m = c.memory;
    const auto pick = [&](std::uint32_t k) { return std::uint32_t(rng() % k); };
    const unsigned shape = n % 11u;
    const auto stack = 0x20010400u + pick(32u) * 4u;
    constexpr std::uint32_t prism = 0x20020000u;
    constexpr std::uint32_t pt = 0x20021000u;
    constexpr std::uint32_t out_plane = 0x20022000u;
    constexpr std::uint32_t out_depth = 0x20023000u;

    for (std::uint32_t at = stack - 0x40u; at < stack + 0x20u; at += 4u)
        m.put(at, std::uint32_t(rng()));
    m.put(stack, 0x24f39du);
    m.put(stack + 4u, out_depth);
    m.put(stack + 8u, out_plane);

    // Populate projection axis lookup table at 0x44ac8c (6 entries of 3 int16s: u, v, pad).
    // (axis 0..2, mirror 0..1) -> index = (mirror + axis*2), offset = index * 6
    const std::int16_t uv_pairs[6][2]{{1,2},{2,1},{2,0},{0,2},{0,1},{1,0}};
    for (unsigned i = 0; i < 6u; ++i) {
        m.put(0x44ac8cu + i * 6u, static_cast<std::uint16_t>(uv_pairs[i][0]), 2);
        m.put(0x44ac8eu + i * 6u, static_cast<std::uint16_t>(uv_pairs[i][1]), 2);
    }

    // Z-aligned prism: normal=(0,0,1), plane_d=1.0, height=4.0, proj_axis=2, mirror=0 -> u=x(0), v=y(1).
    m.put(prism + 0x10u, std::bit_cast<std::uint32_t>(0.0f));
    m.put(prism + 0x14u, std::bit_cast<std::uint32_t>(0.0f));
    m.put(prism + 0x18u, std::bit_cast<std::uint32_t>(1.0f));
    m.put(prism + 0x1cu, std::bit_cast<std::uint32_t>(1.0f));
    m.put(prism + 0x20u, std::bit_cast<std::uint32_t>(4.0f));
    m.put(prism + 0x24u, 2u, 2);
    m.put(prism + 0x26u, 0u, 1);

    // CCW square [(-2,-2), (2,-2), (2,2), (-2,2)]
    const float vx[4]{-2.0f, 2.0f, 2.0f, -2.0f};
    const float vy[4]{-2.0f, -2.0f, 2.0f, 2.0f};
    const std::int32_t vcount = (shape == 3u) ? 0 : 4;
    m.put(prism + 0x28u, std::uint32_t(vcount));
    for (unsigned i = 0; i < 4u; ++i) {
        m.put(prism + 0x2cu + i * 8u, std::bit_cast<std::uint32_t>(vx[i]));
        m.put(prism + 0x30u + i * 8u, std::bit_cast<std::uint32_t>(vy[i]));
    }

    float px = 0.25f, py = -0.5f, pz = 2.5f;
    if (shape == 0u) pz = 0.5f; // below base plane (dist = -0.5)
    else if (shape == 1u) pz = 6.0f; // above top plane (dist = 5.0 >= 4.0)
    else if (shape == 2u) px = 5.0f; // outside polygon edge
    else if (shape >= 4u && shape <= 7u) {
        px = float(int(pick(3u)) - 1) * 0.5f;
        py = float(int(pick(3u)) - 1) * 0.5f;
        pz = 1.5f + float(pick(3u));
    }

    m.put(pt + 0u, std::bit_cast<std::uint32_t>(px));
    m.put(pt + 4u, std::bit_cast<std::uint32_t>(py));
    m.put(pt + 8u, std::bit_cast<std::uint32_t>(pz));
    for (std::uint32_t at = out_plane; at < out_plane + 0x10u; at += 4u) m.put(at, 0u);
    m.put(out_depth, 0u);

    if (shape == 8u) m.drop(prism);
    else if (shape == 9u) m.drop(pt);
    else if (shape == 10u) m.drop(out_plane);

    random_abi(rng, c, stack);
    c.abi.gp[0] = prism;
    c.abi.gp[1] = pt;
    return c;
}

bool native(WorldState &s) {
    return owner::bridge(s, [](auto &v) { original::native_frame_misc_reference_24f090(v); });
}
void reference(WorldState &s) { original::run_24f090(s); }
} // namespace

int main(int argc, char **argv) try {
    const unsigned cases = argc > 1 ? unsigned(std::stoul(argv[1])) : 4000;
    const std::string mode = argc > 2 ? argv[2] : "";
    set_mode(mode, "HALO2_VERIFY_POINT_IN_PRISM_TEST");
    std::mt19937 rng(0x24f090u + (census_mode ? 1u : 0u) + (mode == "verify" ? 2u : 0u));
    Totals t;
    for (unsigned n = 0; n < cases; ++n) {
        if (!compare(n, author(rng, n), native, reference, t)) return 1;
    }
    if (!census_mode) check_refusals(author(rng, 4u), native);
    report(cases, t, owner::coverage().load(), unsigned(owner::branch_count), mode);
    return 0;
} catch (const std::exception &e) {
    std::fprintf(stderr, "%s\n", e.what());
    return 1;
}
