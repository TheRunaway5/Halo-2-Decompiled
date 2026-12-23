// Validate native TU1.5 AI object callbacks score_weapon_range_and_los (268BB0).
#include "native_tu15_frame_misc_harness.hpp"
#include "campaign/ai/native_tu15_ai_object_callbacks_score_weapon_range_and_los.hpp"
#include <bit>
#include <cstdio>
#include <cstdlib>
#include <random>
#include <string>

using namespace frame_misc_harness;
namespace owner = halo2::native_ai_object_callbacks_score_weapon_range_and_los_detail;
namespace logic = halo2::native_ai_object_callbacks_score_weapon_range_and_los;

namespace original {
using namespace halo2::physics_world_runtime_detail;
static std::uint32_t native_single_spill(long double v, std::uint16_t &st) { return halo2::native_tu15_x87::single_spill(v, st); }
static unsigned iter_rem = 0;
static void run_e77d0(WorldState &s) {
    log_call(entry_hash(s, 0xe77d0u));
    s.pop();
    s.gp[0] = (policy == 6u) ? 0xffffffffu : 2u;
}
static void dispatch(WorldState &s, std::uint32_t target, std::uint32_t site, bool) {
    if (target == 0xe77d0u) { run_e77d0(s); return; }
    log_call(mix(entry_hash(s, target), site));
    if (target == 0x1ea1d0u) {
        s.pop();
        s.gp[0] = (policy == 1u || policy == 2u || policy == 6u) ? 0xffffffffu : 1u;
        return;
    }
    if (target == 0x1ed530u) {
        if (policy == 7u) throw std::runtime_error("Wep info fault");
        s.pop(); s.gp[4] += 4u;
        s.gp[0] = (policy == 2u) ? 0u : ((iter_rem == 1u) ? 0x20027100u : 0x20027000u);
        return;
    }
    if (target == 0xd2b60u) { iter_rem = (policy == 2u) ? 1u : 2u; s.pop(); return; }
    if (target == 0xd2bd0u) {
        const std::uint32_t it = s.gp[2];
        if (iter_rem > 0u) {
            --iter_rem;
            w(s.memory, s.observe, 0xd2bd0u, it + 0x10u, 4, 2u);
            s.set(0, 1u, 1, 0);
        } else {
            s.set(0, 0u, 1, 0);
        }
        s.pop();
        return;
    }
    if (target == 0x27c710u) {
        s.pop();
        s.gp[0] = (policy == 3u || policy == 4u || policy == 5u) ? 0x20028000u : 0u;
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
    for (std::uint32_t k = 0; k < 36u; ++k) m.put(stack - 0x50u + k * 4u, std::uint32_t(rng()));
    m.put(stack, 0x00123456u);
    random_abi(rng, c, stack);
    const std::uint32_t ctx = 0x20020000u;
    const std::uint32_t arr = 0x20021000u;
    const std::uint32_t otbl = 0x20022000u;
    const std::uint32_t odata = 0x20023000u;
    const std::uint32_t obj1 = 0x20024000u;
    const std::uint32_t obj2 = 0x20024400u;
    const std::uint32_t atbl = 0x20025000u;
    const std::uint32_t adata = 0x20025400u;
    const std::uint32_t info0 = 0x20027000u;
    const std::uint32_t info1 = 0x20027100u;
    const std::uint32_t cstat = 0x20028000u;
    for (std::uint32_t k = 0; k < 0x1c0u; ++k) m.put(ctx + k * 4u, 0u);
    for (std::uint32_t k = 0; k < 0x80u; ++k) m.put(arr + k * 4u, 0u);
    for (std::uint32_t a : {otbl, odata, obj1, obj2, atbl, info0, info1, cstat})
        for (std::uint32_t k = 0; k < 0x60u; ++k) m.put(a + k * 4u, 0u);
    for (std::uint32_t k = 0; k < 0x100u; ++k) m.put(adata + 0x200u + k * 4u, 0u);

    m.put(logic::kObjectTablePtrAddr, otbl);
    m.put(otbl + 0x44u, odata);
    m.put(odata + 1u * 12u + 8u, obj1);
    m.put(odata + 2u * 12u + 8u, obj2);
    m.put(obj1 + 0u, 0x1111u);
    m.put(obj2 + 0u, 0x2222u);
    m.put(obj2 + 0xcu, 7u, 2);
    m.put(obj2 + 0xaau, 0u, 1);
    m.put(obj2 + 0x12cu, 0xffffffffu);
    m.put(logic::kActorTablePtrAddr, atbl);
    m.put(atbl + 0x44u, adata);
    m.put(adata + 0x26cu, 1u);

    m.put(info0 + 0xcu, f32(8.0f)); m.put(info0 + 0x14u, f32(1.0f)); m.put(info0 + 0x18u, f32(6.0f));
    m.put(info0 + 0x24u, f32(1.5f)); m.put(info0 + 0x28u, f32(7.0f));
    m.put(info0 + 0x2cu, f32(2.0f)); m.put(info0 + 0x30u, f32(9.0f));
    m.put(info1 + 0xcu, f32(12.0f)); m.put(info1 + 0x14u, f32(1.0f)); m.put(info1 + 0x18u, f32(8.0f));

    m.put(logic::kRangeScaleFactorAddr, f32(1.5f));
    m.put(logic::kRangeWeightAddr, f32(0.5f));
    m.put(logic::kRangeSlopeMaxAddr, f32(2.0f));
    m.put(logic::kHalfFloatAddr, f32(0.5f));
    m.put(logic::kSectorBonusAddr, f32(0.25f));
    m.put(logic::kMaxRayDistSqInitAddr, f32(100.0f));
    m.put(logic::kMaxRayDistSqCapAddr, f32(25.0f));
    m.put(logic::kRayPenaltyMaxAddr, f32(1.0f));
    m.put(logic::kRayPenaltyScaleAddr, f32(0.1f));

    const unsigned shape = n % 10u;
    // esp_entry+4 = actor_h -> [esp_inner+0x28] (sub 0x1c + push ebx, ebp = -0x24; +0x28 = +4!)
    // After push esi, edi: esp_inner = esp_entry - 0x2c
    // +0x30 = +4 (reused for best_info/min_range)
    // +0x34 = +8 (ctx)
    // +0x38 = +12 (count)
    // +0x3c = +16 (arr)
    m.put(stack + 4u, 0u); // actor_h (idx 0)
    m.put(stack + 8u, ctx);
    m.put(stack + 12u, (shape == 2u) ? 0u : 2u, 2);
    m.put(stack + 16u, arr);

    m.put(ctx + 0x274u, 2u, 2);
    m.put(ctx + 0x278u, (shape == 8u) ? 0u : 1u, 2);
    m.put(ctx + 0x618u, 1u, 1);
    m.put(ctx + 0x65cu, 7u, 2);
    m.put(ctx + 0x678u, f32(1.5f));
    // Threat ray 0 (type=2) at ctx+0x27c (rptr=ctx+0x290, rptr-0x14=0x27c)
    m.put(ctx + 0x27cu, 2u, 2);
    m.put(ctx + 0x280u, f32(0.0f)); m.put(ctx + 0x284u, f32(0.0f)); m.put(ctx + 0x288u, f32(0.0f));
    m.put(ctx + 0x28cu, f32(1.0f)); m.put(ctx + 0x290u, f32(0.0f)); m.put(ctx + 0x294u, f32(0.0f));
    // Threat ray 1 (type=1, skipped)
    m.put(ctx + 0x27cu + 0x1cu, 1u, 2);

    for (std::uint32_t i = 0; i < 2u; ++i) {
        const std::uint32_t p = arr + i * 0x78u + 0x54u;
        m.put(p - 0x54u, obj2);
        m.put(p - 0x48u, f32(3.0f)); m.put(p - 0x44u, f32((i == 0u) ? 1.0f : 10.0f)); m.put(p - 0x40u, f32(0.0f));
        m.put(p - 0x24u, f32((shape == 6u) ? 16.0f : 9.0f));
        m.put(p - 0x8u, 1u, 1);
        m.put(p + 0x0u, f32(1.0f));
    }
    if (shape == 0u) c.policy = 2u; // no weapon info
    else if (shape == 1u) { c.policy = 1u; m.put(adata + 0x26cu, 0xffffffffu); } // no group -> no_weapon_info
    else if (shape == 3u) c.policy = 1u; // fallback iterator finds best weapon
    else if (shape == 4u) { c.policy = 3u; m.put(cstat + 0x31u, 2u, 1); } // mode1 override
    else if (shape == 5u) { c.policy = 4u; m.put(cstat + 0x31u, 0u, 1); m.put(cstat + 0x24u, 2u, 2); } // mode2
    else if (shape == 9u && n % 19u == 18u) c.policy = 7u;
    if (n % 29u == 28u) m.drop(logic::kObjectTablePtrAddr);
    return c;
}
bool native(WorldState &s) {
    return owner::bridge(s, [](auto &v) { original::native_frame_misc_reference_268bb0(v); },
        [](auto &v, std::uint32_t t, std::uint32_t site) { original::dispatch(v, t, site, false); });
}
void reference(WorldState &s) { original::run_268bb0(s); }
} // namespace

int main(int argc, char **argv) try {
    const unsigned cases = argc > 1 ? unsigned(std::stoul(argv[1])) : 4000;
    const std::string mode = argc > 2 ? argv[2] : "";
    set_mode(mode, "HALO2_VERIFY_AI_OBJECT_CALLBACKS_SCORE_WEAPON_RANGE_AND_LOS");
    std::mt19937 rng(0x268bb0u + (census_mode ? 1u : 0u) + (mode == "verify" ? 2u : 0u));
    Totals t;
    for (unsigned n = 0; n < cases; ++n) if (!compare(n, author(rng, n), native, reference, t)) return 1;
    if (!census_mode) check_refusals(author(rng, 0u), native);
    report(cases, t, owner::coverage().load(), unsigned(owner::branch_count), mode);
    return 0;
} catch (const std::exception &e) { std::fprintf(stderr, "%s\n", e.what()); return 1; }
