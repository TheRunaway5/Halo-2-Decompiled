// Validate native TU1.5 AI object callbacks score_cover_and_threats (268FA0).
#include "native_tu15_frame_misc_harness.hpp"
#include "campaign/ai/native_tu15_ai_object_callbacks_score_cover_and_threats.hpp"
#include <bit>
#include <cstdio>
#include <cstdlib>
#include <random>
#include <string>

using namespace frame_misc_harness;
namespace owner = halo2::native_ai_object_callbacks_score_cover_and_threats_detail;
namespace logic = halo2::native_ai_object_callbacks_score_cover_and_threats;

namespace original {
using namespace halo2::physics_world_runtime_detail;
static std::uint32_t native_single_spill(long double v, std::uint16_t &st) { return halo2::native_tu15_x87::single_spill(v, st); }
static std::uint32_t f32b(float v) { return std::bit_cast<std::uint32_t>(v); }
static void run_1b92d0(WorldState &s) {
    log_call(entry_hash(s, 0x1b92d0u));
    w(s.memory, s.observe, 0x1b92d0u, s.gp[2], 4, f32b(4.0f));  // r_max^2 = 4 -> 2
    w(s.memory, s.observe, 0x1b92d0u, s.gp[6], 4, f32b(25.0f)); // r_min^2 = 25 -> 5
    s.pop();
}
static void run_271790(WorldState &s) {
    log_call(entry_hash(s, 0x271790u));
    if (policy == 7u) throw std::runtime_error("Arc fault");
    if (s.gp[1] != 0u) w(s.memory, s.observe, 0x271790u, s.gp[1], 4, f32b((policy == 5u) ? 1.5f : 0.4f));
    s.pop(); s.gp[4] += 4u;
    s.gp[0] = (policy == 3u) ? 2u : ((policy == 4u) ? 1u : 0u);
}
static void dispatch(WorldState &s, std::uint32_t target, std::uint32_t site, bool) {
    if (target == 0x1b92d0u) { run_1b92d0(s); return; }
    if (target == 0x271790u) { run_271790(s); return; }
    log_call(mix(entry_hash(s, target), site));
    if (target == 0x1ed4f0u) { s.pop(); s.gp[0] = (policy == 1u) ? 0u : 0x20027000u; return; }
    if (target == 0x1e7810u) { s.pop(); s.set(0, (policy == 2u) ? 1u : 0u, 1, 0); return; }
    if (target == 0xbbe00u) {
        const std::uint32_t dst = s.gp[6];
        w(s.memory, s.observe, 0xbbe00u, dst + 0u, 4, f32b(0.0f));
        w(s.memory, s.observe, 0xbbe00u, dst + 4u, 4, f32b(0.0f));
        w(s.memory, s.observe, 0xbbe00u, dst + 8u, 4, f32b(0.0f));
        s.pop();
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
    for (std::uint32_t k = 0; k < 40u; ++k) m.put(stack - 0x60u + k * 4u, std::uint32_t(rng()));
    m.put(stack, 0x00123456u);
    random_abi(rng, c, stack);

    const std::uint32_t ctx = 0x20020000u;
    const std::uint32_t arr = 0x20021000u;
    const std::uint32_t atbl = 0x20022000u;
    const std::uint32_t adata = 0x20022400u;
    const std::uint32_t ptbl = 0x20023000u;
    const std::uint32_t pdata = 0x20023400u;
    const std::uint32_t scen = 0x20024000u;
    const std::uint32_t sqs = 0x20024400u;
    const std::uint32_t otbl = 0x20025000u;
    const std::uint32_t odata = 0x20025400u;
    const std::uint32_t obj = 0x20025800u;
    const std::uint32_t ttbl = 0x20026000u;
    const std::uint32_t cdef0 = 0x20026400u;
    const std::uint32_t cdef1 = 0x20026500u;
    const std::uint32_t cblk = 0x20026600u;
    const std::uint32_t winfo = 0x20027000u;

    for (std::uint32_t k = 0; k < 0x1c0u; ++k) m.put(ctx + k * 4u, 0u);
    for (std::uint32_t k = 0; k < 0x80u; ++k) m.put(arr + k * 4u, 0u);
    for (std::uint32_t a : {atbl, adata, ptbl, pdata, scen, sqs, otbl, odata, obj, ttbl, cdef0, cdef1, cblk, winfo})
        for (std::uint32_t k = 0; k < 0xa0u; ++k) m.put(a + k * 4u, 0u);

    m.put(logic::kActorTablePtrAddr, atbl); m.put(atbl + 0x44u, adata);
    m.put(logic::kPropTablePtrAddr, ptbl); m.put(ptbl + 0x44u, pdata);
    m.put(logic::kScenarioPtrAddr, scen); m.put(scen + 0x244u, sqs);
    m.put(logic::kObjectTablePtrAddr, otbl); m.put(otbl + 0x44u, odata);
    m.put(logic::kTagInstancesPtrAddr, ttbl);

    m.put(logic::kBaseThreatWeightAddr, f32(0.5f));
    m.put(logic::kRangeLimitScaleAddr, f32(2.0f));
    m.put(logic::kRangeFactorAddr, f32(0.1f));
    m.put(logic::kOneFloatAddr, f32(1.0f));
    m.put(logic::kMinWeightAddr, f32(0.1f));
    m.put(logic::kEpsWeightAddr, f32(0.01f));
    m.put(logic::kMaxThreatDistAddr, f32(100.0f));
    m.put(logic::kTier1BonusAddr, f32(0.3f));
    m.put(logic::kTierDefaultBonusAddr, f32(0.6f));
    m.put(logic::kSecTier1BonusAddr, f32(0.5f));
    m.put(logic::kSecTierDefaultBonusAddr, f32(0.8f));
    m.put(logic::kProxDistMaxAddr, f32(3.0f));
    m.put(logic::kProxLerpScaleAddr, f32(0.4f));

    // Actor 0
    m.put(adata + 0x24u, 1u, 2);
    m.put(adata + 0x30u, 0u); // prop 0
    m.put(adata + 0x54u, 1u); // char tag 1 -> parent 2
    // Prop 0
    m.put(pdata + 0x2au, 0u, 2); // squad 0
    m.put(pdata + 0x80u, 1u);    // obj 1
    // Squad 0
    m.put(sqs + 0x24u, 0x10u);
    m.put(sqs + 0x4eu, 1u, 2);
    // Obj 1
    m.put(odata + 1u * 12u + 8u, obj);
    m.put(obj + 0x138u, 2u, 2);
    // Char tags 1 -> 2
    m.put(ttbl + 1u * 16u + 8u, cdef0);
    m.put(cdef0 + 0x5cu, 0u);
    m.put(cdef0 + 0x8u, 2u);
    m.put(ttbl + 2u * 16u + 8u, cdef1);
    m.put(cdef1 + 0x5cu, 1u);
    m.put(cdef1 + 0x60u, cblk);
    m.put(cblk + 0u, 0x4u, 1);
    // Wep info
    m.put(winfo + 0xcu, f32(4.0f));

    const unsigned shape = n % 10u;
    // stack+4 = actor_h (0), stack+8 = ctx, stack+12 = count, stack+16 = arr
    m.put(stack + 4u, 0u);
    m.put(stack + 8u, ctx);
    m.put(stack + 12u, 2u, 2);
    m.put(stack + 16u, arr);

    m.put(ctx + 0x18u, f32(10.0f));
    m.put(ctx + 0x55u, 1u, 1);
    m.put(ctx + 0x5bu, (shape == 0u) ? 1u : 0u, 1);
    m.put(ctx + 0x274u, 2u, 2);
    m.put(ctx + 0x276u, (shape == 1u) ? 0u : 1u, 2);
    m.put(ctx + 0x27cu, 0u, 2);
    m.put(ctx + 0x27cu + 0x1cu, 1u, 2);
    m.put(ctx + 0x618u, 1u, 1);
    m.put(ctx + 0x61cu, f32((shape == 2u) ? 10.0f : ((shape == 3u) ? 5.0f : 2.0f)));

    if (shape == 4u) m.put(adata + 0x30u, 0xffffffffu); // no prop -> exercises char tag walk in sec3!
    if (shape == 5u) { m.put(adata + 0x30u, 0xffffffffu); c.policy = 5u; } // prox lerp > min
    else if (shape == 6u) c.policy = 3u; // tier 2
    else if (shape == 7u) c.policy = 4u; // tier 1
    else if (shape == 8u) c.policy = 2u; // prop vis == 1 -> no had_tgt
    else if (shape == 9u && n % 19u == 18u) c.policy = 7u;

    for (std::uint32_t i = 0; i < 2u; ++i) {
        const std::uint32_t base = arr + i * 0x78u;
        m.put(base + 0xcu, f32(i == 0u ? 1.0f : 3.0f)); // pos x
        m.put(base + 0x10u, f32(0.0f)); // pos y
        m.put(base + 0x14u, f32(0.0f)); // pos z
        m.put(base + 0x18u, f32(4.0f)); // s1 dist
        m.put(base + 0x4cu, 1u, 1); // active (base+0x18+0x34, base+0x14+0x38, base+0x54-8)
        m.put(base + 0x54u, f32(1.0f)); // score
    }
    if (n % 29u == 28u) m.drop(logic::kActorTablePtrAddr);
    return c;
}
bool native(WorldState &s) {
    return owner::bridge(s, [](auto &v) { original::native_frame_misc_reference_268fa0(v); },
        [](auto &v, std::uint32_t t, std::uint32_t site) { original::dispatch(v, t, site, false); });
}
void reference(WorldState &s) { original::run_268fa0(s); }
} // namespace

int main(int argc, char **argv) try {
    const unsigned cases = argc > 1 ? unsigned(std::stoul(argv[1])) : 4000;
    const std::string mode = argc > 2 ? argv[2] : "";
    set_mode(mode, "HALO2_VERIFY_AI_OBJECT_CALLBACKS_SCORE_COVER_AND_THREATS");
    std::mt19937 rng(0x268fa0u + (census_mode ? 1u : 0u) + (mode == "verify" ? 2u : 0u));
    Totals t;
    for (unsigned n = 0; n < cases; ++n) if (!compare(n, author(rng, n), native, reference, t)) return 1;
    if (!census_mode) check_refusals(author(rng, 0u), native);
    report(cases, t, owner::coverage().load(), unsigned(owner::branch_count), mode);
    return 0;
} catch (const std::exception &e) { std::fprintf(stderr, "%s\n", e.what()); return 1; }
