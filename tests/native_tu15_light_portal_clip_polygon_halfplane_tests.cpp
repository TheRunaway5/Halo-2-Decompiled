// Validate native TU1.5 2D polygon half-plane clipper (243720).
#include "native_tu15_frame_misc_harness.hpp"
#include "pstencil/native_tu15_light_portal_clip_polygon_halfplane.hpp"
#include <bit>

using namespace frame_misc_harness;
namespace owner = halo2::native_light_portal_clip_polygon_halfplane_detail;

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
    for (std::uint32_t at = stack - 0x1000u; at <= stack + 0x40u; at += 0x1000u) m.put(at, 0u);
    for (std::uint32_t at = stack - 0x680u; at < stack + 0x40u; at += 4u) m.put(at, std::uint32_t(rng()));
    m.put(stack, 0x243a00u);

    const std::uint32_t in_pts = 0x10010000u;
    const std::uint32_t out_pts = 0x10011000u;
    const std::uint32_t plane = 0x10012000u;
    for (std::uint32_t at = 0x10010000u; at < 0x10013000u; at += 0x1000u) m.put(at, 0u);

    put_f32(m, 0x46a30cu, -0.0001f);
    put_f32(m, 0x46a0ecu, 0.0001f);

    // Default half-plane: x >= 0 (nx=1, ny=0, d=0)
    put_f32(m, plane + 0u, 1.0f);
    put_f32(m, plane + 4u, 0.0f);
    put_f32(m, plane + 8u, 0.0f);

    const unsigned scenario = n % 5u;
    std::uint16_t count = 4u;
    std::uint32_t max_out = 16u;
    std::uint32_t out_arg = out_pts;
    if (scenario == 0u) { // all_inside_direct
        put_f32(m, in_pts + 0u, 1.0f); put_f32(m, in_pts + 4u, 0.0f);
        put_f32(m, in_pts + 8u, 2.0f); put_f32(m, in_pts + 12u, 0.0f);
        put_f32(m, in_pts + 16u, 2.0f); put_f32(m, in_pts + 20u, 2.0f);
        put_f32(m, in_pts + 24u, 1.0f); put_f32(m, in_pts + 28u, 2.0f);
    } else if (scenario == 1u) { // all_inside_aliased
        out_arg = in_pts;
        put_f32(m, in_pts + 0u, 1.0f); put_f32(m, in_pts + 4u, 0.0f);
        put_f32(m, in_pts + 8u, 3.0f); put_f32(m, in_pts + 12u, 0.0f);
        put_f32(m, in_pts + 16u, 3.0f); put_f32(m, in_pts + 20u, 1.0f);
        put_f32(m, in_pts + 24u, 1.0f); put_f32(m, in_pts + 28u, 1.0f);
    } else if (scenario == 2u) { // all_outside
        put_f32(m, in_pts + 0u, -2.0f); put_f32(m, in_pts + 4u, 0.0f);
        put_f32(m, in_pts + 8u, -1.0f); put_f32(m, in_pts + 12u, 0.0f);
        put_f32(m, in_pts + 16u, -1.0f); put_f32(m, in_pts + 20u, 1.0f);
        put_f32(m, in_pts + 24u, -2.0f); put_f32(m, in_pts + 28u, 1.0f);
    } else if (scenario == 3u) { // split_clipped (includes on-plane vertex)
        count = 5u;
        put_f32(m, in_pts + 0u, -1.0f); put_f32(m, in_pts + 4u, -1.0f);
        put_f32(m, in_pts + 8u, 1.0f); put_f32(m, in_pts + 12u, -1.0f);
        put_f32(m, in_pts + 16u, 1.0f); put_f32(m, in_pts + 20u, 1.0f);
        put_f32(m, in_pts + 24u, 0.0f); put_f32(m, in_pts + 28u, 1.0f); // on-plane
        put_f32(m, in_pts + 32u, -1.0f); put_f32(m, in_pts + 36u, 1.0f);
    } else { // split_with_degenerate_edge_or_cap
        max_out = (n & 8u) ? 1u : 2u;
        put_f32(m, in_pts + 0u, -1.0f); put_f32(m, in_pts + 4u, 0.0f);
        put_f32(m, in_pts + 8u, 1.0f); put_f32(m, in_pts + 12u, 0.0f);
        put_f32(m, in_pts + 16u, 1.0f); put_f32(m, in_pts + 20u, 1.0f);
        put_f32(m, in_pts + 24u, -1.0f); put_f32(m, in_pts + 28u, 1.0f);
    }

    m.put(stack + 4u, max_out);
    m.put(stack + 8u, out_arg);

    random_abi(rng, c, stack);
    c.abi.gp[0] = (c.abi.gp[0] & 0xffff0000u) | count;
    c.abi.gp[1] = in_pts;
    c.abi.gp[3] = plane;
    // Set XMM1 low lane to tolerance 0.001f
    c.abi.xmm[1][0] = std::bit_cast<std::uint32_t>(0.001f);
    return c;
}

bool native(WorldState &s) {
    return owner::bridge(s, [](auto &v) { original::native_frame_misc_reference_243720(v); });
}
void reference(WorldState &s) { original::run_243720(s); }
} // namespace

int main(int argc, char **argv) try {
    const unsigned cases = argc > 1 ? unsigned(std::stoul(argv[1])) : 4000;
    const std::string mode = argc > 2 ? argv[2] : "";
    set_mode(mode, "HALO2_VERIFY_LIGHT_PORTAL_CLIP_POLYGON_HALFPLANE");
    std::mt19937 rng(0x243720u + (census_mode ? 1u : 0u) + (mode == "verify" ? 2u : 0u));
    Totals t;
    for (unsigned n = 0; n < cases; ++n) {
        if (!compare(n, author(rng, n), native, reference, t)) return 1;
    }
    auto fc = author(rng, 3u);
    fc.memory.drop(0x10010000u);
    if (!compare(cases, fc, native, reference, t)) return 1;
    if (!census_mode) check_refusals(author(rng, 3u), native);
    report(cases, t, owner::coverage().load(), unsigned(owner::branch_count), mode);
    return 0;
} catch (const std::exception &e) {
    std::fprintf(stderr, "%s\n", e.what());
    return 1;
}
