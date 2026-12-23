// Validate native TU1.5 campaign environment select_planar_fog (1329B0).
#include "native_tu15_frame_misc_harness.hpp"
#include "campaign/native_tu15_campaign_environment_select_planar_fog.hpp"
#include <bit>
#include <cstdio>
#include <cstdlib>
#include <random>
#include <string>

using namespace frame_misc_harness;
namespace owner = halo2::native_campaign_environment_select_planar_fog_detail;
namespace logic = halo2::native_campaign_environment_select_planar_fog;

namespace original {
using namespace halo2::physics_world_runtime_detail;
static constexpr std::uint32_t selected(std::uint32_t v, halo2::SourcePhysicsContactImage) { return v; }
static void run_1343b0(WorldState &s) {
    log_call(entry_hash(s, 0x1343b0u));
    if (policy == 3u) throw std::runtime_error("Palette lookup fault");
    s.pop();
    s.gp[0] = (policy == 0u) ? 0u : 0x20025000u;
}
static void dispatch(WorldState &s, std::uint32_t target, std::uint32_t site, bool) {
    if (target == 0x1343b0u) { run_1343b0(s); return; }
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
    return std::bit_cast<std::uint32_t>(float(int(rng() % 201) - 100) * 0.05f);
}
Case author(std::mt19937 &rng, unsigned n) {
    Case c;
    auto &m = c.memory;
    const std::uint32_t stack = 0x20010800u + (std::uint32_t(rng() % 16u) * 4u);
    fill_words(m, stack - 0x40u, 0x20u, rng);
    m.put(stack, 0x00123456u);
    random_abi(rng, c, stack);
    const std::uint32_t fog = 0x20020000u;
    const std::uint32_t bsp = 0x20021000u;
    const std::uint32_t clusters = 0x20022000u;
    const std::uint32_t planes = 0x20023000u;
    const std::uint32_t scen = 0x20024000u;
    const std::uint32_t pal = 0x20025000u;
    const std::uint32_t tags = 0x20026000u;
    const std::uint32_t tdef = 0x20027000u;
    const std::uint32_t pos = 0x20028000u;
    const std::uint32_t fwd = 0x20029000u;
    const bool sp = (n % 23u == 0u);
    for (std::uint32_t k = 0; k < 0x50u; ++k) m.put(fog + k * 4u, rand_f32(rng, sp));
    fill_words(m, bsp, 0x40u, rng);
    fill_words(m, clusters, 0x80u, rng);
    for (std::uint32_t k = 0; k < 0x20u; ++k) m.put(planes + k * 4u, rand_f32(rng, sp));
    fill_words(m, scen, 0x100u, rng);
    fill_words(m, pal, 0x20u, rng);
    fill_words(m, tags, 0x40u, rng);
    for (std::uint32_t k = 0; k < 0x20u; ++k) m.put(tdef + k * 4u, rand_f32(rng, sp));
    for (std::uint32_t k = 0; k < 4u; ++k) { m.put(pos + k * 4u, rand_f32(rng, sp)); m.put(fwd + k * 4u, rand_f32(rng, sp)); }

    const unsigned shape = n % 10u;
    c.abi.gp[0] = 0u; // cluster 0
    c.abi.gp[6] = fog;
    c.policy = (shape == 9u && n % 19u == 18u) ? 3u : ((shape == 0u) ? 0u : 1u);
    m.put(stack + 4u, pos);
    m.put(stack + 8u, fwd);
    m.put(logic::kBspGlobalsPtrAddr, bsp);
    m.put(logic::kScenarioPtrAddr, (shape == 1u) ? 0u : scen);
    m.put(logic::kTagInstancesPtrAddr, tags);
    m.put(logic::kMinOpacityConstAddr, 0x3dcccccd);
    m.put(logic::kOneFloatConstAddr, 0x3f800000u);

    m.put(bsp + 0xa0u, clusters);
    m.put(bsp + 0x68u, planes);
    m.put(scen + 0x348u, 4u);
    m.put(scen + 0x34cu, pal);
    m.put(planes + 0u, 0u, 2); // pal_idx 0
    m.put(pal + 8u, (shape == 2u) ? 0xffffffffu : 0x00010001u);
    m.put(tags + 1u * 16u + 8u, tdef);
    m.put(tdef + 0u, (shape == 3u) ? 0x10u : ((shape == 4u) ? 0x20u : 0u), 2);
    m.put(fog + 0x104u, 0u, 1);
    m.put(fog + 0xdcu, (shape == 8u) ? 0x3f000000u : 0u);

    if (shape <= 4u || shape == 5u || shape == 8u) {
        m.put(clusters + 0x71u, 0u, 1); // plane palette path
        m.put(clusters + 0x70u, 0xffu, 1);
    } else if (shape == 6u || shape == 7u || shape == 9u) {
        m.put(clusters + 0x71u, 0xffu, 1); // cluster volume path
        m.put(clusters + 0x70u, (shape == 6u) ? 0xffu : 1u, 1);
    }
    if (n % 29u == 28u) m.drop(logic::kBspGlobalsPtrAddr);
    if (n % 31u == 30u) m.denied_write = fog + 0xf4u;
    return c;
}
bool native(WorldState &s) {
    return owner::bridge(s, [](auto &v) { original::native_frame_misc_reference_1329b0(v); },
        [](auto &v, std::uint32_t t, std::uint32_t site) { original::dispatch(v, t, site, false); });
}
void reference(WorldState &s) { original::run_1329b0(s); }
} // namespace

int main(int argc, char **argv) try {
    const unsigned cases = argc > 1 ? unsigned(std::stoul(argv[1])) : 4000;
    const std::string mode = argc > 2 ? argv[2] : "";
    set_mode(mode, "HALO2_VERIFY_CAMPAIGN_ENVIRONMENT_SELECT_PLANAR_FOG");
    std::mt19937 rng(0x1329b0u + (census_mode ? 1u : 0u) + (mode == "verify" ? 2u : 0u));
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
