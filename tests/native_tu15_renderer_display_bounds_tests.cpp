// Validate native TU1.5 renderer display bounds initializer (16A10) against
// its source body in source_renderer_request_tu15_generated.cpp.
#include "native_tu15_frame_misc_harness.hpp"
#include "rendering/renderer/native_tu15_renderer_display_bounds.hpp"
#include <bit>

using namespace frame_misc_harness;
namespace owner = halo2::native_renderer_display_bounds_detail;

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
    for (std::uint32_t at = stack - 0x20u; at < stack + 0x20u; at += 4u)
        m.put(at, std::uint32_t(rng()));
    m.put(stack, 0x12591u);

    std::mt19937_64 fp_rng(rng());
    m.put(0x46a290u, (shape == 6u) ? special_float(fp_rng) : fbits(640.0f));
    m.put(0x46a28cu, (shape == 6u) ? special_float(fp_rng) : fbits(480.0f));
    for (std::uint32_t at = 0x4922aau; at < 0x4922bcu; at += 2u)
        m.put(at, static_cast<std::uint16_t>(rng() & 0xffffu), 2);
    if (shape == 7u) {
        m.drop(pick(2u) ? 0x46a290u : 0x46a28cu);
    }

    random_abi(rng, c, stack);
    c.abi.gp[1] = 0x24u + pick(16u);
    c.abi.gp[2] = 0x30u + pick(16u);
    const std::uint32_t scale = (shape == 5u) ? special_float(fp_rng) : fbits(0.5f + float(pick(40u)) * 0.1f);
    c.abi.xmm[0][0] = scale;
    return c;
}

bool native(WorldState &s) {
    return owner::bridge(s, [](auto &v) { original::native_frame_misc_reference_16a10(v); });
}
void reference(WorldState &s) { original::run_16a10(s); }
} // namespace

int main(int argc, char **argv) try {
    const unsigned cases = argc > 1 ? unsigned(std::stoul(argv[1])) : 4000;
    const std::string mode = argc > 2 ? argv[2] : "";
    set_mode(mode, "HALO2_VERIFY_RENDERER_DISPLAY_BOUNDS");
    std::mt19937 rng(0x16a10u + (census_mode ? 1u : 0u) + (mode == "verify" ? 2u : 0u));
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
