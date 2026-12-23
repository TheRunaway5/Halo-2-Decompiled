// Validate native TU1.5 AI object callbacks score_positions_by_openness (268A70).
#include "native_tu15_frame_misc_harness.hpp"
#include "campaign/ai/native_tu15_ai_object_callbacks_score_positions_by_openness.hpp"
#include <bit>
#include <cstdio>
#include <cstdlib>
#include <random>
#include <string>

using namespace frame_misc_harness;
namespace owner = halo2::native_ai_object_callbacks_score_positions_by_openness_detail;
namespace logic = halo2::native_ai_object_callbacks_score_positions_by_openness;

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
std::uint32_t rand_f32(std::mt19937 &rng) {
    return std::bit_cast<std::uint32_t>(float(int(rng() % 201) - 50) * 0.05f);
}
Case author(std::mt19937 &rng, unsigned n) {
    Case c;
    auto &m = c.memory;
    const std::uint32_t stack = 0x20010800u + (std::uint32_t(rng() % 16u) * 4u);
    fill_words(m, stack - 0x20u, 0x10u, rng);
    m.put(stack, 0x00123456u);
    random_abi(rng, c, stack);
    const std::uint32_t arr = 0x20021000u;
    const unsigned shape = n % 4u;
    m.put(stack + 12u, (shape == 0u) ? 0u : 3u, 2);
    m.put(stack + 16u, arr);
    m.put(logic::kOpenScaleAddr, 0x3e800000u);
    m.put(logic::kOneFloatAddr, 0x3f800000u);
    m.put(logic::kWeightConstAddr, 0x40000000u);
    for (std::uint32_t i = 0; i < 3u; ++i) {
        const std::uint32_t p = arr + i * logic::kFiringPosStride;
        for (std::uint32_t k = 0; k < 0x1eu; ++k) m.put(p + k * 4u, rand_f32(rng));
        m.put(p + 0x4cu, (i == 0u && shape == 1u) ? 0u : 1u, 1);
    }
    if (n % 29u == 28u) m.drop(stack + 12u);
    if (n % 31u == 30u && shape >= 2u) m.denied_write = arr + 0x54u;
    return c;
}
bool native(WorldState &s) {
    return owner::bridge(s, [](auto &v) { original::native_frame_misc_reference_268a70(v); });
}
void reference(WorldState &s) { original::run_268a70(s); }
} // namespace

int main(int argc, char **argv) try {
    const unsigned cases = argc > 1 ? unsigned(std::stoul(argv[1])) : 4000;
    const std::string mode = argc > 2 ? argv[2] : "";
    set_mode(mode, "HALO2_VERIFY_AI_OBJECT_CALLBACKS_SCORE_POSITIONS_BY_OPENNESS");
    std::mt19937 rng(0x268a70u + (census_mode ? 1u : 0u) + (mode == "verify" ? 2u : 0u));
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
