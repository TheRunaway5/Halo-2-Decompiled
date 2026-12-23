// Validate native TU1.5 effect particle frame compute_perpendicular_vector (11F9C0).
#include "native_tu15_frame_misc_harness.hpp"
#include "rendering/effects/native_tu15_effect_particle_frame_compute_perpendicular_vector.hpp"
#include <bit>
#include <cmath>
#include <cstdio>
#include <cstdlib>
#include <random>
#include <string>

using namespace frame_misc_harness;
namespace owner = halo2::native_effect_particle_frame_compute_perpendicular_vector_detail;

namespace original {
using namespace halo2::physics_world_runtime_detail;
static constexpr std::uint32_t selected(std::uint32_t v, halo2::SourcePhysicsContactImage) { return v; }
static std::uint32_t native_single_spill(long double v, std::uint16_t &st) { return halo2::native_tu15_x87::single_spill(v, st); }
#include "body.inc"
#include "reference.inc"
} // namespace original

namespace {
Case author(std::mt19937 &rng, unsigned n) {
    Case c;
    auto &m = c.memory;
    const std::uint32_t stack = 0x20010800u + (std::uint32_t(rng() % 16u) * 4u);
    for (std::uint32_t off = 0u; off < 0x30u; off += 4u) m.put(stack - 0x20u + off, std::uint32_t(rng()));
    m.put(stack, 0x00123456u);
    random_abi(rng, c, stack);
    const std::uint32_t in_p = 0x20020000u;
    const std::uint32_t out_p = 0x20021000u;
    const std::uint32_t mode = n % 3u;
    const float sign = (n & 4u) ? -1.0f : 1.0f;
    float vx = 0.1f * sign, vy = 0.6f, vz = 0.9f;
    if (mode == 1u) { vx = 0.8f; vy = 0.2f * sign; vz = 0.7f; }
    else if (mode == 2u) { vx = 0.9f; vy = 0.7f; vz = 0.15f * sign; }
    m.put(in_p + 0u, std::bit_cast<std::uint32_t>(vx));
    m.put(in_p + 4u, std::bit_cast<std::uint32_t>(vy));
    m.put(in_p + 8u, std::bit_cast<std::uint32_t>(vz));
    m.put(out_p + 0u, 0u);
    m.put(out_p + 4u, 0u);
    m.put(out_p + 8u, 0u);
    c.abi.gp[0] = out_p;
    c.abi.gp[1] = in_p;
    if (n % 41u == 40u) m.drop(out_p);
    return c;
}
bool native(WorldState &s) { return owner::bridge(s, [](auto &v) { original::native_frame_misc_reference_11f9c0(v); }); }
void reference(WorldState &s) { original::run_11f9c0(s); }
} // namespace

int main(int argc, char **argv) try {
    const unsigned cases = argc > 1 ? unsigned(std::stoul(argv[1])) : 4000;
    const std::string mode = argc > 2 ? argv[2] : "";
    set_mode(mode, "HALO2_VERIFY_EFFECT_PARTICLE_FRAME_COMPUTE_PERPENDICULAR_VECTOR");
    std::mt19937 rng(0x11f9c0u + (census_mode ? 1u : 0u) + (mode == "verify" ? 2u : 0u));
    Totals t;
    for (unsigned n = 0; n < cases; ++n) if (!compare(n, author(rng, n), native, reference, t)) return 1;
    if (!census_mode) check_refusals(author(rng, 0u), native);
    report(cases, t, owner::coverage().load(), unsigned(owner::branch_count), mode);
    return 0;
} catch (const std::exception &e) { std::fprintf(stderr, "%s\n", e.what()); return 1; }
