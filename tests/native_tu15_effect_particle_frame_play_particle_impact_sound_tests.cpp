// Validate native TU1.5 effect particle frame play_particle_impact_sound (250310).
#include "native_tu15_frame_misc_harness.hpp"
#include "rendering/effects/native_tu15_effect_particle_frame_play_particle_impact_sound.hpp"
#include <cstdio>
#include <cstdlib>
#include <random>
#include <string>

using namespace frame_misc_harness;
namespace owner = halo2::native_effect_particle_frame_play_particle_impact_sound_detail;
namespace logic = halo2::native_effect_particle_frame_play_particle_impact_sound;

namespace {
void stub_child(WorldState &s, std::uint32_t target, std::uint32_t) {
    const auto h = entry_hash(s, target);
    log_call(h);
    if (policy == 3u && target == 0x11e600u) throw std::runtime_error("child fault");
    std::mt19937_64 r(h);
    s.gp[0] = std::uint32_t(r());
    s.gp[1] = std::uint32_t(r());
    s.gp[2] = std::uint32_t(r());
    s.flags.load(std::uint32_t(r()) & 0x8d5u);
    if (target == 0x18bbc0u || target == 0x11e600u || target == 0x2501c0u) { s.pop(); return; }
    if (target == 0x18c3e0u) { s.pop(); s.gp[4] += 4u; return; }
    throw std::runtime_error("unexpected child target");
}
} // namespace

namespace original {
using namespace halo2::physics_world_runtime_detail;
static constexpr std::uint32_t selected(std::uint32_t v, halo2::SourcePhysicsContactImage) { return v; }
static void run_18bbc0(WorldState &s) { stub_child(s, 0x18bbc0u, 0x250330u); }
static void run_2501c0(WorldState &s) { stub_child(s, 0x2501c0u, 0x250362u); }
static void dispatch(WorldState &s, std::uint32_t t, std::uint32_t pc, bool) { stub_child(s, t, pc); }
#include "body.inc"
#include "reference.inc"
} // namespace original

namespace {
Case author(std::mt19937 &rng, unsigned n) {
    Case c;
    auto &m = c.memory;
    const std::uint32_t stack = 0x20010800u + (std::uint32_t(rng() % 16u) * 4u);
    for (std::uint32_t off = 0u; off < 0x80u; off += 4u) m.put(stack - 0x60u + off, std::uint32_t(rng()));
    m.put(stack, 0x00123456u);
    m.put(stack + 4u, std::uint32_t(rng()));
    random_abi(rng, c, stack);
    const std::uint32_t part = 0x20020000u;
    const std::uint32_t vel = 0x20021000u;
    m.put(part + 0x1cu, std::uint32_t(rng()));
    m.put(part + 0x20u, std::uint32_t(rng()));
    m.put(part + 0x24u, std::uint32_t(rng()));
    m.put(logic::kDefaultForwardPtrAddr, 0x20022000u);
    m.put(logic::kDefaultVelocityPtrAddr, vel);
    m.put(vel + 0u, std::uint32_t(rng()));
    m.put(vel + 4u, std::uint32_t(rng()));
    m.put(vel + 8u, std::uint32_t(rng()));
    c.abi.gp[7] = part;
    if (n % 41u == 40u) m.drop(vel);
    return c;
}
bool native(WorldState &s) {
    return owner::bridge(s, [](auto &v) { original::native_frame_misc_reference_250310(v); },
        [](auto &v, std::uint32_t target, std::uint32_t pc) { stub_child(v, target, pc); });
}
void reference(WorldState &s) { original::run_250310(s); }
} // namespace

int main(int argc, char **argv) try {
    const unsigned cases = argc > 1 ? unsigned(std::stoul(argv[1])) : 4000;
    const std::string mode = argc > 2 ? argv[2] : "";
    set_mode(mode, "HALO2_VERIFY_EFFECT_PARTICLE_FRAME_PLAY_PARTICLE_IMPACT_SOUND");
    std::mt19937 rng(0x250310u + (census_mode ? 1u : 0u) + (mode == "verify" ? 2u : 0u));
    Totals t;
    for (unsigned n = 0; n < cases; ++n) if (!compare(n, author(rng, n), native, reference, t)) return 1;
    if (!census_mode) check_refusals(author(rng, 0u), native);
    report(cases, t, owner::coverage().load(), unsigned(owner::branch_count), mode);
    return 0;
} catch (const std::exception &e) { std::fprintf(stderr, "%s\n", e.what()); return 1; }
