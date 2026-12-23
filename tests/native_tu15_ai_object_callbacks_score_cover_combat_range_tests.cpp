// Validate native TU1.5 AI object callbacks score_cover_combat_range (269BF0).
#include "native_tu15_frame_misc_harness.hpp"
#include "campaign/ai/native_tu15_ai_object_callbacks_score_cover_combat_range.hpp"
#include <cstdio>
#include <cstdlib>
#include <random>
#include <string>

using namespace frame_misc_harness;
namespace owner = halo2::native_ai_object_callbacks_score_cover_combat_range_detail;
namespace logic = halo2::native_ai_object_callbacks_score_cover_combat_range;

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
    const std::uint32_t ctx = 0x20020000u, pos = 0x20021000u;
    fill_words(m, pos, 0x20u, rng);
    m.put(logic::kConst46a118, 0x3f800000u);
    m.put(logic::kConst46a114, 0x40000000u);
    m.put(logic::kConst46a110, 0x40400000u);
    const unsigned shape = n % 7u;
    m.put(stack + 8u, ctx);
    m.put(stack + 12u, (shape == 1u) ? 0u : pos);
    m.put(ctx + 0x618u, (shape == 0u) ? 0u : 1u, 1);
    m.put(ctx + 0x61cu, (shape == 4u) ? 0x3f800000u : 0x40c00000u);
    m.put(ctx + 0x680u, 0x3f800000u);
    m.put(ctx + 0x14u, (shape % 2u), 1);
    m.put(pos + 8u, (shape == 2u) ? 0u : ((shape == 3u) ? 1u : 2u), 2);
    m.put(pos + 0x30u, (shape == 5u) ? 0x42c80000u : 0x40000000u);
    m.put(pos + 0x4cu, 1u, 1);
    m.put(pos + 0x54u, 0x3f800000u);
    if (n % 29u == 28u) m.drop(stack + 8u);
    if (n % 31u == 30u && shape == 1u) m.denied_write = ctx + 0x680u;
    return c;
}
bool native(WorldState &s) {
    return owner::bridge(s, [](auto &v) { original::native_frame_misc_reference_269bf0(v); });
}
void reference(WorldState &s) { original::run_269bf0(s); }
} // namespace

int main(int argc, char **argv) try {
    const unsigned cases = argc > 1 ? unsigned(std::stoul(argv[1])) : 4000;
    const std::string mode = argc > 2 ? argv[2] : "";
    set_mode(mode, "HALO2_VERIFY_AI_OBJECT_CALLBACKS_SCORE_COVER_COMBAT_RANGE");
    std::mt19937 rng(0x269bf0u + (census_mode ? 1u : 0u) + (mode == "verify" ? 2u : 0u));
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
