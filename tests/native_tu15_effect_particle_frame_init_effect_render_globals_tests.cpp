// Validate native TU1.5 effect particle frame init_effect_render_globals (380E70).
#include "native_tu15_frame_misc_harness.hpp"
#include "rendering/effects/native_tu15_effect_particle_frame_init_effect_render_globals.hpp"
#include <cstdio>
#include <cstdlib>
#include <random>
#include <string>

using namespace frame_misc_harness;
namespace owner = halo2::native_effect_particle_frame_init_effect_render_globals_detail;
namespace logic = halo2::native_effect_particle_frame_init_effect_render_globals;

namespace original {
using namespace halo2::physics_world_runtime_detail;
static constexpr std::uint32_t selected(std::uint32_t v, halo2::SourcePhysicsContactImage) { return v; }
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
    m.put(logic::kDefaultSeedWordAddr, std::uint32_t(rng()));
    for (std::uint32_t off = 0u; off < sizeof(logic::EffectRenderGlobals); off += 4u) {
        m.put(logic::kEffectRenderGlobalsAddr + off, std::uint32_t(rng()));
    }
    if (n % 41u == 40u) m.drop(logic::kDefaultSeedWordAddr);
    return c;
}
bool native(WorldState &s) { return owner::bridge(s, [](auto &v) { original::native_frame_misc_reference_380e70(v); }); }
void reference(WorldState &s) { original::run_380e70(s); }
} // namespace

int main(int argc, char **argv) try {
    const unsigned cases = argc > 1 ? unsigned(std::stoul(argv[1])) : 4000;
    const std::string mode = argc > 2 ? argv[2] : "";
    set_mode(mode, "HALO2_VERIFY_EFFECT_PARTICLE_FRAME_INIT_EFFECT_RENDER_GLOBALS");
    std::mt19937 rng(0x380e70u + (census_mode ? 1u : 0u) + (mode == "verify" ? 2u : 0u));
    Totals t;
    for (unsigned n = 0; n < cases; ++n) if (!compare(n, author(rng, n), native, reference, t)) return 1;
    if (!census_mode) check_refusals(author(rng, 0u), native);
    report(cases, t, owner::coverage().load(), unsigned(owner::branch_count), mode);
    return 0;
} catch (const std::exception &e) { std::fprintf(stderr, "%s\n", e.what()); return 1; }
