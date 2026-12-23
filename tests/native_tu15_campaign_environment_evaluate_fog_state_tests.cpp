// Validate native TU1.5 campaign environment evaluate_fog_state (1310F0).
#include "native_tu15_frame_misc_harness.hpp"
#include "campaign/native_tu15_campaign_environment_evaluate_fog_state.hpp"
#include <bit>
#include <cstdio>
#include <cstdlib>
#include <random>
#include <string>

using namespace frame_misc_harness;
namespace owner = halo2::native_campaign_environment_evaluate_fog_state_detail;
namespace logic = halo2::native_campaign_environment_evaluate_fog_state;

namespace original {
using namespace halo2::physics_world_runtime_detail;
static constexpr std::uint32_t selected(std::uint32_t v, halo2::SourcePhysicsContactImage) { return v; }
static void run_131ac0(WorldState &s) {
    log_call(entry_hash(s, 0x131ac0u));
    if (policy == 7u) throw std::runtime_error("Atm eval fault");
    s.pop();
    const std::uint32_t fog = r(s.memory, s.gp[4] + 8u, 4);
    s.gp[4] += 12u;
    // Populate representative fog fields for downstream branching
    w(s.memory, s.observe, 0x131b00u, fog + 0x28u, 4, (policy == 2u || policy == 4u) ? 0x3f800000u : 0x3f000000u);
    w(s.memory, s.observe, 0x131b00u, fog + 0x40u, 4, (policy == 3u) ? 0x3f800000u : ((policy == 2u) ? 0u : 0x3f000000u));
    w(s.memory, s.observe, 0x131b00u, fog + 0x68u, 4, (policy == 1u) ? 0x3f000000u : 0x3f800000u);
    w(s.memory, s.observe, 0x131b00u, fog + 0x6cu, 4, (policy == 5u) ? 0x00010001u : 0xffffffffu);
    w(s.memory, s.observe, 0x131b00u, fog + 0x9cu, 4, (policy == 5u) ? 0x00010001u : 0xffffffffu);
    w(s.memory, s.observe, 0x131b00u, fog + 0xacu, 4, (policy == 5u) ? 0x3f000000u : 0u);
    w(s.memory, s.observe, 0x131b00u, fog + 0x11cu, 4, (policy == 4u) ? 0x3f000000u : 0u);
}
static void run_1329b0(WorldState &s) {
    log_call(entry_hash(s, 0x1329b0u));
    s.pop();
    s.gp[4] += 8u;
    s.gp[0] = (policy & 1u);
}
static void run_132cd0(WorldState &s) { log_call(entry_hash(s, 0x132cd0u)); s.pop(); }
static void run_1330e0(WorldState &s) { log_call(entry_hash(s, 0x1330e0u)); s.pop(); s.gp[4] += 4u; }
static void run_1336c0(WorldState &s) { log_call(entry_hash(s, 0x1336c0u)); s.pop(); }
static void run_1338f0(WorldState &s) {
    log_call(entry_hash(s, 0x1338f0u));
    s.pop();
    s.gp[0] = (policy == 5u) ? 3u : 1u;
}
static void dispatch(WorldState &s, std::uint32_t target, std::uint32_t site, bool) {
    if (target == 0x131ac0u) { run_131ac0(s); return; }
    if (target == 0x1329b0u) { run_1329b0(s); return; }
    if (target == 0x132cd0u) { run_132cd0(s); return; }
    if (target == 0x1330e0u) { run_1330e0(s); return; }
    if (target == 0x1336c0u) { run_1336c0(s); return; }
    if (target == 0x1338f0u) { run_1338f0(s); return; }
    log_call(mix(entry_hash(s, target), site));
    s.pop();
}
#include "body.inc"
#include "reference.inc"
} // namespace original

