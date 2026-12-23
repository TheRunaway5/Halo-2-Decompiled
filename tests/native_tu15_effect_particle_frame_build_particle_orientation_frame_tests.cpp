// Validate native TU1.5 effect particle frame build_particle_orientation_frame (2C4110).
#include "native_tu15_frame_misc_harness.hpp"
#include "rendering/effects/native_tu15_effect_particle_frame_build_particle_orientation_frame.hpp"
#include <cstdio>
#include <cstdlib>
#include <random>
#include <string>

using namespace frame_misc_harness;
namespace owner = halo2::native_effect_particle_frame_build_particle_orientation_frame_detail;
namespace logic = halo2::native_effect_particle_frame_build_particle_orientation_frame;

namespace {
void stub_child(WorldState &s, std::uint32_t target, std::uint32_t) {
    const auto h = entry_hash(s, target);
    log_call(h);
    if (policy == 3u) throw std::runtime_error("child fault");
    std::mt19937_64 r(h);
    s.gp[0] = std::uint32_t(r());
    s.gp[1] = std::uint32_t(r());
    s.gp[2] = std::uint32_t(r());
    s.flags.load(std::uint32_t(r()) & 0x8d5u);
    if (target == 0x122b60u) { s.pop(); return; }
    throw std::runtime_error("unexpected child target");
}
} // namespace

namespace original {
using namespace halo2::physics_world_runtime_detail;
static constexpr std::uint32_t selected(std::uint32_t v, halo2::SourcePhysicsContactImage) { return v; }
static void run_122b60(WorldState &s) { stub_child(s, 0x122b60u, 0x2c4134u); }
static void dispatch(WorldState &s, std::uint32_t t, std::uint32_t pc, bool) { stub_child(s, t, pc); }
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
    m.put(stack + 4u, std::uint32_t(rng()));
    random_abi(rng, c, stack);
    const std::uint32_t norm = 0x20020000u;
    const std::uint32_t out = 0x20021000u;
    const std::uint32_t pos = 0x20022000u;
    const std::uint32_t vel = 0x20023000u;
    for (std::uint32_t i = 0u; i < 12u; i += 4u) {
        m.put(norm + i, std::uint32_t(rng()));
        m.put(pos + i, std::uint32_t(rng()));
        m.put(vel + i, std::uint32_t(rng()));
    }
    for (std::uint32_t i = 0u; i < 0x28u; i += 4u) m.put(out + i, 0u);
    m.put(logic::kFallbackDirPtrAddr, 0x20024000u);
    c.abi.gp[0] = norm;
    c.abi.gp[1] = out;
    c.abi.gp[3] = pos;
    c.abi.gp[7] = vel;
    if (n % 41u == 40u) m.drop(vel);
    return c;
}
bool native(WorldState &s) {
    return owner::bridge(s, [](auto &v) { original::native_frame_misc_reference_2c4110(v); },
        [](auto &v, std::uint32_t target, std::uint32_t pc) { stub_child(v, target, pc); });
}
void reference(WorldState &s) { original::run_2c4110(s); }
} // namespace

int main(int argc, char **argv) try {
    const unsigned cases = argc > 1 ? unsigned(std::stoul(argv[1])) : 4000;
    const std::string mode = argc > 2 ? argv[2] : "";
    set_mode(mode, "HALO2_VERIFY_EFFECT_PARTICLE_FRAME_BUILD_PARTICLE_ORIENTATION_FRAME");
    std::mt19937 rng(0x2c4110u + (census_mode ? 1u : 0u) + (mode == "verify" ? 2u : 0u));
    Totals t;
    for (unsigned n = 0; n < cases; ++n) if (!compare(n, author(rng, n), native, reference, t)) return 1;
    if (!census_mode) check_refusals(author(rng, 0u), native);
    report(cases, t, owner::coverage().load(), unsigned(owner::branch_count), mode);
    return 0;
} catch (const std::exception &e) { std::fprintf(stderr, "%s\n", e.what()); return 1; }
