// Validate native TU1.5 campaign environment cosine_ease (137730).
#include "native_tu15_frame_misc_harness.hpp"
#include "campaign/native_tu15_campaign_environment_cosine_ease.hpp"
#include <bit>
#include <cstdio>
#include <cstdlib>
#include <random>
#include <string>

using namespace frame_misc_harness;
namespace owner = halo2::native_campaign_environment_cosine_ease_detail;
namespace logic = halo2::native_campaign_environment_cosine_ease;

namespace original {
using namespace halo2::physics_world_runtime_detail;
static std::uint32_t native_single_spill(long double x, std::uint16_t &status) {
    return halo2::native_tu15_x87::single_spill(x, status);
}
static long double native_fcos(long double x, std::uint16_t &status) {
    return halo2::native_tu15_x87::fcos(x, status);
}
#include "body.inc"
#include "reference.inc"
} // namespace original

namespace {
Case author(std::mt19937 &rng, unsigned n) {
    Case c;
    auto &m = c.memory;
    const std::uint32_t stack = 0x20010800u + (std::uint32_t(rng() % 16u) * 4u);
    m.put(stack - 4u, 0u);
    m.put(stack, 0x00123456u);
    random_abi(rng, c, stack);
    c.abi.x87_depth = std::uint32_t(rng() % 3u);
    const unsigned shape = n % 6u;
    std::mt19937_64 f(rng());
    float x = 0.5f;
    if (shape == 0u) x = -0.5f;
    else if (shape == 1u) x = 0.0f;
    else if (shape == 2u) x = 1.0f;
    else if (shape == 3u) x = 1.5f;
    else x = float(rng() % 1000u) / 1000.0f;
    c.abi.xmm[0][0] = (shape == 5u && n % 18u == 5u) ? special_float(f) : std::bit_cast<std::uint32_t>(x);
    m.put(logic::kOneFloatAddr, 0x3f800000u);
    m.put(logic::kPiFloatAddr, 0x40490fdbu);
    // Use slightly > 0.5 on shape==3 so 0.55 - 0.55*cos(pi) = 1.1 > 1.0 hits clamped_one!
    m.put(logic::kHalfFloatAddr, (shape == 3u) ? std::bit_cast<std::uint32_t>(0.55f) : 0x3f000000u);
    m.put(logic::kEpsilonFloatAddr, 0x38d1b717u);
    if (n % 23u == 22u) m.drop(logic::kOneFloatAddr);
    if (n % 29u == 28u) m.denied_write = stack - 4u;
    return c;
}
bool native(WorldState &s) { return owner::bridge(s, [](auto &v) { original::native_frame_misc_reference_137730(v); }); }
void reference(WorldState &s) { original::run_137730(s); }
} // namespace

int main(int argc, char **argv) try {
    const unsigned cases = argc > 1 ? unsigned(std::stoul(argv[1])) : 4000;
    const std::string mode = argc > 2 ? argv[2] : "";
    set_mode(mode, "HALO2_VERIFY_CAMPAIGN_ENVIRONMENT_COSINE_EASE");
    std::mt19937 rng(0x137730u + (census_mode ? 1u : 0u) + (mode == "verify" ? 2u : 0u));
    Totals t;
    for (unsigned n = 0; n < cases; ++n) if (!compare(n, author(rng, n), native, reference, t)) return 1;
    if (!census_mode) check_refusals(author(rng, 0u), native);
    report(cases, t, owner::coverage().load(), unsigned(owner::branch_count), mode);
    return 0;
} catch (const std::exception &e) { std::fprintf(stderr, "%s\n", e.what()); return 1; }
