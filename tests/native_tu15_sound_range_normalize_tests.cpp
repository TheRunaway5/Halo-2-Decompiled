// Validate native TU1.5 clamped scalar range normalizer (12DB00) against
// its source bodies in source_loop_combined_routing_tu15_generated.cpp and
// source_campaign_audio_tu15_generated.cpp.
#include "audio/native_tu15_sound_range_normalize.hpp"
#include "native_tu15_frame_misc_harness.hpp"
#include <bit>

using namespace frame_misc_harness;
namespace owner = halo2::native_sound_range_normalize_detail;

namespace original {
using namespace halo2::physics_world_runtime_detail;
static std::uint32_t selected(std::uint32_t p, SourcePhysicsContactImage) { return p; }
#include "body.inc"
#include "reference.inc"
} // namespace original

namespace {
std::uint32_t fbits(float v) { return std::bit_cast<std::uint32_t>(v); }

Case author(std::mt19937 &rng, unsigned n) {
    Case c;
    auto &m = c.memory;
    const auto pick = [&](std::uint32_t k) { return std::uint32_t(rng() % k); };
    const unsigned shape = n % 8u;
    const auto stack = 0x20010200u + pick(32u) * 4u;
    for (std::uint32_t at = stack - 0x40u; at < stack + 0x40u; at += 4u)
        m.put(at, std::uint32_t(rng()));
    m.put(stack + 0u, 0x2b94a2u);
    m.put(0x46a0ecu, fbits(0.0001f));
    m.put(0x46a0d0u, fbits(1.0f));

    float lo = -64.0f, hi = 0.0f, val = -32.0f;
    std::uint8_t cl = 1u;

    switch (shape) {
    case 0: // normalized_in_range
        lo = -64.0f; hi = 0.0f; val = -10.0f - float(pick(40u));
        break;
    case 1: // clamped_zero (val < lo)
        lo = -64.0f; hi = 0.0f; val = -80.0f - float(pick(20u));
        break;
    case 2: // clamped_one (val > hi)
        lo = -64.0f; hi = 0.0f; val = 5.0f + float(pick(20u));
        break;
    case 3: // degenerate_zero (lo == hi, (lo > val) == cl)
        lo = 2.0f; hi = 2.0f;
        if (n & 8u) { val = 1.0f; cl = 1u; } else { val = 3.0f; cl = 0u; }
        break;
    case 4: // degenerate_one (lo == hi, (lo > val) != cl)
        lo = 2.0f; hi = 2.0f;
        if (n & 8u) { val = 1.0f; cl = 0u; } else { val = 3.0f; cl = 1u; }
        break;
    case 5: // reversed range (lo > hi)
        lo = 10.0f; hi = 0.0f; val = float(pick(15u)) - 2.0f;
        break;
    case 6: // NaN input
        lo = -64.0f; hi = 0.0f; val = std::bit_cast<float>(0x7fc00123u);
        break;
    default: // fault injection
        m.drop((n & 8u) ? (stack + 4u) : 0x46a0ecu);
        break;
    }

    if (shape != 7u || !(n & 8u)) m.put(stack + 4u, fbits(lo));
    m.put(stack + 8u, fbits(hi));
    m.put(stack + 12u, fbits(val));

    random_abi(rng, c, stack);
    c.abi.gp[1] = (c.abi.gp[1] & 0xffffff00u) | cl;
    if (c.abi.x87_depth > 5u && shape != 7u) c.abi.x87_depth = 0u;
    return c;
}

bool native(WorldState &s) {
    return owner::bridge(s, [](auto &v) { original::native_frame_misc_reference_12db00(v); });
}
void reference(WorldState &s) { original::run_12db00(s); }
} // namespace

int main(int argc, char **argv) try {
    const unsigned cases = argc > 1 ? unsigned(std::stoul(argv[1])) : 4000;
    const std::string mode = argc > 2 ? argv[2] : "";
    set_mode(mode, "HALO2_VERIFY_SOUND_RANGE_NORMALIZE");
    std::mt19937 rng(0x12db00u + (census_mode ? 1u : 0u) + (mode == "verify" ? 2u : 0u));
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
