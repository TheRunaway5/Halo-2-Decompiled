// Validate native TU1.5 ARGB float-to-byte color packer (134A50).
#include "native_tu15_frame_misc_harness.hpp"
#include "rendering/effects/native_tu15_color_argb_pack_float.hpp"

using namespace frame_misc_harness;
namespace owner = halo2::native_color_argb_pack_float_detail;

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
    const unsigned shape = n % 5u;
    const auto stack = 0x20010400u + pick(32u) * 4u;
    for (std::uint32_t at = stack - 0x40u; at < stack + 0x20u; at += 4u)
        m.put(at, std::uint32_t(rng()));

    constexpr std::uint32_t rgb = 0x10010000u;
    const float a = float(pick(101u)) * 0.01f;
    const float r_v = float(pick(101u)) * 0.01f;
    const float g_v = float(pick(101u)) * 0.01f;
    const float b_v = float(pick(101u)) * 0.01f;

    m.put(stack, 0x134ac6u);
    m.put(stack + 4u, std::bit_cast<std::uint32_t>(a));
    m.put(stack + 8u, rgb);
    m.put(0x46a148u, std::bit_cast<std::uint32_t>(255.0f));
    m.put(rgb + 0x0u, std::bit_cast<std::uint32_t>(r_v));
    m.put(rgb + 0x4u, std::bit_cast<std::uint32_t>(g_v));
    m.put(rgb + 0x8u, std::bit_cast<std::uint32_t>(b_v));

    if (shape == 3u) m.drop(0x46a148u);
    else if (shape == 4u) m.drop(rgb);

    random_abi(rng, c, stack);
    return c;
}

bool native(WorldState &s) {
    return owner::bridge(s, [](auto &v) { original::native_frame_misc_reference_134a50(v); });
}
void reference(WorldState &s) { original::run_134a50(s); }
} // namespace

int main(int argc, char **argv) try {
    const unsigned cases = argc > 1 ? unsigned(std::stoul(argv[1])) : 4000;
    const std::string mode = argc > 2 ? argv[2] : "";
    set_mode(mode, "HALO2_VERIFY_COLOR_ARGB_PACK_FLOAT");
    std::mt19937 rng(0x134a50u + (census_mode ? 1u : 0u) + (mode == "verify" ? 2u : 0u));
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
