// Validate native TU1.5 effect particle frame emit_particle_collision_decal (250380).
#include "native_tu15_frame_misc_harness.hpp"
#include "rendering/effects/native_tu15_effect_particle_frame_emit_particle_collision_decal.hpp"
#include <cstdio>
#include <cstdlib>
#include <random>
#include <string>

using namespace frame_misc_harness;
namespace owner = halo2::native_effect_particle_frame_emit_particle_collision_decal_detail;

namespace {
constexpr std::uint32_t kIfacePtr = 0x20025000u;
void stub_child(WorldState &s, std::uint32_t target, std::uint32_t) {
    const auto h = entry_hash(s, target);
    log_call(h);
    if (policy == 3u && target == 0x2501c0u) throw std::runtime_error("child fault");
    std::mt19937_64 r(h);
    s.gp[0] = std::uint32_t(r());
    s.gp[1] = std::uint32_t(r());
    s.gp[2] = std::uint32_t(r());
    s.flags.load(std::uint32_t(r()) & 0x8d5u);
    if (target == 0x11e600u) { s.pop(); return; }
    if (target == 0x13a6b0u) { s.pop(); s.gp[0] = kIfacePtr; return; }
    if (target == 0x22ad20u) {
        s.pop();
        s.gp[0] = (s.gp[0] & 0xffffff00u) | ((policy == 1u) ? 0u : 1u);
        return;
    }
    if (target == 0x2501c0u) { s.pop(); s.xmm[0] = _mm_set_ss(0.5f); return; }
    if (target == 0x18af70u) { s.pop(); s.gp[4] += 32u; return; }
    throw std::runtime_error("unexpected child target");
}
} // namespace

namespace original {
using namespace halo2::physics_world_runtime_detail;
static constexpr std::uint32_t selected(std::uint32_t v, halo2::SourcePhysicsContactImage) { return v; }
static void run_13a6b0(WorldState &s) { stub_child(s, 0x13a6b0u, 0x250399u); }
static void run_2501c0(WorldState &s) { stub_child(s, 0x2501c0u, 0x2503b9u); }
static void dispatch(WorldState &s, std::uint32_t t, std::uint32_t pc, bool) { stub_child(s, t, pc); }
#include "body.inc"
#include "reference.inc"
} // namespace original

namespace {
Case author(std::mt19937 &rng, unsigned n) {
    Case c;
    auto &m = c.memory;
    const std::uint32_t stack = 0x20010800u + (std::uint32_t(rng() % 16u) * 4u);
    for (std::uint32_t off = 0u; off < 0x80u; off += 4u) m.put(stack - 0x50u + off, std::uint32_t(rng()));
    m.put(stack, 0x00123456u);
    m.put(stack + 4u, std::uint32_t(rng()));
    m.put(stack + 8u, std::uint32_t(rng()));
    random_abi(rng, c, stack);
    const std::uint32_t vtbl = 0x20026000u;
    const std::uint32_t hit = 0x20027000u;
    m.put(kIfacePtr, vtbl);
    m.put(vtbl + 0x30u, 0x22ad20u);
    m.put(hit + 0x24u, std::uint32_t(rng()));
    c.abi.gp[3] = 0x20020000u;
    c.abi.gp[7] = (n % 3u == 0u) ? 0u : hit;
    if (n % 41u == 40u) m.drop(vtbl);
    return c;
}
bool native(WorldState &s) {
    return owner::bridge(s, [](auto &v) { original::native_frame_misc_reference_250380(v); },
        [](auto &v, std::uint32_t target, std::uint32_t pc) { stub_child(v, target, pc); });
}
void reference(WorldState &s) { original::run_250380(s); }
} // namespace

int main(int argc, char **argv) try {
    const unsigned cases = argc > 1 ? unsigned(std::stoul(argv[1])) : 4000;
    const std::string mode = argc > 2 ? argv[2] : "";
    set_mode(mode, "HALO2_VERIFY_EFFECT_PARTICLE_FRAME_EMIT_PARTICLE_COLLISION_DECAL");
    std::mt19937 rng(0x250380u + (census_mode ? 1u : 0u) + (mode == "verify" ? 2u : 0u));
    Totals t;
    for (unsigned n = 0; n < cases; ++n) if (!compare(n, author(rng, n), native, reference, t)) return 1;
    if (!census_mode) check_refusals(author(rng, 0u), native);
    report(cases, t, owner::coverage().load(), unsigned(owner::branch_count), mode);
    return 0;
} catch (const std::exception &e) { std::fprintf(stderr, "%s\n", e.what()); return 1; }
