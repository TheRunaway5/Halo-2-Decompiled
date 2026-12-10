// Validate native TU1.5 particle swarm collision avoidance raycast steering (2C3730).
#include "native_tu15_frame_misc_harness.hpp"
#include "rendering/effects/native_tu15_particle_swarm_apply_collision_avoidance.hpp"
#include <bit>

using namespace frame_misc_harness;
namespace owner = halo2::native_particle_swarm_apply_collision_avoidance_detail;

namespace {
std::uint32_t rsqrt_service(std::uint32_t bits) {
    return std::bit_cast<std::uint32_t>(_mm_cvtss_f32(_mm_rsqrt_ss(_mm_set_ss(std::bit_cast<float>(bits)))));
}

void dispatch_stub(WorldState &s, std::uint32_t target, std::uint32_t site, bool tail) {
    if (tail) throw std::runtime_error("unexpected tail");
    if (target == 0x16c620u && site == 0x2c37fbu) {
        const auto hash = entry_hash(s, target);
        log_call(hash);
        if (policy == 2u) throw std::runtime_error("raycast fault");
        const std::uint32_t hit_result = r(s.memory, s.gp[4] + 24u, 4);
        const std::uint32_t ret_al = (policy == 3u) ? 1u : 0u;
        if (ret_al != 0u) {
            w(s.memory, s.observe, target, hit_result + 0x28u, 4, std::bit_cast<std::uint32_t>(0.5f));
            w(s.memory, s.observe, target, hit_result + 0x2cu, 4, std::bit_cast<std::uint32_t>(-0.25f));
            w(s.memory, s.observe, target, hit_result + 0x30u, 4, std::bit_cast<std::uint32_t>(0.75f));
        }
        std::mt19937_64 random(hash);
        s.gp[0] = (std::uint32_t(random()) & ~0xffu) | ret_al;
        s.gp[1] = std::uint32_t(random());
        s.gp[2] = std::uint32_t(random());
        s.flags.load(std::uint32_t(random()) & 0x8d5u);
        s.gp[4] += 28u; // stdcall ret 24 + return addr
        return;
    }
    throw std::runtime_error("unexpected dispatch");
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
static void dispatch(WorldState &s, std::uint32_t t, std::uint32_t p, bool tail) { dispatch_stub(s, t, p, tail); }
#include "body.inc"
#include "reference.inc"
} // namespace original

namespace {
Case author(std::mt19937 &rng, unsigned n) {
    Case c;
    auto &m = c.memory;
    const auto pick = [&](std::uint32_t k) { return std::uint32_t(rng() % k); };
    const auto rflt = [&]() { return (float(int(rng() % 2001) - 1000)) * 0.01f; };
    const unsigned shape = n % 7u;
    const auto stack = 0x20010600u + pick(32u) * 4u;
    constexpr std::uint32_t particle = 0x20020000u;
    constexpr std::uint32_t accel = 0x20020100u;

    for (std::uint32_t at = stack - 0xc0u; at < stack + 0x20u; at += 4u) m.put(at, std::uint32_t(rng()));
    m.put(stack, 0x2c3840u);
    m.put(stack + 4u, std::bit_cast<std::uint32_t>(2.0f + float(pick(40u)) * 0.1f));

    m.put(0x46a0e8u, std::bit_cast<std::uint32_t>(0.0f));

    const bool zero_v = (shape == 0u || shape == 1u);
    m.put(particle + 0x1cu, std::bit_cast<std::uint32_t>(rflt()));
    m.put(particle + 0x20u, std::bit_cast<std::uint32_t>(rflt()));
    m.put(particle + 0x24u, std::bit_cast<std::uint32_t>(rflt()));
    m.put(particle + 0x28u, std::bit_cast<std::uint32_t>(zero_v ? 0.0f : (rflt() + 1.0f)));
    m.put(particle + 0x2cu, std::bit_cast<std::uint32_t>(zero_v ? 0.0f : rflt()));
    m.put(particle + 0x30u, std::bit_cast<std::uint32_t>(zero_v ? 0.0f : rflt()));

    m.put(accel + 0x0u, std::bit_cast<std::uint32_t>(rflt()));
    m.put(accel + 0x4u, std::bit_cast<std::uint32_t>(rflt()));
    m.put(accel + 0x8u, std::bit_cast<std::uint32_t>(rflt()));

    if (shape == 6u) m.drop(accel);

    random_abi(rng, c, stack);
    c.reciprocal_sqrt = rsqrt_service;
    c.abi.gp[1] = particle;
    c.abi.gp[6] = accel;
    if (shape == 1u || shape == 3u || shape == 4u) c.policy = 3u; // raycast hit
    else if (shape == 5u) c.policy = 2u;                          // raycast fault
    else c.policy = 0u;
    return c;
}

bool native(WorldState &s) {
    auto route = [](auto &v, std::uint32_t t, std::uint32_t p) { dispatch_stub(v, t, p, false); };
    return owner::bridge(s, [](auto &v) { original::native_frame_misc_reference_2c3730(v); }, route);
}
void reference(WorldState &s) { original::run_2c3730(s); }
} // namespace

int main(int argc, char **argv) try {
    const unsigned cases = argc > 1 ? unsigned(std::stoul(argv[1])) : 4000;
    const std::string mode = argc > 2 ? argv[2] : "";
    set_mode(mode, "HALO2_VERIFY_PARTICLE_SWARM_APPLY_COLLISION_AVOIDANCE");
    std::mt19937 rng(0x2c3730u + (census_mode ? 1u : 0u) + (mode == "verify" ? 2u : 0u));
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
