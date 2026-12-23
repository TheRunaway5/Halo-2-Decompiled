// Validate native TU1.5 campaign scripted camera FOV transition setup (16F5A0).
#include "native_tu15_frame_misc_harness.hpp"
#include "campaign/native_tu15_campaign_camera_set_scripted_camera_fov.hpp"
#include <bit>

using namespace frame_misc_harness;
namespace owner = halo2::native_campaign_camera_set_scripted_camera_fov_detail;

namespace original {
using namespace halo2::physics_world_runtime_detail;
#include "body.inc"
#include "reference.inc"
} // namespace original

namespace {
Case author(std::mt19937 &rng, unsigned n) {
    Case c;
    auto &m = c.memory;
    const std::uint32_t stack = 0x20010800u + (rng() % 8u) * 4u;
    const std::uint32_t cam = 0x10010000u;
    const std::uint32_t cin = 0x10020000u;
    for (std::uint32_t a = stack - 0x40u; a < stack + 0x40u; a += 4u) m.put(a, std::uint32_t(rng()));
    m.put(0x51df6cu, cam);
    m.put(0x55d6e4u, std::bit_cast<std::uint32_t>(1.2217305f)); // 70 deg
    m.put(0x55d6e8u, std::bit_cast<std::uint32_t>(0.017453292f)); // 1 deg
    m.put(0x55d6ecu, std::bit_cast<std::uint32_t>(2.6179938f)); // 150 deg
    m.put(0x46a0d0u, std::bit_cast<std::uint32_t>(1.0f));
    m.put(0x46a17cu, std::bit_cast<std::uint32_t>(1.0f / 30.0f));
    m.put(0x46a164u, std::bit_cast<std::uint32_t>(0.017453292f));
    const unsigned sc = n % 8u;
    m.put(0x51df50u, sc == 0u ? 0u : cin);
    m.put(cin + 5u, sc == 1u ? 0u : 1u, 1);
    m.put(cam + 0x4u, std::bit_cast<std::uint32_t>(sc == 2u ? 2.0f : (sc == 3u ? -0.5f : 0.4f)));
    m.put(cam + 0x8u, std::bit_cast<std::uint32_t>(sc == 4u ? 0.2f : 1.0f));
    m.put(cam + 0xcu, std::bit_cast<std::uint32_t>(sc == 0u ? 0.0f : 1.0f));
    m.put(cam + 0x10u, std::bit_cast<std::uint32_t>(sc == 1u ? 0.0f : 1.4f));
    float deg = 65.0f;
    if (sc == 5u) deg = 0.0f;
    else if (sc == 6u) deg = 200.0f;
    else if (sc == 7u) deg = std::bit_cast<float>(0x7fc00000u);
    m.put(stack, 0x16f6a0u);
    m.put(stack + 4u, std::bit_cast<std::uint32_t>(deg));
    m.put(stack + 8u, std::uint32_t(rng() % 120u));
    random_abi(rng, c, stack);
    return c;
}
bool native(WorldState &s) {
    return owner::bridge(s, [](auto &v) { original::native_frame_misc_reference_16f5a0(v); });
}
} // namespace

int main(int argc, char **argv) try {
    const unsigned cases = argc > 1 ? unsigned(std::stoul(argv[1])) : 4000;
    const std::string mode = argc > 2 ? argv[2] : "";
    set_mode(mode, "HALO2_VERIFY_CAMPAIGN_CAMERA_SET_SCRIPTED_CAMERA_FOV");
    std::mt19937 rng(0x16f5a0u + (census_mode ? 1u : 0u) + (mode == "verify" ? 2u : 0u));
    Totals t;
    for (unsigned n = 0; n < cases; ++n) {
        if (!compare(n, author(rng, n), native, original::run_16f5a0, t)) return 1;
    }
    auto fc = author(rng, 2u);
    fc.memory.drop(0x10010000u);
    if (!compare(cases, fc, native, original::run_16f5a0, t)) return 1;
    if (!census_mode) check_refusals(author(rng, 2u), native);
    report(cases, t, owner::coverage().load(), unsigned(owner::branch_count), mode);
    return 0;
} catch (const std::exception &e) {
    std::fprintf(stderr, "%s\n", e.what());
    return 1;
}
