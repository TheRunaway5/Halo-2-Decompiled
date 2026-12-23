// Validate native TU1.5 AI object callbacks update_cover_positions (268140).
#include "native_tu15_frame_misc_harness.hpp"
#include "campaign/ai/native_tu15_ai_object_callbacks_update_cover_positions.hpp"
#include <bit>
#include <cstdio>
#include <cstdlib>
#include <random>
#include <string>

using namespace frame_misc_harness;
namespace owner = halo2::native_ai_object_callbacks_update_cover_positions_detail;
namespace logic = halo2::native_ai_object_callbacks_update_cover_positions;

namespace original {
using namespace halo2::physics_world_runtime_detail;
static std::uint32_t f32b(float v) { return std::bit_cast<std::uint32_t>(v); }
static void run_2a74c0(WorldState &s) {
    log_call(entry_hash(s, 0x2a74c0u));
    if (policy == 7u) throw std::runtime_error("Project fault");
    const std::uint32_t out_clamp = r(s.memory, s.gp[4] + 24u, 4);
    const std::uint32_t out_norm = r(s.memory, s.gp[4] + 20u, 4);
    const std::uint32_t out_pos = r(s.memory, s.gp[4] + 16u, 4);
    w(s.memory, s.observe, 0x2a76a6u, out_clamp, 1, (policy == 2u) ? 2u : 1u);
    w(s.memory, s.observe, 0x2a7560u, out_norm + 0u, 4, f32b(1.0f));
    w(s.memory, s.observe, 0x2a7566u, out_norm + 4u, 4, f32b(0.0f));
    w(s.memory, s.observe, 0x2a7569u, out_norm + 8u, 4, f32b(0.0f));
    w(s.memory, s.observe, 0x2a7718u, out_pos + 0u, 4, f32b(3.0f));
    w(s.memory, s.observe, 0x2a771eu, out_pos + 4u, 4, f32b(4.0f));
    w(s.memory, s.observe, 0x2a7721u, out_pos + 8u, 4, f32b(5.0f));
    s.pop(); s.gp[4] += 24u;
    s.set(0, (policy == 1u) ? 0u : 1u, 1, 0);
}
static void dispatch(WorldState &s, std::uint32_t target, std::uint32_t site, bool) {
    if (target == 0x2a74c0u) { run_2a74c0(s); return; }
    log_call(mix(entry_hash(s, target), site));
    if (target == 0x2762a0u) {
        const std::uint32_t out = s.gp[6];
        w(s.memory, s.observe, 0x2762a0u, out + 0u, 1, 1u); // hit flag at esp_loop+0x40
        w(s.memory, s.observe, 0x2762a0u, out + 0x14u, 4, (policy == 3u) ? 0xffffu : 0u); // edge idx at esp_loop+0x54
        s.pop(); s.gp[4] += 24u;
        s.set(0, 1u, 1, 0);
        return;
    }
    if (target == 0x218960u || target == 0x218a40u) {
        const std::uint32_t dst = s.gp[3];
        w(s.memory, s.observe, target, dst + 0u, 4, f32b(1.0f));
        w(s.memory, s.observe, target, dst + 4u, 4, f32b(0.0f));
        w(s.memory, s.observe, target, dst + 8u, 4, f32b(0.0f));
        s.pop();
        s.set(0, (policy == 4u) ? 0u : 1u, 1, 0);
        return;
    }
    if (target == 0x218780u) { s.pop(); s.gp[4] += 4u; return; }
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
    for (std::uint32_t k = 0; k < 44u; ++k) m.put(stack - 0x80u + k * 4u, std::uint32_t(rng()));
    m.put(stack, 0x00123456u);
    random_abi(rng, c, stack);
    const std::uint32_t ctx = 0x20020000u;
    const std::uint32_t arr = 0x20021000u;
    const std::uint32_t obj = 0x20022000u;
    const std::uint32_t bsp = 0x20023000u;
    const std::uint32_t nav = 0x20024000u;
    const std::uint32_t edges = 0x20025000u;
    const std::uint32_t sarr = 0x20026000u;
    for (std::uint32_t k = 0; k < 0x1a0u; ++k) m.put(ctx + k * 4u, 0u);
    for (std::uint32_t k = 0; k < 0x80u; ++k) m.put(arr + k * 4u, 0u);
    for (std::uint32_t k = 0; k < 0x40u; ++k) m.put(obj + k * 4u, 0u);
    for (std::uint32_t k = 0; k < 0x40u; ++k) m.put(bsp + k * 4u, 0u);
    for (std::uint32_t k = 0; k < 0x20u; ++k) m.put(nav + k * 4u, 0u);
    for (std::uint32_t k = 0; k < 0x20u; ++k) m.put(edges + k * 4u, 0u);
    for (std::uint32_t k = 0; k < 0x40u; ++k) m.put(sarr + k * 4u, 0u);

    m.put(logic::kBspGlobalsPtrAddr, bsp);
    m.put(logic::kRayLenScaleAddr, f32(2.0f));
    m.put(logic::kCoverPullbackAddr, f32(0.5f));
    m.put(logic::kLateralShiftAddr, f32(0.25f));
    m.put(logic::kScoreBonusAddr, f32(0.1f));
    m.put(logic::kStaticDotMinAddr, f32(0.5f));

    m.put(bsp + 0xc4u, 1u);
    m.put(bsp + 0xc8u, nav);
    m.put(nav + 0xcu, edges);
    m.put(edges + 5u, 0x08u, 1);
    m.put(obj + 0xcu, 3u, 2);
    m.put(obj + 0xeu, 0x10u, 1);
    m.put(obj + 0x14u, 1u);

    const unsigned shape = n % 10u;
    m.put(stack + 4u, 0u);
    m.put(stack + 8u, ctx);
    m.put(stack + 12u, (shape == 1u) ? 0u : 2u, 2);
    m.put(stack + 16u, arr);

    m.put(ctx + 0x0u, (shape == 2u) ? 3u : 0u, 2);
    m.put(ctx + 0x55u, (shape == 0u) ? 0u : 1u, 1);
    m.put(ctx + 0x64u, sarr);
    m.put(ctx + 0x618u, 1u, 1);
    m.put(sarr + 0x54u, f32(1.0f)); m.put(sarr + 0x58u, f32(0.0f)); m.put(sarr + 0x5cu, f32(0.0f));

    for (std::uint32_t i = 0; i < 2u; ++i) {
        const std::uint32_t p = arr + i * 0x78u + 0x44u;
        m.put(p - 0x44u, obj);
        m.put(p - 0x40u, 0u, 2); // static idx 0
        m.put(p - 0x3du, (shape == 5u || shape == 6u) ? 0x80u : 0x00u, 1);
        m.put(p - 0x4u, f32((shape == 6u) ? -1.0f : 1.0f));
        m.put(p + 0x0u, f32(0.0f));
        m.put(p + 0x4u, f32(0.0f));
        m.put(p + 0x8u, 1u, 1); // active
        m.put(p + 0x10u, f32(1.0f));
        m.put(p + 0x18u, 1u, 2);
    }
    if (shape == 2u) c.policy = 2u; // kind == 2 -> lateral add
    else if (shape == 3u) c.policy = 0u; // kind == 1 -> lateral sub
    else if (shape == 4u) c.policy = 1u; // project returns 0
    else if (shape == 7u) c.policy = 3u; // edge idx == 0xffff
    else if (shape == 8u) c.policy = 4u; // static lookup fails
    else if (shape == 9u && n % 19u == 18u) c.policy = 7u;
    if (n % 29u == 28u) m.drop(ctx + 0x55u);
    return c;
}
bool native(WorldState &s) {
    return owner::bridge(s, [](auto &v) { original::native_frame_misc_reference_268140(v); },
        [](auto &v, std::uint32_t t, std::uint32_t site) { original::dispatch(v, t, site, false); });
}
void reference(WorldState &s) { original::run_268140(s); }
} // namespace

int main(int argc, char **argv) try {
    const unsigned cases = argc > 1 ? unsigned(std::stoul(argv[1])) : 4000;
    const std::string mode = argc > 2 ? argv[2] : "";
    set_mode(mode, "HALO2_VERIFY_AI_OBJECT_CALLBACKS_UPDATE_COVER_POSITIONS");
    std::mt19937 rng(0x268140u + (census_mode ? 1u : 0u) + (mode == "verify" ? 2u : 0u));
    Totals t;
    for (unsigned n = 0; n < cases; ++n) if (!compare(n, author(rng, n), native, reference, t)) return 1;
    if (!census_mode) check_refusals(author(rng, 0u), native);
    report(cases, t, owner::coverage().load(), unsigned(owner::branch_count), mode);
    return 0;
} catch (const std::exception &e) { std::fprintf(stderr, "%s\n", e.what()); return 1; }
