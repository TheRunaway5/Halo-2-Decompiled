// Validate native TU1.5 effect particle frame sample_unit_direction_table (148DE0).
#include "native_tu15_frame_misc_harness.hpp"
#include "rendering/effects/native_tu15_effect_particle_frame_sample_unit_direction_table.hpp"
#include <cstdio>
#include <cstdlib>
#include <random>
#include <string>

using namespace frame_misc_harness;
namespace owner = halo2::native_effect_particle_frame_sample_unit_direction_table_detail;
namespace logic = halo2::native_effect_particle_frame_sample_unit_direction_table;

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
    const std::uint32_t out = 0x20020000u;
    const std::uint32_t seed_ptr = 0x20021000u;
    const std::uint32_t seed = std::uint32_t(rng());
    m.put(seed_ptr, seed);
    m.put(out + 0u, 0u);
    m.put(out + 4u, 0u);
    m.put(out + 8u, 0u);
    const std::uint32_t next = seed * logic::kLcgMultiplier + logic::kLcgIncrement;
    const std::uint32_t hi = ((next >> 16u) * logic::kDirectionTableCount) >> 16u;
    const std::int32_t idx = static_cast<std::int16_t>(hi & 0xffffu);
    const std::uint32_t entry = logic::kDirectionTableAddr + static_cast<std::uint32_t>(idx * 3) * 4u;
    m.put(entry + 0u, std::uint32_t(rng()));
    m.put(entry + 4u, std::uint32_t(rng()));
    m.put(entry + 8u, std::uint32_t(rng()));
    c.abi.gp[0] = out;
    c.abi.gp[2] = seed_ptr;
    if (n % 37u == 36u) m.drop(out);
    return c;
}
bool native(WorldState &s) { return owner::bridge(s, [](auto &v) { original::native_frame_misc_reference_148de0(v); }); }
void reference(WorldState &s) { original::run_148de0(s); }
} // namespace

int main(int argc, char **argv) try {
    const unsigned cases = argc > 1 ? unsigned(std::stoul(argv[1])) : 4000;
    const std::string mode = argc > 2 ? argv[2] : "";
    set_mode(mode, "HALO2_VERIFY_EFFECT_PARTICLE_FRAME_SAMPLE_UNIT_DIRECTION_TABLE");
    std::mt19937 rng(0x148de0u + (census_mode ? 1u : 0u) + (mode == "verify" ? 2u : 0u));
    Totals t;
    for (unsigned n = 0; n < cases; ++n) if (!compare(n, author(rng, n), native, reference, t)) return 1;
    if (!census_mode) check_refusals(author(rng, 0u), native);
    report(cases, t, owner::coverage().load(), unsigned(owner::branch_count), mode);
    return 0;
} catch (const std::exception &e) { std::fprintf(stderr, "%s\n", e.what()); return 1; }
