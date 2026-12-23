// Validate native TU1.5 AI object callbacks query_grenade_danger_radius (1B92D0).
#include "native_tu15_frame_misc_harness.hpp"
#include "campaign/ai/native_tu15_ai_object_callbacks_query_grenade_danger_radius.hpp"
#include <bit>
#include <cstdio>
#include <cstdlib>
#include <random>
#include <string>

using namespace frame_misc_harness;
namespace owner = halo2::native_ai_object_callbacks_query_grenade_danger_radius_detail;
namespace logic = halo2::native_ai_object_callbacks_query_grenade_danger_radius;

namespace original {
using namespace halo2::physics_world_runtime_detail;
static constexpr std::uint32_t selected(std::uint32_t v, halo2::SourcePhysicsContactImage) { return v; }
#include "body.inc"
#include "reference.inc"
} // namespace original

namespace {
void fill_words(Memory &m, std::uint32_t base, std::uint32_t count, std::mt19937 &rng) {
    for (std::uint32_t k = 0; k < count; ++k) m.put(base + k * 4u, std::uint32_t(rng()));
}
Case author(std::mt19937 &rng, unsigned n) {
    Case c;
    auto &m = c.memory;
    const std::uint32_t stack = 0x20010800u + (std::uint32_t(rng() % 16u) * 4u);
    fill_words(m, stack - 0x20u, 0x10u, rng);
    m.put(stack, 0x00123456u);
    random_abi(rng, c, stack);
    const std::uint32_t ohdr = 0x20020000u, odata = 0x20021000u, datum = 0x20022000u;
    const std::uint32_t ahdr = 0x20023000u, adata = 0x20024000u;
    const std::uint32_t out1 = 0x20026000u, out2 = 0x20026100u;
    fill_words(m, datum, 0x100u, rng);
    fill_words(m, adata, 0x300u, rng);
    fill_words(m, out1, 4u, rng);
    fill_words(m, out2, 4u, rng);
    const unsigned shape = n % 5u;
    c.abi.gp[0] = 0x00010002u;
    c.abi.gp[1] = 0x00010000u;
    c.abi.gp[2] = (shape == 0u) ? 0u : out1;
    c.abi.gp[6] = (shape == 1u) ? 0u : out2;
    m.put(logic::kDefaultRadiusConstAddr, 0x40800000u);
    m.put(logic::kReducedRadiusConstAddr, 0x40000000u);
    m.put(logic::kScaledRadiusFactorAddr, 0x3fc00000u);
    m.put(logic::kObjectHeaderArrayPtrAddr, ohdr);
    m.put(ohdr + 0x44u, odata);
    m.put(odata + 2u * 12u + 8u, datum);
    m.put(datum + 0x1fcu, (shape == 2u) ? 3u : 0xffffu, 2);
    m.put(logic::kActorArrayPtrAddr, ahdr);
    m.put(ahdr + 0x44u, adata);
    m.put(adata + 0x26cu, (shape == 3u) ? 5u : 0xffffffffu);
    if (n % 29u == 28u) m.drop(logic::kObjectHeaderArrayPtrAddr);
    if (n % 31u == 30u && shape >= 2u) m.denied_write = out1;
    return c;
}
bool native(WorldState &s) {
    return owner::bridge(s, [](auto &v) { original::native_frame_misc_reference_1b92d0(v); });
}
void reference(WorldState &s) { original::run_1b92d0(s); }
} // namespace

int main(int argc, char **argv) try {
    const unsigned cases = argc > 1 ? unsigned(std::stoul(argv[1])) : 4000;
    const std::string mode = argc > 2 ? argv[2] : "";
    set_mode(mode, "HALO2_VERIFY_AI_OBJECT_CALLBACKS_QUERY_GRENADE_DANGER_RADIUS");
    std::mt19937 rng(0x1b92d0u + (census_mode ? 1u : 0u) + (mode == "verify" ? 2u : 0u));
    Totals t;
    for (unsigned n = 0; n < cases; ++n) {
        if (!compare(n, author(rng, n), native, reference, t)) return 1;
    }
    if (!census_mode) check_refusals(author(rng, 0u), native);
    report(cases, t, owner::coverage().load(), unsigned(owner::branch_count), mode);
    return 0;
} catch (const std::exception &e) {
    std::fprintf(stderr, "%s\n", e.what());
    return 1;
}
