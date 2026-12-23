// Validate native TU1.5 effect particle frame reset_render_counters (22C480).
#include "native_tu15_frame_misc_harness.hpp"
#include "rendering/effects/native_tu15_effect_particle_frame_reset_render_counters.hpp"
#include <cstdio>
#include <cstdlib>
#include <random>
#include <string>

using namespace frame_misc_harness;
namespace owner = halo2::native_effect_particle_frame_reset_render_counters_detail;
namespace logic = halo2::native_effect_particle_frame_reset_render_counters;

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
    m.put(stack, 0x00123456u);
    random_abi(rng, c, stack);
    const std::uint32_t buf = 0x20020000u;
    for (std::uint32_t k = 0; k < 10u; ++k) m.put(buf + k * 4u, std::uint32_t(rng()));
    m.put(logic::kRenderCountersPtrAddr, buf);
    if (n % 29u == 28u) m.drop(logic::kRenderCountersPtrAddr);
    else if (n % 31u == 30u) m.denied_write = buf + 0x10u;
    return c;
}
bool native(WorldState &s) {
    return owner::bridge(s, [](auto &v) { original::native_frame_misc_reference_22c480(v); });
}
void reference(WorldState &s) { original::run_22c480(s); }
} // namespace

int main(int argc, char **argv) try {
    const unsigned cases = argc > 1 ? unsigned(std::stoul(argv[1])) : 4000;
    const std::string mode = argc > 2 ? argv[2] : "";
    set_mode(mode, "HALO2_VERIFY_EFFECT_PARTICLE_FRAME_RESET_RENDER_COUNTERS");
    std::mt19937 rng(0x22c480u + (census_mode ? 1u : 0u) + (mode == "verify" ? 2u : 0u));
    Totals t;
    for (unsigned n = 0; n < cases; ++n) if (!compare(n, author(rng, n), native, reference, t)) return 1;
    if (!census_mode) check_refusals(author(rng, 0u), native);
    report(cases, t, owner::coverage().load(), unsigned(owner::branch_count), mode);
    return 0;
} catch (const std::exception &e) { std::fprintf(stderr, "%s\n", e.what()); return 1; }
