// Validate native TU1.5 campaign environment blend_fog_layers (1330E0).
#include "native_tu15_frame_misc_harness.hpp"
#include "campaign/native_tu15_campaign_environment_blend_fog_layers.hpp"
#include <bit>
#include <cstdio>
#include <cstdlib>
#include <random>
#include <string>

using namespace frame_misc_harness;
namespace owner = halo2::native_campaign_environment_blend_fog_layers_detail;
namespace logic = halo2::native_campaign_environment_blend_fog_layers;

namespace original {
using namespace halo2::physics_world_runtime_detail;
static constexpr std::uint32_t selected(std::uint32_t v, halo2::SourcePhysicsContactImage) { return v; }
static void dispatch(WorldState &s, std::uint32_t target, std::uint32_t site, bool) {
    log_call(mix(entry_hash(s, target), site));
    if (policy == 3u) throw std::runtime_error("Cluster plane check fault");
    s.pop();
    s.gp[0] = (policy == 0u) ? 0u : 1u;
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
    fill_words(m, stack - 0x40u, 0x20u, rng);
    m.put(stack, 0x00123456u);
    random_abi(rng, c, stack);
    const std::uint32_t fog = 0x20020000u;
    const std::uint32_t pos = 0x20022000u;
    const std::uint32_t tags = 0x20023000u;
    const std::uint32_t tdef = 0x20024000u;
    const std::uint32_t ovblk = 0x20025000u;
    const bool sp = (n % 23u == 0u);
    for (std::uint32_t k = 0; k < 0x50u; ++k) m.put(fog + k * 4u, rand_f32(rng, sp));
    for (std::uint32_t k = 0; k < 4u; ++k) m.put(pos + k * 4u, rand_f32(rng, sp));
    fill_words(m, tags, 0x40u, rng);
    fill_words(m, tdef, 0x20u, rng);
    for (std::uint32_t k = 0; k < 0x20u; ++k) m.put(ovblk + k * 4u, rand_f32(rng, sp));

    const unsigned shape = n % 10u;
    c.abi.gp[0] = pos;
    c.abi.gp[1] = (shape == 1u || shape == 2u) ? 1u : 0u; // inside flag in cl
    c.abi.gp[6] = fog;
    c.policy = (shape == 9u && n % 19u == 18u) ? 3u : ((shape == 5u) ? 0u : 1u);
    m.put(stack + 4u, 2u); // cluster index

    m.put(logic::kMinEpsAddr, 0x38d1b717u);
    m.put(logic::kMaxClampThreshAddr, 0x3f7f0000u);
    m.put(logic::kOneFloatAddr, 0x3f800000u);
    m.put(logic::kTagInstancesPtrAddr, tags);
    m.put(logic::kDefaultTransHiAddr, 0x41200000u);
    m.put(logic::kDefaultTransLoAddr, 0x3f800000u);

    m.put(tags + 1u * 16u + 8u, tdef);
    m.put(tdef + 0x30u, (shape == 2u || shape == 4u) ? 1u : 0u);
    m.put(tdef + 0x34u, ovblk);
    m.put(ovblk + 0x28u, 0x3e800000u);
    m.put(ovblk + 0x30u, 0x00020002u);

    m.put(fog + 0x6cu, (shape == 2u) ? 0xffffffffu : 0x00010002u);
    m.put(fog + 0x9cu, (shape == 3u) ? 0xffffffffu : 0x00010001u);
    m.put(fog + 0xacu, (shape == 0u) ? 0u : 0x3f000000u);
    m.put(fog + 0xb0u, 0x40000000u);
    m.put(fog + 0xb4u, 0x40800000u);
    m.put(fog + 0xc0u, (shape % 2u), 1);
    if (shape == 5u || shape == 6u || shape == 9u) {
        // Force signed_dist < 0 so 0x171070 is called (planar_outside_occluded when policy==0)!
        m.put(fog + 0xf4u, 0x00000000u); m.put(fog + 0xf8u, 0x00000000u); m.put(fog + 0xfcu, 0x3f800000u);
        m.put(fog + 0x100u, 0x41200000u); // plane_d = 10
        m.put(pos + 8u, 0x40000000u); // pos.z = 2 -> signed_dist = -8 < 0
    }
    if (shape == 7u) { m.put(fog + 0x28u, 0u); m.put(fog + 0x40u, 0u); }
    if (shape == 8u) { m.put(fog + 0x10cu, 0u); }

    if (n % 29u == 28u) m.drop(fog + 0xacu);
    if (n % 31u == 30u) m.denied_write = fog + 0x68u;
    return c;
}
bool native(WorldState &s) {
    return owner::bridge(s, [](auto &v) { original::native_frame_misc_reference_1330e0(v); },
        [](auto &v, std::uint32_t t, std::uint32_t site) { original::dispatch(v, t, site, false); });
}
void reference(WorldState &s) { original::run_1330e0(s); }
} // namespace

int main(int argc, char **argv) try {
    const unsigned cases = argc > 1 ? unsigned(std::stoul(argv[1])) : 4000;
    const std::string mode = argc > 2 ? argv[2] : "";
    set_mode(mode, "HALO2_VERIFY_CAMPAIGN_ENVIRONMENT_BLEND_FOG_LAYERS");
    std::mt19937 rng(0x1330e0u + (census_mode ? 1u : 0u) + (mode == "verify" ? 2u : 0u));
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
