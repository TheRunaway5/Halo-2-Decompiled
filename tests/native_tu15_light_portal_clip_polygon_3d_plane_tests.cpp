// Validate native TU1.5 3D polygon plane clipper (122640).
#include "native_tu15_frame_misc_harness.hpp"
#include "pstencil/native_tu15_light_portal_clip_polygon_3d_plane.hpp"
#include <bit>

using namespace frame_misc_harness;
namespace owner = halo2::native_light_portal_clip_polygon_3d_plane_detail;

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
    for (std::uint32_t at = stack - 0x80u; at < stack + 0x40u; at += 4u) m.put(at, std::uint32_t(rng()));
    m.put(stack, 0x122c00u);

    const std::uint32_t plane = 0x10010000u;
    const std::uint32_t in_verts = 0x10011000u;
    const std::uint32_t out_verts = 0x10012000u;
    for (std::uint32_t at = 0x10010000u; at < 0x10013000u; at += 0x1000u) m.put(at, 0u);

    put_f32(m, plane + 0u, 1.0f);
    put_f32(m, plane + 4u, 0.0f);
    put_f32(m, plane + 8u, 0.0f);
    put_f32(m, plane + 12u, 0.0f);

    const unsigned scenario = n % 5u;
    std::int32_t count = 4;
    std::uint32_t max_out = 32u;
    const std::uint8_t front_side = (n & 8u) ? 1u : 0u;
    if (scenario == 0u) { // empty_input
        count = (n & 8u) ? 0 : -1;
    } else if (scenario == 1u) { // scalar_only (1..3 verts crossing plane)
        count = 1 + int(pick(3u));
    } else if (scenario == 2u) { // unrolled_exact (4 or 8 verts)
        count = (n & 16u) ? 4 : 8;
    } else if (scenario == 3u) { // unrolled_with_tail (5..7 verts)
        count = 5 + int(pick(3u));
    } else { // capacity_capped
        count = 6;
        max_out = 1u + pick(3u);
    }
    for (int i = 0; i < count; ++i) {
        // Alternate sides of x = 0 so every crossing/keep branch is exercised
        const float x = ((i + int(n)) & 1) ? 1.5f : -1.5f;
        const float y = float(i) * 0.5f;
        const float z = float(i) * -0.25f;
        put_f32(m, in_verts + std::uint32_t(i) * 12u + 0u, x);
        put_f32(m, in_verts + std::uint32_t(i) * 12u + 4u, y);
        put_f32(m, in_verts + std::uint32_t(i) * 12u + 8u, z);
    }

    // 7 stack args: [plane, front_side, eps, in_count, in_verts, max_out, out_verts]
    m.put(stack + 4u, plane);
    m.put(stack + 8u, front_side);
    put_f32(m, stack + 0xcu, 0.01f);
    m.put(stack + 0x10u, std::uint32_t(count));
    m.put(stack + 0x14u, in_verts);
    m.put(stack + 0x18u, max_out);
    m.put(stack + 0x1cu, out_verts);

    random_abi(rng, c, stack);
    return c;
}

bool native(WorldState &s) {
    return owner::bridge(s, [](auto &v) { original::native_frame_misc_reference_122640(v); });
}
void reference(WorldState &s) { original::run_122640(s); }
} // namespace

int main(int argc, char **argv) try {
    const unsigned cases = argc > 1 ? unsigned(std::stoul(argv[1])) : 4000;
    const std::string mode = argc > 2 ? argv[2] : "";
    set_mode(mode, "HALO2_VERIFY_LIGHT_PORTAL_CLIP_POLYGON_3D_PLANE");
    std::mt19937 rng(0x122640u + (census_mode ? 1u : 0u) + (mode == "verify" ? 2u : 0u));
    Totals t;
    for (unsigned n = 0; n < cases; ++n) {
        if (!compare(n, author(rng, n), native, reference, t)) return 1;
    }
    auto fc = author(rng, 2u);
    fc.memory.drop(0x10011000u);
    if (!compare(cases, fc, native, reference, t)) return 1;
    if (!census_mode) check_refusals(author(rng, 3u), native);
    report(cases, t, owner::coverage().load(), unsigned(owner::branch_count), mode);
    return 0;
} catch (const std::exception &e) {
    std::fprintf(stderr, "%s\n", e.what());
    return 1;
}
