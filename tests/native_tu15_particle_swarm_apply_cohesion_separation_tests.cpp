// Validate native TU1.5 particle swarm cohesion/separation steering force (2C3480).
#include "native_tu15_frame_misc_harness.hpp"
#include "rendering/effects/native_tu15_particle_swarm_apply_cohesion_separation.hpp"
#include <bit>

using namespace frame_misc_harness;
namespace owner = halo2::native_particle_swarm_apply_cohesion_separation_detail;

namespace {
std::uint32_t rsqrt_service(std::uint32_t bits) {
    return std::bit_cast<std::uint32_t>(_mm_cvtss_f32(_mm_rsqrt_ss(_mm_set_ss(std::bit_cast<float>(bits)))));
}
} // namespace

namespace original {
using namespace halo2::physics_world_runtime_detail;
static constexpr std::uint32_t selected(std::uint32_t v, halo2::SourcePhysicsContactImage) { return v; }
static std::uint32_t source_estimate(WorldState &s, std::uint32_t input) {
    if (!s.services.reciprocal_sqrt)
        throw std::runtime_error("Required original contact RSQRTSS owner unavailable");
    return s.services.reciprocal_sqrt(input);
}
#include "body.inc"
#include "reference.inc"
} // namespace original

namespace {
Case author(std::mt19937 &rng, unsigned n) {
    Case c;
    auto &m = c.memory;
    const auto pick = [&](std::uint32_t k) { return std::uint32_t(rng() % k); };
    const auto rflt = [&]() { return (float(int(rng() % 2001) - 1000)) * 0.01f; };
    const unsigned shape = n % 8u;
    const auto stack = 0x20010400u + pick(32u) * 4u;
    constexpr std::uint32_t nbr = 0x20020000u;
    constexpr std::uint32_t self = 0x20020100u;
    constexpr std::uint32_t accel = 0x20020200u;

    for (std::uint32_t at = stack - 0x40u; at < stack + 0x20u; at += 4u) m.put(at, std::uint32_t(rng()));
    m.put(stack, 0x2c35f0u);

    m.put(0x46a0ecu, std::bit_cast<std::uint32_t>(0.0001f));
    m.put(0x46a178u, std::bit_cast<std::uint32_t>(0.001f));
    m.put(0x46a0d0u, std::bit_cast<std::uint32_t>(1.0f));

    // Coincident positions on shapes 1 & 2 (where dist == 0, fast_sqrt_bits(0) = 0x1fc00000 ~ 5e-20):
    // radius = 10.0 gives approx/rad < 1 (repulsion); radius = -1.0 clamped to 0.001? Wait: to get coincident_attraction,
    // use radius = 0.001 and make min_radius = 1e-25 on shape 2 so approx_dist / rad >= 1.0!
    if (shape == 2u) {
        m.put(0x46a178u, std::bit_cast<std::uint32_t>(1.0e-30f));
    }
    const float radius = (shape == 2u) ? 1.0e-30f : ((shape == 3u) ? 100.0f : ((shape == 4u) ? 0.25f : 5.0f));
    const float strength = (shape == 0u) ? 0.00001f : (0.5f + float(pick(100u)) * 0.02f);
    m.put(stack + 4u, std::bit_cast<std::uint32_t>(radius));
    m.put(stack + 8u, std::bit_cast<std::uint32_t>(strength));

    const float bx = rflt(), by = rflt(), bz = rflt();
    m.put(self + 0x1cu, std::bit_cast<std::uint32_t>(bx));
    m.put(self + 0x20u, std::bit_cast<std::uint32_t>(by));
    m.put(self + 0x24u, std::bit_cast<std::uint32_t>(bz));

    const bool coincident = (shape == 1u || shape == 2u);
    const float dx = coincident ? 0.0f : (rflt() + 2.0f);
    const float dy = coincident ? 0.0f : rflt();
    const float dz = coincident ? 0.0f : rflt();
    m.put(nbr + 0x1cu, std::bit_cast<std::uint32_t>(bx + dx));
    m.put(nbr + 0x20u, std::bit_cast<std::uint32_t>(by + dy));
    m.put(nbr + 0x24u, std::bit_cast<std::uint32_t>(bz + dz));

    m.put(accel + 0x0u, std::bit_cast<std::uint32_t>(rflt()));
    m.put(accel + 0x4u, std::bit_cast<std::uint32_t>(rflt()));
    m.put(accel + 0x8u, std::bit_cast<std::uint32_t>(rflt()));

    if (shape == 7u) m.drop(accel);

    random_abi(rng, c, stack);
    c.reciprocal_sqrt = rsqrt_service;
    c.abi.gp[0] = nbr;
    c.abi.gp[1] = self;
    c.abi.gp[2] = accel;
    return c;
}

bool native(WorldState &s) {
    return owner::bridge(s, [](auto &v) { original::native_frame_misc_reference_2c3480(v); });
}
void reference(WorldState &s) { original::run_2c3480(s); }
} // namespace

int main(int argc, char **argv) try {
    const unsigned cases = argc > 1 ? unsigned(std::stoul(argv[1])) : 4000;
    const std::string mode = argc > 2 ? argv[2] : "";
    set_mode(mode, "HALO2_VERIFY_PARTICLE_SWARM_APPLY_COHESION_SEPARATION");
    std::mt19937 rng(0x2c3480u + (census_mode ? 1u : 0u) + (mode == "verify" ? 2u : 0u));
    Totals t;
    for (unsigned n = 0; n < cases; ++n) {
        if (!compare(n, author(rng, n), native, reference, t)) return 1;
    }
    if (!census_mode) check_refusals(author(rng, 3u), native);
    report(cases, t, owner::coverage().load(), unsigned(owner::branch_count), mode);
    return 0;
} catch (const std::exception &e) {
    std::fprintf(stderr, "%s\n", e.what());
    return 1;
}
