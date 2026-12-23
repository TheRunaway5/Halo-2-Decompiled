// Validate native TU1.5 effect particle frame test_emitter_flag_bit14 (22AD20).
#include "native_tu15_frame_misc_harness.hpp"
#include "rendering/effects/native_tu15_effect_particle_frame_test_emitter_flag_bit14.hpp"
#include <cstdio>
#include <cstdlib>
#include <random>
#include <string>

using namespace frame_misc_harness;
namespace owner = halo2::native_effect_particle_frame_test_emitter_flag_bit14_detail;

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
    const std::uint32_t holder = 0x20020000u;
    const std::uint32_t def = 0x20021000u;
    m.put(holder + 8u, def);
    std::uint32_t fl = std::uint32_t(rng());
    if (n % 2u == 0u) fl |= (1u << 14u); else fl &= ~(1u << 14u);
    m.put(def, fl);
    c.abi.gp[1] = holder;
    if (n % 29u == 28u) m.drop(holder + 8u);
    else if (n % 31u == 30u) m.drop(def);
    return c;
}
bool native(WorldState &s) {
    return owner::bridge(s, [](auto &v) { original::native_frame_misc_reference_22ad20(v); });
}
void reference(WorldState &s) { original::run_22ad20(s); }
} // namespace

int main(int argc, char **argv) try {
    const unsigned cases = argc > 1 ? unsigned(std::stoul(argv[1])) : 4000;
    const std::string mode = argc > 2 ? argv[2] : "";
    set_mode(mode, "HALO2_VERIFY_EFFECT_PARTICLE_FRAME_TEST_EMITTER_FLAG_BIT14");
    std::mt19937 rng(0x22ad20u + (census_mode ? 1u : 0u) + (mode == "verify" ? 2u : 0u));
    Totals t;
    for (unsigned n = 0; n < cases; ++n) if (!compare(n, author(rng, n), native, reference, t)) return 1;
    if (!census_mode) check_refusals(author(rng, 0u), native);
    report(cases, t, owner::coverage().load(), unsigned(owner::branch_count), mode);
    return 0;
} catch (const std::exception &e) { std::fprintf(stderr, "%s\n", e.what()); return 1; }
