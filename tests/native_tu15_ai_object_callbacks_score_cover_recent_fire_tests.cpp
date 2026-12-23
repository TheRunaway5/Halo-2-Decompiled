// Validate native TU1.5 AI object callbacks score_cover_recent_fire (269940).
#include "native_tu15_frame_misc_harness.hpp"
#include "campaign/ai/native_tu15_ai_object_callbacks_score_cover_recent_fire.hpp"
#include <bit>
#include <cstdio>
#include <cstdlib>
#include <random>
#include <string>

using namespace frame_misc_harness;
namespace owner = halo2::native_ai_object_callbacks_score_cover_recent_fire_detail;
namespace logic = halo2::native_ai_object_callbacks_score_cover_recent_fire;

namespace original {
using namespace halo2::physics_world_runtime_detail;
static constexpr std::uint32_t selected(std::uint32_t v, halo2::SourcePhysicsContactImage) { return v; }

static std::uint32_t native_single_spill(long double x, std::uint16_t &status) {
    return halo2::native_tu15_x87::single_spill(x, status);
}
static std::uint32_t integer_spill(long double x, std::uint16_t &status) {
    return halo2::native_tu15_x87::integer_spill(x, status);
}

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
    fill_words(m, stack - 0x40u, 0x20u, rng);
    m.put(stack, 0x00123456u);
    random_abi(rng, c, stack);
    c.abi.x87_depth = std::uint32_t(rng() % 3u);
    const std::uint32_t ctx = 0x20020000u, pos = 0x20021000u, tg = 0x20022000u;
    fill_words(m, ctx, 0x10u, rng);
    fill_words(m, pos, 0x20u, rng);
    fill_words(m, tg, 8u, rng);
    const unsigned shape = n % 7u;
    m.put(stack + 8u, ctx);
    m.put(stack + 12u, (shape == 0u) ? 0u : pos);
    m.put(ctx + 0x10u, (shape == 3u || shape == 4u) ? 1u : 0u, 1);
    m.put(ctx + 0x11u, (shape == 1u) ? 1u : 0u, 1);
    m.put(ctx + 0x14u, (shape == 2u) ? 0u : 1u, 1);
    m.put(pos + 8u, (shape == 2u || shape == 5u) ? 0u : 1u, 2);
    m.put(pos + 0x18u, (shape == 2u || shape == 5u) ? 0x3f800000u : 0x41200000u);
    m.put(pos + 0x4cu, 1u, 1);
    m.put(pos + 0x54u, 0x3f800000u);
    m.put(logic::kGameTimeGlobalsPtrAddr, tg);
    m.put(tg + 2u, 30u, 2);
    m.put(tg + 4u, 0x3d088889u);
    m.put(tg + 8u, 100u);
    m.put(logic::kFireThresholdAddr, 0x40800000u);
    m.put(logic::kFireBonusAddr, 0x3f800000u);
    m.put(logic::kMaxDurationSecAddr, 0x40400000u);
    m.put(logic::kTierStepWeightAddr, 0x3f000000u);
    if (n % 29u == 28u) m.drop(stack + 12u);
    if (n % 31u == 30u && shape == 5u) m.denied_write = pos + 0x54u;
    return c;
}
bool native(WorldState &s) {
    return owner::bridge(s, [](auto &v) { original::native_frame_misc_reference_269940(v); });
}
void reference(WorldState &s) { original::run_269940(s); }
} // namespace

int main(int argc, char **argv) try {
    const unsigned cases = argc > 1 ? unsigned(std::stoul(argv[1])) : 4000;
    const std::string mode = argc > 2 ? argv[2] : "";
    set_mode(mode, "HALO2_VERIFY_AI_OBJECT_CALLBACKS_SCORE_COVER_RECENT_FIRE");
    std::mt19937 rng(0x269940u + (census_mode ? 1u : 0u) + (mode == "verify" ? 2u : 0u));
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
