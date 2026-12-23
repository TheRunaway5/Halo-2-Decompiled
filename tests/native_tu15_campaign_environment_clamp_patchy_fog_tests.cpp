// Validate native TU1.5 campaign environment clamp_patchy_fog (1336C0).
#include "native_tu15_frame_misc_harness.hpp"
#include "campaign/native_tu15_campaign_environment_clamp_patchy_fog.hpp"
#include <bit>
#include <cstdio>
#include <cstdlib>
#include <random>
#include <string>

using namespace frame_misc_harness;
namespace owner = halo2::native_campaign_environment_clamp_patchy_fog_detail;
namespace logic = halo2::native_campaign_environment_clamp_patchy_fog;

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
std::uint32_t rand_f32(std::mt19937 &rng, bool allow_special) {
    if (allow_special) { std::mt19937_64 f(rng()); return special_float(f); }
    return std::bit_cast<std::uint32_t>(float(int(rng() % 301) - 100) * 0.01f);
}
Case author(std::mt19937 &rng, unsigned n) {
    Case c;
    auto &m = c.memory;
    const std::uint32_t stack = 0x20010800u + (std::uint32_t(rng() % 16u) * 4u);
    fill_words(m, stack - 0x40u, 0x20u, rng);
    m.put(stack, 0x00123456u);
    random_abi(rng, c, stack);
    const std::uint32_t fog = 0x20020000u;
    const std::uint32_t def_col = 0x20022000u;
    const bool sp = (n % 23u == 0u);
    for (std::uint32_t k = 0; k < 0x40u; ++k) m.put(fog + k * 4u, rand_f32(rng, sp));
    fill_words(m, def_col, 8u, rng);
    c.abi.gp[1] = fog;
    m.put(logic::kMinEpsilonAddr, 0x38d1b717u);
    m.put(logic::kOneFloatAddr, 0x3f800000u);
    m.put(logic::kMaxClampThreshAddr, 0x3f7f0000u);
    m.put(logic::kDefaultColorPtrAddr, def_col);

    const unsigned shape = n % 7u;
    if (shape == 0u) {
        m.put(fog + 0x6cu, 0xffffffffu);
    } else if (shape == 1u) {
        m.put(fog + 0x6cu, 1u); m.put(fog + 0x8cu, 0u);
    } else if (shape == 2u) {
        m.put(fog + 0x6cu, 1u); m.put(fog + 0x8cu, 0x3f000000u); m.put(fog + 0x94u, 0u);
    } else if (shape == 3u) { // clamped_reset_default: active, but dmax <= 0 so dmin becomes 0!
        m.put(fog + 0x6cu, 1u); m.put(fog + 0x88u, 0xbf800000u); m.put(fog + 0x8cu, 0x3f000000u); m.put(fog + 0x94u, 0x40000000u);
    } else { // clamped_active
        m.put(fog + 0x6cu, 1u); m.put(fog + 0x88u, (shape == 4u) ? 0x3f800000u : 0x3f000000u);
        m.put(fog + 0x8cu, (shape == 5u) ? 0x3f7ff000u : 0x3e800000u);
        m.put(fog + 0x90u, 0x3f800000u); m.put(fog + 0x94u, (shape == 6u) ? 0x3f000000u : 0x40800000u);
    }
    if (n % 29u == 28u) m.drop(fog + 0x6cu);
    if (n % 31u == 30u) m.denied_write = fog + 0x8cu;
    return c;
}
bool native(WorldState &s) {
    return owner::bridge(s, [](auto &v) { original::native_frame_misc_reference_1336c0(v); });
}
void reference(WorldState &s) { original::run_1336c0(s); }
} // namespace

int main(int argc, char **argv) try {
    const unsigned cases = argc > 1 ? unsigned(std::stoul(argv[1])) : 4000;
    const std::string mode = argc > 2 ? argv[2] : "";
    set_mode(mode, "HALO2_VERIFY_CAMPAIGN_ENVIRONMENT_CLAMP_PATCHY_FOG");
    std::mt19937 rng(0x1336c0u + (census_mode ? 1u : 0u) + (mode == "verify" ? 2u : 0u));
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
