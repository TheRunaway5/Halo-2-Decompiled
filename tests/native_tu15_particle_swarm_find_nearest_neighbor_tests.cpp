// Validate native TU1.5 particle swarm nearest-neighbor lookup (2C33A0).
#include "native_tu15_frame_misc_harness.hpp"
#include "rendering/effects/native_tu15_particle_swarm_find_nearest_neighbor.hpp"
#include <bit>

using namespace frame_misc_harness;
namespace owner = halo2::native_particle_swarm_find_nearest_neighbor_detail;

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
    const auto rflt = [&]() { return (float(int(rng() % 2001) - 1000)) * 0.05f; };
    const unsigned shape = n % 7u;
    const auto stack = 0x20010400u + pick(32u) * 4u;
    constexpr std::uint32_t ptbl = 0x20020000u;
    constexpr std::uint32_t pdata = 0x20021000u;

    for (std::uint32_t at = stack - 0x40u; at < stack + 0x10u; at += 4u) m.put(at, std::uint32_t(rng()));
    m.put(stack, 0x2c3480u);

    m.put(0x52d714u, ptbl);
    m.put(ptbl + 0x44u, pdata);

    // 4 particles at indices 0..3 (stride 0x40)
    for (std::uint32_t i = 0u; i < 4u; ++i) {
        const std::uint32_t p = pdata + i * 0x40u;
        const std::uint32_t next = (shape == 2u) ? 0xffffffffu
            : ((i < 3u) ? ((0x8100u << 16u) | (i + 1u)) : 0xffffffffu);
        m.put(p + 0x4u, next);
        m.put(p + 0x1cu, std::bit_cast<std::uint32_t>(rflt()));
        m.put(p + 0x20u, std::bit_cast<std::uint32_t>(rflt()));
        m.put(p + 0x24u, std::bit_cast<std::uint32_t>(rflt()));
        const bool zero_v = (shape == 0u);
        m.put(p + 0x28u, std::bit_cast<std::uint32_t>(zero_v ? 0.0f : rflt()));
        m.put(p + 0x2cu, std::bit_cast<std::uint32_t>(zero_v ? 0.0f : rflt()));
        m.put(p + 0x30u, std::bit_cast<std::uint32_t>(zero_v ? 0.0f : (rflt() + 0.5f)));
    }

    if (shape == 6u) m.drop(ptbl);

    random_abi(rng, c, stack);
    c.reciprocal_sqrt = rsqrt_service;
    c.abi.gp[2] = pdata; // self = particle 0
    c.abi.gp[1] = (shape == 0u || shape == 1u) ? 0xffffffffu : ((0x8100u << 16u) | 0u);
    return c;
}

bool native(WorldState &s) {
    return owner::bridge(s, [](auto &v) { original::native_frame_misc_reference_2c33a0(v); });
}
void reference(WorldState &s) { original::run_2c33a0(s); }
} // namespace

int main(int argc, char **argv) try {
    const unsigned cases = argc > 1 ? unsigned(std::stoul(argv[1])) : 4000;
    const std::string mode = argc > 2 ? argv[2] : "";
    set_mode(mode, "HALO2_VERIFY_PARTICLE_SWARM_FIND_NEAREST_NEIGHBOR");
    std::mt19937 rng(0x2c33a0u + (census_mode ? 1u : 0u) + (mode == "verify" ? 2u : 0u));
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
