// Validate native TU1.5 effect particle frame compute_particle_speed_clamped (2501C0).
#include "native_tu15_frame_misc_harness.hpp"
#include "rendering/effects/native_tu15_effect_particle_frame_compute_particle_speed_clamped.hpp"
#include <bit>
#include <cmath>
#include <cstdio>
#include <cstdlib>
#include <random>
#include <string>

using namespace frame_misc_harness;
namespace owner = halo2::native_effect_particle_frame_compute_particle_speed_clamped_detail;
namespace logic = halo2::native_effect_particle_frame_compute_particle_speed_clamped;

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
    m.put(stack - 4u, std::uint32_t(rng()));
    m.put(stack, 0x00123456u);
    random_abi(rng, c, stack);
    if (n % 17u != 16u) c.abi.x87_depth = n % 4u;
    const std::uint32_t part = 0x20020000u;
    const std::uint32_t mode = n % 3u;
    float vx = 0.1f, vy = 0.1f, vz = 0.1f;
    if (mode == 1u) { vx = 0.6f; vy = 0.6f; vz = 0.4f; }
    else if (mode == 2u) { vx = 1.5f; vy = 1.2f; vz = 0.9f; }
    m.put(part + 0x28u, std::bit_cast<std::uint32_t>(vx));
    m.put(part + 0x2cu, std::bit_cast<std::uint32_t>(vy));
    m.put(part + 0x30u, std::bit_cast<std::uint32_t>(vz));
    m.put(logic::kSpeedOffsetFloatAddr, std::bit_cast<std::uint32_t>(0.5f));
    m.put(logic::kEpsilonFloatAddr, std::bit_cast<std::uint32_t>(0.0001f));
    m.put(logic::kOneFloatAddr, std::bit_cast<std::uint32_t>(1.0f));
    c.abi.gp[0] = part;
    if (n % 41u == 40u) m.drop(part);
    return c;
}
bool native(WorldState &s) { return owner::bridge(s, [](auto &v) { original::native_frame_misc_reference_2501c0(v); }); }
void reference(WorldState &s) { original::run_2501c0(s); }
} // namespace

int main(int argc, char **argv) try {
    const unsigned cases = argc > 1 ? unsigned(std::stoul(argv[1])) : 4000;
    const std::string mode = argc > 2 ? argv[2] : "";
    set_mode(mode, "HALO2_VERIFY_EFFECT_PARTICLE_FRAME_COMPUTE_PARTICLE_SPEED_CLAMPED");
    std::mt19937 rng(0x2501c0u + (census_mode ? 1u : 0u) + (mode == "verify" ? 2u : 0u));
    Totals t;
    for (unsigned n = 0; n < cases; ++n) if (!compare(n, author(rng, n), native, reference, t)) return 1;
    if (!census_mode) check_refusals(author(rng, 0u), native);
    report(cases, t, owner::coverage().load(), unsigned(owner::branch_count), mode);
    return 0;
} catch (const std::exception &e) { std::fprintf(stderr, "%s\n", e.what()); return 1; }
