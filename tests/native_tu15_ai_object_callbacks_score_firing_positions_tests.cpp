// Validate native TU1.5 AI object callbacks score_firing_positions (268510).
#include "native_tu15_frame_misc_harness.hpp"
#include "campaign/ai/native_tu15_ai_object_callbacks_score_firing_positions.hpp"
#include <bit>
#include <cstdio>
#include <cstdlib>
#include <random>
#include <string>

using namespace frame_misc_harness;
namespace owner = halo2::native_ai_object_callbacks_score_firing_positions_detail;
namespace logic = halo2::native_ai_object_callbacks_score_firing_positions;

namespace original {
using namespace halo2::physics_world_runtime_detail;
static void run_1bec60(WorldState &s) {
    log_call(entry_hash(s, 0x1bec60u));
    if (policy == 7u) throw std::runtime_error("Area vis fault");
    s.pop(); s.gp[4] += 8u;
    s.set(0, (policy == 1u) ? 1u : 0u, 1, 0);
}
static void dispatch(WorldState &s, std::uint32_t target, std::uint32_t site, bool) {
    if (target == 0x1bec60u) { run_1bec60(s); return; }
    log_call(mix(entry_hash(s, target), site));
    if (target == 0x26c850u) {
        s.pop(); s.gp[4] += 4u;
        s.gp[0] = (policy == 2u) ? 0u : 0x20026000u;
        return;
    }
    s.pop();
}
#include "body.inc"
#include "reference.inc"
} // namespace original

namespace {
std::uint32_t f32(float v) { return std::bit_cast<std::uint32_t>(v); }
Case author(std::mt19937 &rng, unsigned n) {
    Case c;
    auto &m = c.memory;
    const std::uint32_t stack = 0x20010800u + (std::uint32_t(rng() % 16u) * 4u);
    for (std::uint32_t k = 0; k < 32u; ++k) m.put(stack - 0x40u + k * 4u, std::uint32_t(rng()));
    m.put(stack, 0x00123456u);
    random_abi(rng, c, stack);
    const std::uint32_t ctx = 0x20020000u;
    const std::uint32_t arr = 0x20021000u;
    const std::uint32_t atbl = 0x20024000u;
    const std::uint32_t adata = 0x20025000u;
    const std::uint32_t zone = 0x20026000u;
    for (std::uint32_t k = 0; k < 0x1a0u; ++k) m.put(ctx + k * 4u, 0u);
    for (std::uint32_t k = 0; k < 0x80u; ++k) m.put(arr + k * 4u, 0u);
    for (std::uint32_t k = 0; k < 0x20u; ++k) m.put(atbl + k * 4u, 0u);
    for (std::uint32_t k = 0; k < 0x40u; ++k) m.put(adata + k * 4u, 0u);
    for (std::uint32_t k = 0; k < 8u; ++k) m.put(zone + k * 4u, 0u);

    m.put(logic::kAreasTablePtrAddr, atbl);
    m.put(atbl + 0x44u, adata);
    m.put(adata + 0x3cu + 8u, 0x1234u);
    m.put(zone + 0x10u, 2u, 2);
    m.put(logic::kOneFloatAddr, f32(1.0f));
    m.put(logic::kHalfFloatAddr, f32(0.5f));
    m.put(logic::kDirScaleAddr, f32(0.5f));
    m.put(logic::kDirWeightAddr, f32(0.25f));
    m.put(logic::kBaseScoreLowAddr, f32(0.5f));
    m.put(logic::kRangeMaxAddr, f32(4.0f));
    m.put(logic::kRangeScaleAddr, f32(0.1f));

    const unsigned shape = n % 10u;
    m.put(stack + 4u, 0u); // arg0
    m.put(stack + 8u, ctx); // arg1 (ctx at esp_entry+8 -> after sub 0x10, push ebp, edi: [esp+0x20]!)
    m.put(stack + 12u, (shape == 0u) ? 0u : 2u, 2); // arg2 (count at [esp+0x24])
    m.put(stack + 16u, arr); // arg3 (arr at [esp+0x30] after push ebx, esi!)

    m.put(ctx + 0x668u, (shape == 1u) ? 0u : 1u, 1);
    m.put(ctx + 0x66cu, f32(1.0f)); m.put(ctx + 0x670u, f32(0.0f)); m.put(ctx + 0x674u, f32(0.0f));
    m.put(ctx + 0x54u, 1u, 1); m.put(ctx + 0x55u, 1u, 1);
    m.put(ctx + 0x4u, (shape == 2u) ? 0u : 1u, 1);
    m.put(ctx + 0x8u, 1u); // target_area_handle
    m.put(ctx + 0x11u, (shape % 2u), 1);
    m.put(ctx + 0x14u, (shape % 3u == 0u) ? 1u : 0u, 1);
    m.put(ctx + 0x18u, f32(10.0f));
    m.put(ctx + 0x618u, (shape == 3u) ? 0u : 1u, 1);

    for (std::uint32_t i = 0; i < 2u; ++i) {
        const std::uint32_t base = arr + i * 0x78u;
        const std::uint32_t p = base + 0x38u;
        m.put(p - 0x34u, 0x20026000u);
        m.put(p - 0x32u, (shape == 4u && i == 0u) ? 0x8001u : 1u, 2);
        m.put(p - 0x20u, f32((shape == 5u) ? 2.0f : ((shape == 6u) ? 7.0f : 15.0f)));
        m.put(p - 0x10u, f32((shape == 7u) ? 6.0f : 2.0f));
        m.put(p - 0x4u, f32((shape == 8u) ? -1.0f : 1.0f));
        m.put(p + 0x0u, f32(0.0f)); m.put(p + 0x4u, f32(0.0f));
        m.put(p + 0x8u, f32((shape == 9u) ? -1.0f : 1.0f));
        m.put(p + 0xcu, f32(0.0f)); m.put(p + 0x10u, f32(0.0f));
        m.put(p + 0x14u, 1u, 1);
        m.put(p + 0x1cu, f32(0.5f));
    }
    if (shape == 4u) c.policy = 1u;
    else if (shape == 5u) c.policy = 2u;
    else if (shape == 9u && n % 19u == 18u) c.policy = 7u;
    if (n % 29u == 28u) m.drop(ctx + 0x668u);
    return c;
}
bool native(WorldState &s) {
    return owner::bridge(s, [](auto &v) { original::native_frame_misc_reference_268510(v); },
        [](auto &v, std::uint32_t t, std::uint32_t site) { original::dispatch(v, t, site, false); });
}
void reference(WorldState &s) { original::run_268510(s); }
} // namespace

int main(int argc, char **argv) try {
    const unsigned cases = argc > 1 ? unsigned(std::stoul(argv[1])) : 4000;
    const std::string mode = argc > 2 ? argv[2] : "";
    set_mode(mode, "HALO2_VERIFY_AI_OBJECT_CALLBACKS_SCORE_FIRING_POSITIONS");
    std::mt19937 rng(0x268510u + (census_mode ? 1u : 0u) + (mode == "verify" ? 2u : 0u));
    Totals t;
    for (unsigned n = 0; n < cases; ++n) if (!compare(n, author(rng, n), native, reference, t)) return 1;
    if (!census_mode) check_refusals(author(rng, 0u), native);
    report(cases, t, owner::coverage().load(), unsigned(owner::branch_count), mode);
    return 0;
} catch (const std::exception &e) { std::fprintf(stderr, "%s\n", e.what()); return 1; }
