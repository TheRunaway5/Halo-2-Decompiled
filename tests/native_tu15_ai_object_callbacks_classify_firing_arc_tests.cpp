// Validate native TU1.5 AI object callbacks classify_firing_arc (271790).
#include "native_tu15_frame_misc_harness.hpp"
#include "campaign/ai/native_tu15_ai_object_callbacks_classify_firing_arc.hpp"
#include <bit>
#include <cstdio>
#include <cstdlib>
#include <random>
#include <string>

using namespace frame_misc_harness;
namespace owner = halo2::native_ai_object_callbacks_classify_firing_arc_detail;
namespace logic = halo2::native_ai_object_callbacks_classify_firing_arc;

namespace original {
using namespace halo2::physics_world_runtime_detail;
static std::uint32_t native_single_spill(long double v, std::uint16_t &st) { return halo2::native_tu15_x87::single_spill(v, st); }
#include "body.inc"
#include "reference.inc"
} // namespace original

namespace {
std::uint32_t f32(float v) { return std::bit_cast<std::uint32_t>(v); }
Case author(std::mt19937 &rng, unsigned n) {
    Case c;
    auto &m = c.memory;
    const std::uint32_t stack = 0x20010800u + (std::uint32_t(rng() % 16u) * 4u);
    for (std::uint32_t k = 0; k < 24u; ++k) m.put(stack - 0x40u + k * 4u, std::uint32_t(rng()));
    m.put(stack, 0x00123456u);
    random_abi(rng, c, stack);
    const std::uint32_t zv = 0x20020000u;
    const std::uint32_t out_dist = 0x20020100u;
    const std::uint32_t out_vec = 0x20020200u;
    const std::uint32_t tgt = 0x20020300u;
    const std::uint32_t orig = 0x20020400u;
    const std::uint32_t dir = 0x20020500u;
    for (std::uint32_t a : {zv, out_dist, out_vec, tgt, orig, dir})
        for (std::uint32_t k = 0; k < 4u; ++k) m.put(a + k * 4u, 0u);

    m.put(logic::kZeroVec3PtrAddr, zv);
    m.put(logic::kEpsilonAddr, f32(0.0001f));
    m.put(logic::kOneFloatAddr, f32(1.0f));
    m.put(logic::kCosConeAddr, f32(0.5f));
    m.put(logic::kZHighMinAddr, f32(0.2f));
    m.put(logic::kZHighMaxAddr, f32(0.8f));
    m.put(logic::kZLowMinAddr, f32(-0.2f));
    m.put(logic::kZLowMaxAddr, f32(1.2f));
    m.put(logic::kR2InnerAddr, f32(0.25f));
    m.put(logic::kR2OuterAddr, f32(1.0f));

    const unsigned shape = n % 8u;
    c.abi.gp[1] = (shape % 2u == 0u) ? out_dist : 0u;
    m.put(stack + 4u, (shape % 3u == 0u) ? 0u : out_vec);
    c.abi.gp[2] = tgt;
    c.abi.gp[6] = orig;
    c.abi.gp[7] = dir;

    // Default unit forward dir = (1, 0, 0), orig = (0, 0, 0)
    m.put(dir + 0u, (shape == 0u) ? f32(0.0f) : f32(1.0f));
    m.put(dir + 4u, f32(0.0f));
    m.put(dir + 8u, f32(0.0f));
    m.put(orig + 0u, f32(0.0f)); m.put(orig + 4u, f32(0.0f)); m.put(orig + 8u, f32(0.0f));

    if (shape == 1u) {
        // Behind cone
        m.put(tgt + 0u, f32(-2.0f)); m.put(tgt + 4u, f32(0.0f)); m.put(tgt + 8u, f32(0.5f));
    } else if (shape == 2u) {
        // High z, inner r2 -> inner_arc (returns 2)
        m.put(tgt + 0u, f32(2.0f)); m.put(tgt + 4u, f32(0.1f)); m.put(tgt + 8u, f32(0.5f));
    } else if (shape == 3u) {
        // Low z, inner r2 -> inner_arc (returns 1)
        m.put(tgt + 0u, f32(2.0f)); m.put(tgt + 4u, f32(0.1f)); m.put(tgt + 8u, f32(0.0f));
    } else if (shape == 4u) {
        // High z, outer r2 -> outer_ring_downgraded (returns 1 via 0x271950)
        m.put(tgt + 0u, f32(2.0f)); m.put(tgt + 4u, f32(0.7f)); m.put(tgt + 8u, f32(0.5f));
    } else if (shape == 5u) {
        // Beyond outer r2 -> rejected_zero
        m.put(tgt + 0u, f32(2.0f)); m.put(tgt + 4u, f32(1.5f)); m.put(tgt + 8u, f32(0.5f));
    } else if (shape == 6u) {
        // Out of z range -> rejected_zero
        m.put(tgt + 0u, f32(2.0f)); m.put(tgt + 4u, f32(0.1f)); m.put(tgt + 8u, f32(2.0f));
    } else {
        // Random finite coordinates
        auto rf = [&]() { return f32(float(int(rng() % 201) - 100) * 0.03f); };
        m.put(tgt + 0u, f32(2.0f + float(int(rng() % 50)) * 0.05f));
        m.put(tgt + 4u, rf());
        m.put(tgt + 8u, rf());
    }
    if (n % 29u == 28u) m.drop(dir);
    if (n % 31u == 30u && c.abi.gp[1] != 0u) m.denied_write = out_dist;
    return c;
}
bool native(WorldState &s) {
    return owner::bridge(s, [](auto &v) { original::native_frame_misc_reference_271790(v); });
}
void reference(WorldState &s) { original::run_271790(s); }
} // namespace

int main(int argc, char **argv) try {
    const unsigned cases = argc > 1 ? unsigned(std::stoul(argv[1])) : 4000;
    const std::string mode = argc > 2 ? argv[2] : "";
    set_mode(mode, "HALO2_VERIFY_AI_OBJECT_CALLBACKS_CLASSIFY_FIRING_ARC");
    std::mt19937 rng(0x271790u + (census_mode ? 1u : 0u) + (mode == "verify" ? 2u : 0u));
    Totals t;
    for (unsigned n = 0; n < cases; ++n) if (!compare(n, author(rng, n), native, reference, t)) return 1;
    if (!census_mode) check_refusals(author(rng, 0u), native);
    report(cases, t, owner::coverage().load(), unsigned(owner::branch_count), mode);
    return 0;
} catch (const std::exception &e) { std::fprintf(stderr, "%s\n", e.what()); return 1; }
