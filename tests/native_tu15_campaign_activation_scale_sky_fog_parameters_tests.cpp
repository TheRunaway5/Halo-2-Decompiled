// Validate native TU1.5 campaign activation sky fog parameter scaling (219300).
#include "native_tu15_frame_misc_harness.hpp"
#include "campaign/native_tu15_campaign_activation_scale_sky_fog_parameters.hpp"
#include <bit>

using namespace frame_misc_harness;
namespace owner = halo2::native_campaign_activation_scale_sky_fog_parameters_detail;

namespace original {
using namespace halo2::physics_world_runtime_detail;
#include "body.inc"
#include "reference.inc"
} // namespace original

namespace {
Case author(std::mt19937 &rng, std::mt19937_64 &frng, unsigned) {
    Case c;
    auto &m = c.memory;
    const std::uint32_t stack = 0x20010800u + (rng() % 16u) * 4u;
    const std::uint32_t fog = 0x10060000u + (rng() % 16u) * 4u;
    for (std::uint32_t a = stack - 0x20u; a < stack + 0x20u; a += 4u) m.put(a, std::uint32_t(rng()));
    m.put(0x52be68u, fog);
    m.put(0x46a2fcu, std::bit_cast<std::uint32_t>(special_float(frng)));
    m.put(fog + 4u, std::bit_cast<std::uint32_t>(special_float(frng)));
    m.put(fog + 8u, std::bit_cast<std::uint32_t>(special_float(frng)));
    m.put(0x505e84u, std::uint32_t(rng()));
    m.put(0x505e88u, std::uint32_t(rng()));
    m.put(stack, 0x219340u);
    random_abi(rng, c, stack);
    return c;
}
bool native(WorldState &s) {
    return owner::bridge(s, [](auto &v) { original::native_frame_misc_reference_219300(v); });
}
} // namespace

int main(int argc, char **argv) try {
    const unsigned cases = argc > 1 ? unsigned(std::stoul(argv[1])) : 4000;
    const std::string mode = argc > 2 ? argv[2] : "";
    set_mode(mode, "HALO2_VERIFY_CAMPAIGN_ACTIVATION_SCALE_SKY_FOG_PARAMETERS");
    const std::uint32_t seed = 0x219300u + (census_mode ? 1u : 0u) + (mode == "verify" ? 2u : 0u);
    std::mt19937 rng(seed);
    std::mt19937_64 frng(seed ^ 0x9e3779b97f4a7c15ull);
    Totals t;
    for (unsigned n = 0; n < cases; ++n) {
        if (!compare(n, author(rng, frng, n), native, original::run_219300, t)) return 1;
    }
    auto fc = author(rng, frng, 0u);
    fc.memory.drop(0x46a2fcu);
    if (!compare(cases, fc, native, original::run_219300, t)) return 1;
    if (!census_mode) check_refusals(author(rng, frng, 0u), native);
    report(cases, t, owner::coverage().load(), unsigned(owner::branch_count), mode);
    return 0;
} catch (const std::exception &e) {
    std::fprintf(stderr, "%s\n", e.what());
    return 1;
}
