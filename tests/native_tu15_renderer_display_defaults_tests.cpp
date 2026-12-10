// Validate native TU1.5 renderer display defaults initializer (169D0) against
// its source body in source_renderer_request_tu15_generated.cpp.
#include "native_tu15_frame_misc_harness.hpp"
#include "rendering/renderer/native_tu15_renderer_display_defaults.hpp"

using namespace frame_misc_harness;
namespace owner = halo2::native_renderer_display_defaults_detail;

namespace original {
using namespace halo2::physics_world_runtime_detail;
static std::uint32_t selected(std::uint32_t p, SourcePhysicsContactImage) { return p; }
#include "body.inc"
#include "reference.inc"
} // namespace original

namespace {
Case author(std::mt19937 &rng, unsigned n) {
    Case c;
    auto &m = c.memory;
    const auto pick = [&](std::uint32_t k) { return std::uint32_t(rng() % k); };
    const unsigned shape = n % 8u;
    const auto stack = 0x20010200u + pick(32u) * 4u;
    for (std::uint32_t at = stack - 0x20u; at < stack + 0x20u; at += 4u)
        m.put(at, std::uint32_t(rng()));
    m.put(stack, 0x1257au);

    const std::uint16_t rate = (shape < 4u) ? 0u : static_cast<std::uint16_t>(1u + pick(120u));
    m.put(0x4922e0u, rate, 2);
    m.put(0x473574u, std::uint32_t(rng()));
    m.put(0x473578u, std::uint32_t(rng()));
    m.put(0x4922c0u, std::uint32_t(rng()));
    m.put(0x4922c4u, std::uint32_t(rng()));
    m.put(0x4922f4u, std::uint32_t(rng()));
    m.put(0x4922f8u, std::uint32_t(rng()));
    if (shape == 7u) {
        const std::uint32_t drops[]{0x4922e0u, 0x473574u, 0x473578u};
        m.drop(drops[pick(3u)]);
    }

    random_abi(rng, c, stack);
    return c;
}

bool native(WorldState &s) {
    return owner::bridge(s, [](auto &v) { original::native_frame_misc_reference_169d0(v); });
}
void reference(WorldState &s) { original::run_169d0(s); }
} // namespace

int main(int argc, char **argv) try {
    const unsigned cases = argc > 1 ? unsigned(std::stoul(argv[1])) : 4000;
    const std::string mode = argc > 2 ? argv[2] : "";
    set_mode(mode, "HALO2_VERIFY_RENDERER_DISPLAY_DEFAULTS");
    std::mt19937 rng(0x169d0u + (census_mode ? 1u : 0u) + (mode == "verify" ? 2u : 0u));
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
