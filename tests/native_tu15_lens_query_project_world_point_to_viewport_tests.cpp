// Validate native TU1.5 lens query project_world_point_to_viewport (48AF0).
#include "native_tu15_frame_misc_harness.hpp"
#include "rendering/effects/native_tu15_lens_query_project_world_point_to_viewport.hpp"
#include <bit>
#include <cstdio>
#include <cstdlib>
#include <random>
#include <string>

using namespace frame_misc_harness;
namespace owner = halo2::native_lens_query_project_world_point_to_viewport_detail;
namespace logic = halo2::native_lens_query_project_world_point_to_viewport;

namespace original {
using namespace halo2::physics_world_runtime_detail;
static constexpr std::uint32_t selected(std::uint32_t v, halo2::SourcePhysicsContactImage) { return v; }
#include "body.inc"
#include "reference.inc"
} // namespace original

namespace {
void put64(Memory &m, std::uint32_t addr, std::uint64_t v) {
    m.put(addr, std::uint32_t(v & 0xffffffffu));
    m.put(addr + 4u, std::uint32_t(v >> 32u));
}
void fill_words(Memory &m, std::uint32_t base, std::uint32_t count, std::mt19937 &rng) {
    for (std::uint32_t k = 0; k < count; ++k) m.put(base + k * 4u, std::uint32_t(rng()));
}
std::uint32_t rand_f32(std::mt19937 &rng, bool allow_special) {
    if (allow_special) {
        std::mt19937_64 f(rng());
        return special_float(f);
    }
    const float v = float(int(rng() % 401) - 200) * 0.05f;
    return std::bit_cast<std::uint32_t>(v);
}

Case author(std::mt19937 &rng, unsigned n) {
    Case c;
    auto &m = c.memory;
    const std::uint32_t stack = 0x20010800u + (std::uint32_t(rng() % 16u) * 4u);
    fill_words(m, stack - 0x40u, 0x20u, rng);
    m.put(stack, 0x00123456u);
    random_abi(rng, c, stack);
    const std::uint32_t pt = 0x20021000u;
    const std::uint32_t out_pt = 0x20022000u;
    const std::uint32_t out_rad = 0x20023000u;
    const bool sp = (n % 13u == 0u);
    const unsigned shape = n % 6u;
    for (std::uint32_t k = 0; k < 0x40u; ++k) m.put(logic::kViewMatrixAddr + k * 4u, rand_f32(rng, sp));
    for (std::uint32_t k = 0; k < 0x20u; ++k) m.put(logic::kProjMatrixAddr + k * 4u, rand_f32(rng, sp));
    m.put(logic::kViewportTopAddr, 0u, 2);
    m.put(logic::kViewportLeftAddr, 0u, 2);
    m.put(logic::kViewportBottomAddr, 480u, 2);
    m.put(logic::kViewportRightAddr, 640u, 2);
    m.put(logic::kViewportFarClipAddr, (shape == 0u) ? 0x3f800000u : 0x42c80000u);
    m.put(logic::kCameraScaleAddr, (shape == 1u) ? 0x00000000u : 0x3f800000u);
    for (std::uint32_t k = 0; k < 4u; ++k) m.put(pt + k * 4u, rand_f32(rng, sp));
    if (shape >= 2u) {
        // Put well-formed identity-like matrices so w > eps and projected point lands cleanly
        for (std::uint32_t k = 0; k < 16u; ++k) {
            m.put(logic::kViewMatrixAddr + k * 4u, (k % 5u == 0u) ? 0x3f800000u : 0u);
            m.put(logic::kProjMatrixAddr + k * 4u, (k % 5u == 0u) ? 0x3f800000u : 0u);
        }
        m.put(pt + 0u, 0x3f000000u); m.put(pt + 4u, 0x3f000000u); m.put(pt + 8u, 0x40a00000u);
    }
    fill_words(m, out_pt, 8u, rng);
    fill_words(m, out_rad, 8u, rng);
    c.abi.gp[0] = pt;
    c.abi.gp[6] = out_pt;
    m.put(stack + 4u, (shape == 3u) ? 0u : out_rad);
    m.put(logic::kOneFloatAddr, 0x3f800000u);
    m.put(logic::kTwoFloatAddr, 0x40000000u);
    m.put(logic::kHalfFloatAddr, 0x3f000000u);
    m.put(logic::kEpsilonMinAddr, 0x38d1b717u);
    m.put(logic::kDepthScaleAddr, 0x3f800000u);
    if (n % 23u == 22u) m.drop(pt);
    if (n % 29u == 28u && shape >= 2u) m.denied_write = out_pt;
    return c;
}
bool native(WorldState &s) {
    return owner::bridge(s, [](auto &v) { original::native_frame_misc_reference_48af0(v); });
}
void reference(WorldState &s) { original::run_48af0(s); }
} // namespace

int main(int argc, char **argv) try {
    const unsigned cases = argc > 1 ? unsigned(std::stoul(argv[1])) : 4000;
    const std::string mode = argc > 2 ? argv[2] : "";
    set_mode(mode, "HALO2_VERIFY_LENS_QUERY_PROJECT_WORLD_POINT_TO_VIEWPORT");
    std::mt19937 rng(0x48af0u + (census_mode ? 1u : 0u) + (mode == "verify" ? 2u : 0u));
    Totals t;
    for (unsigned n = 0; n < cases; ++n) {
        if (!compare(n, author(rng, n), native, reference, t)) return 1;
    }
    if (!census_mode) check_refusals(author(rng, 0u), native);
    report(cases, t, owner::coverage().load(), unsigned(owner::branch_count), mode);
    return 0;
} catch (const std::exception &e) {
    std::fprintf(stderr, "%s\n", e.what());
    return 1;
}
