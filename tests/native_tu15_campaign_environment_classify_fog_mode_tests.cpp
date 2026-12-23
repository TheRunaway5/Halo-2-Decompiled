// Validate native TU1.5 campaign environment classify_fog_mode (1338F0).
#include "native_tu15_frame_misc_harness.hpp"
#include "campaign/native_tu15_campaign_environment_classify_fog_mode.hpp"
#include <bit>
#include <cstdio>
#include <cstdlib>
#include <random>
#include <string>

using namespace frame_misc_harness;
namespace owner = halo2::native_campaign_environment_classify_fog_mode_detail;
namespace logic = halo2::native_campaign_environment_classify_fog_mode;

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
    const bool sp = (n % 23u == 0u);
    for (std::uint32_t k = 0; k < 0x50u; ++k) m.put(fog + k * 4u, rand_f32(rng, sp));
    c.abi.gp[1] = fog;
    m.put(logic::kOneFloatConstAddr, 0x3f800000u);

    const unsigned shape = n % 12u;
    if (shape == 0u) { // none_active
        m.put(fog + 0xacu, 0u); m.put(fog + 0x28u, 0u); m.put(fog + 0x40u, 0u); m.put(fog + 0x58u, 0u);
    } else if (shape == 1u) { // atmospheric_only via atm0
        m.put(fog + 0xacu, 0u); m.put(fog + 0x28u, 0x3f000000u); m.put(fog + 0x40u, 0u); m.put(fog + 0x58u, 0u);
    } else if (shape == 2u) { // atmospheric_only via atm1
        m.put(fog + 0xacu, 0u); m.put(fog + 0x28u, 0u); m.put(fog + 0x40u, 0x3f000000u); m.put(fog + 0x58u, 0u);
    } else if (shape == 3u) { // sky_only
        m.put(fog + 0xacu, 0u); m.put(fog + 0x28u, 0u); m.put(fog + 0x40u, 0u); m.put(fog + 0x58u, 0x3f000000u);
    } else if (shape == 4u) { // planar_direct (depth != 1)
        m.put(fog + 0xacu, 0x3f000000u); m.put(fog + 0x10cu, 0x3f000000u); m.put(fog + 0x118u, 0u);
    } else if (shape == 5u) { // planar_direct (trans != 0)
        m.put(fog + 0xacu, 0x3f000000u); m.put(fog + 0x10cu, 0x3f800000u); m.put(fog + 0x118u, 0x3f000000u);
    } else if (shape == 6u) { // promoted_primary (atm0 == 0)
        m.put(fog + 0xacu, 0x3f000000u); m.put(fog + 0x10cu, 0x3f800000u); m.put(fog + 0x118u, 0u);
        m.put(fog + 0x28u, 0u);
    } else if (shape == 7u) { // promoted_secondary (atm1 == 0)
        m.put(fog + 0xacu, 0x3f000000u); m.put(fog + 0x10cu, 0x3f800000u); m.put(fog + 0x118u, 0u);
        m.put(fog + 0x28u, 0x3f000000u); m.put(fog + 0x40u, 0u);
    } else if (shape == 8u) { // planar_direct (planar_dens != 1)
        m.put(fog + 0xacu, 0x3f000000u); m.put(fog + 0x10cu, 0x3f800000u); m.put(fog + 0x118u, 0u);
        m.put(fog + 0x28u, 0x3f000000u); m.put(fog + 0x40u, 0x3f000000u);
    } else if (shape == 9u) { // promoted_primary via distance cmp
        m.put(fog + 0xacu, 0x3f800000u); m.put(fog + 0x10cu, 0x3f800000u); m.put(fog + 0x118u, 0u);
        m.put(fog + 0x28u, 0x3f000000u); m.put(fog + 0x40u, 0x3f000000u);
        m.put(fog + 0xb0u, 0x40000000u); m.put(fog + 0xb4u, 0x3f800000u); m.put(fog + 0x2cu, 0x40800000u);
    } else if (shape == 10u) { // promoted_secondary via distance cmp
        m.put(fog + 0xacu, 0x3f800000u); m.put(fog + 0x10cu, 0x3f800000u); m.put(fog + 0x118u, 0u);
        m.put(fog + 0x28u, 0x3f000000u); m.put(fog + 0x40u, 0x3f000000u);
        m.put(fog + 0xb0u, 0x3f800000u); m.put(fog + 0xb4u, 0x40000000u); m.put(fog + 0x2cu, 0x3f000000u); m.put(fog + 0x44u, 0x40800000u);
    } else { // planar_direct via distance cmp both closer
        m.put(fog + 0xacu, 0x3f800000u); m.put(fog + 0x10cu, 0x3f800000u); m.put(fog + 0x118u, 0u);
        m.put(fog + 0x28u, 0x3f000000u); m.put(fog + 0x40u, 0x3f000000u);
        m.put(fog + 0xb0u, 0x40800000u); m.put(fog + 0xb4u, 0x40800000u); m.put(fog + 0x2cu, 0x3f000000u); m.put(fog + 0x44u, 0x3f000000u);
    }
    if (n % 29u == 28u) m.drop(fog + 0xacu);
    if (n % 31u == 30u && (shape == 6u || shape == 7u)) m.denied_write = fog + 0xacu;
    return c;
}
bool native(WorldState &s) {
    return owner::bridge(s, [](auto &v) { original::native_frame_misc_reference_1338f0(v); });
}
void reference(WorldState &s) { original::run_1338f0(s); }
} // namespace

int main(int argc, char **argv) try {
    const unsigned cases = argc > 1 ? unsigned(std::stoul(argv[1])) : 4000;
    const std::string mode = argc > 2 ? argv[2] : "";
    set_mode(mode, "HALO2_VERIFY_CAMPAIGN_ENVIRONMENT_CLASSIFY_FOG_MODE");
    std::mt19937 rng(0x1338f0u + (census_mode ? 1u : 0u) + (mode == "verify" ? 2u : 0u));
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
