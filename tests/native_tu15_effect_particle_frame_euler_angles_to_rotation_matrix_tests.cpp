// Validate native TU1.5 effect particle frame euler_angles_to_rotation_matrix (1458A0).
#include "native_tu15_frame_misc_harness.hpp"
#include "rendering/effects/native_tu15_effect_particle_frame_euler_angles_to_rotation_matrix.hpp"
#include <bit>
#include <cstdio>
#include <cstdlib>
#include <random>
#include <string>

using namespace frame_misc_harness;
namespace owner = halo2::native_effect_particle_frame_euler_angles_to_rotation_matrix_detail;

namespace original {
using namespace halo2::physics_world_runtime_detail;
static constexpr std::uint32_t selected(std::uint32_t v, halo2::SourcePhysicsContactImage) { return v; }
static std::uint32_t native_single_spill(long double v, std::uint16_t &st) { return halo2::native_tu15_x87::single_spill(v, st); }
static long double native_fcos(long double v, std::uint16_t &st) { return halo2::native_tu15_x87::fcos(v, st); }
static long double native_fsin(long double v, std::uint16_t &st) { return halo2::native_tu15_x87::fsin(v, st); }
#include "body.inc"
#include "reference.inc"
} // namespace original

namespace {
Case author(std::mt19937 &rng, unsigned n) {
    Case c;
    auto &m = c.memory;
    const std::uint32_t stack = 0x20010800u + (std::uint32_t(rng() % 16u) * 4u);
    for (std::uint32_t off = 0u; off < 0x40u; off += 4u) m.put(stack - 0x20u + off, std::uint32_t(rng()));
    m.put(stack, 0x00123456u);
    random_abi(rng, c, stack);
    const std::uint32_t out = 0x20020000u;
    for (std::uint32_t off = 0u; off < 0x24u; off += 4u) m.put(out + off, 0u);
    const float roll = -3.14f + 0.13f * float(n % 48u);
    const float pitch = -1.5f + 0.09f * float(n % 32u);
    const float yaw = -3.14f + 0.17f * float(n % 36u);
    m.put(stack + 4u, std::bit_cast<std::uint32_t>(roll));
    m.put(stack + 8u, std::bit_cast<std::uint32_t>(pitch));
    m.put(stack + 12u, std::bit_cast<std::uint32_t>(yaw));
    c.abi.gp[0] = out;
    if (n % 41u == 40u) m.drop(out);
    return c;
}
bool native(WorldState &s) { return owner::bridge(s, [](auto &v) { original::native_frame_misc_reference_1458a0(v); }); }
void reference(WorldState &s) { original::run_1458a0(s); }
} // namespace

int main(int argc, char **argv) try {
    const unsigned cases = argc > 1 ? unsigned(std::stoul(argv[1])) : 4000;
    const std::string mode = argc > 2 ? argv[2] : "";
    set_mode(mode, "HALO2_VERIFY_EFFECT_PARTICLE_FRAME_EULER_ANGLES_TO_ROTATION_MATRIX");
    std::mt19937 rng(0x1458a0u + (census_mode ? 1u : 0u) + (mode == "verify" ? 2u : 0u));
    Totals t;
    for (unsigned n = 0; n < cases; ++n) if (!compare(n, author(rng, n), native, reference, t)) return 1;
    if (!census_mode) check_refusals(author(rng, 0u), native);
    report(cases, t, owner::coverage().load(), unsigned(owner::branch_count), mode);
    return 0;
} catch (const std::exception &e) { std::fprintf(stderr, "%s\n", e.what()); return 1; }