namespace {
void fill_words(Memory &m, std::uint32_t base, std::uint32_t count, std::mt19937 &rng) {
    for (std::uint32_t k = 0; k < count; ++k) m.put(base + k * 4u, std::uint32_t(rng()));
}
std::uint32_t rand_f32(std::mt19937 &rng, bool allow_special) {
    if (allow_special) { std::mt19937_64 f(rng()); return special_float(f); }
    return std::bit_cast<std::uint32_t>(float(int(rng() % 201) - 50) * 0.05f);
}
Case author(std::mt19937 &rng, unsigned n) {
    Case c;
    auto &m = c.memory;
    const std::uint32_t stack = 0x20010800u + (std::uint32_t(rng() % 16u) * 4u);
    fill_words(m, stack - 0x60u, 0x30u, rng);
    m.put(stack, 0x00123456u);
    random_abi(rng, c, stack);

    const std::uint32_t fog = 0x20020800u;
    const std::uint32_t pos = 0x20022000u;
    const std::uint32_t fwd = 0x20022100u;
    const std::uint32_t tags = 0x20023000u;
    const std::uint32_t tdef = 0x20024000u;
    fill_words(m, fog - 0x200u, 0x100u, rng);
    fill_words(m, fog, 0x60u, rng);
    fill_words(m, pos, 4u, rng);
    fill_words(m, fwd, 4u, rng);
    fill_words(m, tags, 0x40u, rng);
    fill_words(m, tdef, 0x10u, rng);

    const unsigned shape = n % 12u;
    c.abi.gp[0] = fog;
    c.abi.gp[1] = (shape == 2u) ? 0xffffffffu : 3u;
    m.put(stack + 4u, pos);
    m.put(stack + 8u, fwd);
    m.put(stack + 12u, (shape == 4u || shape == 5u) ? 1u : 0u, 1); // patchy_only
    m.put(stack + 16u, (shape == 3u) ? 0u : 1u, 1); // enabled

    m.put(logic::kBspGlobalsPtrAddr, (shape == 0u) ? 0u : 0x20025000u);
    m.put(logic::kScenarioPtrAddr, (shape == 1u) ? 0u : 0x20026000u);
    m.put(logic::kTagInstancesPtrAddr, tags);
    m.put(logic::kOneFloatConstAddr, 0x3f800000u);
    m.put(logic::kFogEvalScratchFlag0Addr, 0u);
    m.put(logic::kFogEvalCamPosXAddr, 0u);
    m.put(logic::kFogEvalCamPosYAddr, 0u);
    m.put(logic::kFogEvalCamPosZAddr, 0u);
    m.put(logic::kFogEvalOverrideOut0Addr, 0u);
    m.put(logic::kFogEvalOverrideOut1Addr, 0u);
    m.put(tags + 1u * 16u + 8u, tdef);
    m.put(tdef + 0u, (shape % 4u), 1);

    if (shape == 4u) c.policy = 1u;
    else if (shape == 5u) c.policy = 0u;
    else if (shape == 6u) c.policy = 2u; // pick_a0
    else if (shape == 7u) c.policy = 3u; // pick_a1
    else if (shape == 8u) c.policy = 4u; // do_mix (evaluated_composite_blended)
    else if (shape == 9u) c.policy = 5u; // mode 3 + tag flags
    else if (shape == 10u && n % 19u == 18u) c.policy = 7u; // child fault
    else c.policy = 4u;

    if (n % 29u == 28u) m.drop(logic::kBspGlobalsPtrAddr);
    if (n % 31u == 30u) m.denied_write = logic::kFogEvalScratchFlag0Addr;
    return c;
}
bool native(WorldState &s) {
    return owner::bridge(s, [](auto &v) { original::native_frame_misc_reference_1310f0(v); },
        [](auto &v, std::uint32_t t, std::uint32_t site) { original::dispatch(v, t, site, false); });
}
void reference(WorldState &s) { original::run_1310f0(s); }
} // namespace

int main(int argc, char **argv) try {
    const unsigned cases = argc > 1 ? unsigned(std::stoul(argv[1])) : 4000;
    const std::string mode = argc > 2 ? argv[2] : "";
    set_mode(mode, "HALO2_VERIFY_CAMPAIGN_ENVIRONMENT_EVALUATE_FOG_STATE");
    std::mt19937 rng(0x1310f0u + (census_mode ? 1u : 0u) + (mode == "verify" ? 2u : 0u));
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
