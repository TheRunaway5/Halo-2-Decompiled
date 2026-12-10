// Validate native TU1.5 particle swarm velocity alignment steering (2C35E0).
#include "native_tu15_frame_misc_harness.hpp"
#include "rendering/effects/native_tu15_particle_swarm_apply_alignment.hpp"
#include <bit>

using namespace frame_misc_harness;
namespace owner = halo2::native_particle_swarm_apply_alignment_detail;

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
    const unsigned shape = n % 6u;
    const auto stack = 0x20010400u + pick(32u) * 4u;
    constexpr std::uint32_t self = 0x20020000u;
    constexpr std::uint32_t nbr = 0x20020100u;
    constexpr std::uint32_t accel = 0x20020200u;

    for (std::uint32_t at = stack - 0x40u; at < stack + 0x20u; at += 4u) m.put(at, std::uint32_t(rng()));
    m.put(stack, 0x2c3740u);
    m.put(stack + 4u, nbr);
    m.put(stack + 8u, std::bit_cast<std::uint32_t>(0.25f + float(pick(50u)) * 0.05f));

    m.put(0x46a0e8u, std::bit_cast<std::uint32_t>(0.0f));

    const bool self_zero = (shape == 0u || shape == 2u);
    const bool nbr_zero = (shape == 0u || shape == 1u);
    m.put(self + 0x28u, std::bit_cast<std::uint32_t>(self_zero ? 0.0f : (rflt() + 1.5f)));
    m.put(self + 0x2cu, std::bit_cast<std::uint32_t>(self_zero ? 0.0f : rflt()));
    m.put(self + 0x30u, std::bit_cast<std::uint32_t>(self_zero ? 0.0f : rflt()));

    m.put(nbr + 0x28u, std::bit_cast<std::uint32_t>(nbr_zero ? 0.0f : (rflt() - 1.5f)));
    m.put(nbr + 0x2cu, std::bit_cast<std::uint32_t>(nbr_zero ? 0.0f : rflt()));
    m.put(nbr + 0x30u, std::bit_cast<std::uint32_t>(nbr_zero ? 0.0f : rflt()));

    m.put(accel + 0x0u, std::bit_cast<std::uint32_t>(rflt()));
    m.put(accel + 0x4u, std::bit_cast<std::uint32_t>(rflt()));
    m.put(accel + 0x8u, std::bit_cast<std::uint32_t>(rflt()));

    if (shape == 5u) m.drop(accel);

    random_abi(rng, c, stack);
    c.reciprocal_sqrt = rsqrt_service;
    c.abi.gp[0] = self;
    c.abi.gp[1] = accel;
    return c;
}

bool native(WorldState &s) {
    return owner::bridge(s, [](auto &v) { original::native_frame_misc_reference_2c35e0(v); });
}
void reference(WorldState &s) { original::run_2c35e0(s); }
} // namespace

int main(int argc, char **argv) try {
    const unsigned cases = argc > 1 ? unsigned(std::stoul(argv[1])) : 4000;
    const std::string mode = argc > 2 ? argv[2] : "";
    set_mode(mode, "HALO2_VERIFY_PARTICLE_SWARM_APPLY_ALIGNMENT");
    std::mt19937 rng(0x2c35e0u + (census_mode ? 1u : 0u) + (mode == "verify" ? 2u : 0u));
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
