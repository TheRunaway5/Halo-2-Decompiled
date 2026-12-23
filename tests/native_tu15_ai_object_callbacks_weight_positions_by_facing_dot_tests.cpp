// Validate native TU1.5 AI object callbacks weight_positions_by_facing_dot (268810).
#include "native_tu15_frame_misc_harness.hpp"
#include "campaign/ai/native_tu15_ai_object_callbacks_weight_positions_by_facing_dot.hpp"
#include <bit>
#include <cstdio>
#include <cstdlib>
#include <random>
#include <string>

using namespace frame_misc_harness;
namespace owner = halo2::native_ai_object_callbacks_weight_positions_by_facing_dot_detail;
namespace logic = halo2::native_ai_object_callbacks_weight_positions_by_facing_dot;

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
std::uint32_t rand_f32(std::mt19937 &rng) {
    return std::bit_cast<std::uint32_t>(float(int(rng() % 201) - 100) * 0.05f);
}
Case author(std::mt19937 &rng, unsigned n) {
    Case c;
    auto &m = c.memory;
    const std::uint32_t stack = 0x20010800u + (std::uint32_t(rng() % 16u) * 4u);
    fill_words(m, stack - 0x20u, 0x10u, rng);
    m.put(stack, 0x00123456u);
    random_abi(rng, c, stack);
    c.abi.x87_depth = std::uint32_t(rng() % 3u);
    const std::uint32_t ctx = 0x20020000u, arr = 0x20021000u;
    const unsigned shape = n % 6u;
    m.put(stack + 8u, ctx);
    m.put(stack + 12u, (shape == 3u) ? 0u : 3u, 2);
    m.put(stack + 16u, arr);
    m.put(ctx + 0x618u, (shape == 0u) ? 0u : 1u, 1);
    m.put(ctx + 0x54u, (shape == 1u) ? 0u : 1u, 1);
    m.put(ctx + 0x668u, (shape == 2u) ? 0u : 1u, 1);
    m.put(ctx + 0x66cu, rand_f32(rng)); m.put(ctx + 0x670u, rand_f32(rng)); m.put(ctx + 0x674u, rand_f32(rng));
    for (std::uint32_t i = 0; i < 3u; ++i) {
        const std::uint32_t p = arr + i * logic::kFiringPosStride;
        for (std::uint32_t k = 0; k < 0x1eu; ++k) m.put(p + k * 4u, rand_f32(rng));
        m.put(p + 0x4cu, (i == 0u && shape == 4u) ? 0u : 1u, 1);
    }
    if (n % 29u == 28u) m.drop(stack + 8u);
    if (n % 31u == 30u && shape == 5u) m.denied_write = arr + 0x54u;
    return c;
}
bool native(WorldState &s) {
    return owner::bridge(s, [](auto &v) { original::native_frame_misc_reference_268810(v); });
}
void reference(WorldState &s) { original::run_268810(s); }
} // namespace

int main(int argc, char **argv) try {
    const unsigned cases = argc > 1 ? unsigned(std::stoul(argv[1])) : 4000;
    const std::string mode = argc > 2 ? argv[2] : "";
    set_mode(mode, "HALO2_VERIFY_AI_OBJECT_CALLBACKS_WEIGHT_POSITIONS_BY_FACING_DOT");
    std::mt19937 rng(0x268810u + (census_mode ? 1u : 0u) + (mode == "verify" ? 2u : 0u));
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
