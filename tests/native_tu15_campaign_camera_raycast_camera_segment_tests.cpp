// Validate native TU1.5 campaign camera collision segment raycast (174B60).
#include "native_tu15_frame_misc_harness.hpp"
#include "campaign/native_tu15_campaign_camera_raycast_camera_segment.hpp"
#include <bit>

using namespace frame_misc_harness;
namespace owner = halo2::native_campaign_camera_raycast_camera_segment_detail;

namespace original {
using namespace halo2::physics_world_runtime_detail;
static void dispatch(WorldState &s, std::uint32_t target, std::uint32_t site, bool) {
    log_call(entry_hash(s, target));
    (void)s.pop();
    const std::uint32_t mask = r(s.memory, s.gp[4], 4);
    const std::uint32_t delta_ptr = r(s.memory, s.gp[4] + 8u, 4);
    const std::uint32_t result_ptr = r(s.memory, s.gp[4] + 20u, 4);
    s.gp[4] += 24u;
    const float dx = std::bit_cast<float>(r(s.memory, delta_ptr, 4));
    const bool hit = dx > 0.0f;
    w(s.memory, s.observe, site, result_ptr + 4u, 4, std::bit_cast<std::uint32_t>(hit ? 0.375f : 1.0f));
    s.gp[0] = (s.gp[0] & 0xffffff00u) | (hit ? 1u : 0u);
    s.gp[1] ^= mask;
}
#include "body.inc"
#include "reference.inc"
} // namespace original

namespace {
Case author(std::mt19937 &rng, unsigned n) {
    Case c;
    auto &m = c.memory;
    const std::uint32_t stack = 0x20010800u + (rng() % 8u) * 4u;
    const std::uint32_t start = 0x10010000u;
    const std::uint32_t end = 0x10020000u;
    const std::uint32_t out_t = 0x10030000u;
    for (std::uint32_t a = stack - 0x100u; a < stack + 0x40u; a += 4u) m.put(a, std::uint32_t(rng()));
    const unsigned sc = n % 4u;
    const bool want_hit = (sc >= 2u);
    m.put(start + 0u, std::bit_cast<std::uint32_t>(1.0f));
    m.put(start + 4u, std::bit_cast<std::uint32_t>(float(int(rng() % 20u) - 10)));
    m.put(start + 8u, std::bit_cast<std::uint32_t>(float(int(rng() % 20u) - 10)));
    m.put(end + 0u, std::bit_cast<std::uint32_t>(want_hit ? 3.5f : -2.5f));
    m.put(end + 4u, std::bit_cast<std::uint32_t>(float(int(rng() % 20u) - 10)));
    m.put(end + 8u, std::bit_cast<std::uint32_t>(float(int(rng() % 20u) - 10)));
    m.put(out_t, 0x3f800000u);
    m.put(stack, 0x174bf0u);
    m.put(stack + 4u, out_t);
    random_abi(rng, c, stack);
    c.abi.gp[0] = start;
    c.abi.gp[6] = end;
    c.abi.gp[2] = (c.abi.gp[2] & 0xffffff00u) | ((sc & 1u) ? 1u : 0u);
    return c;
}
bool native(WorldState &s) {
    return owner::bridge(s, [](auto &v) { original::native_frame_misc_reference_174b60(v); },
                         [](auto &v, std::uint32_t t, std::uint32_t site) { original::dispatch(v, t, site, false); });
}
} // namespace

int main(int argc, char **argv) try {
    const unsigned cases = argc > 1 ? unsigned(std::stoul(argv[1])) : 4000;
    const std::string mode = argc > 2 ? argv[2] : "";
    set_mode(mode, "HALO2_VERIFY_CAMPAIGN_CAMERA_RAYCAST_CAMERA_SEGMENT");
    std::mt19937 rng(0x174b60u + (census_mode ? 1u : 0u) + (mode == "verify" ? 2u : 0u));
    Totals t;
    for (unsigned n = 0; n < cases; ++n) {
        if (!compare(n, author(rng, n), native, original::run_174b60, t)) return 1;
    }
    auto fc = author(rng, 2u);
    fc.memory.drop(0x10030000u);
    if (!compare(cases, fc, native, original::run_174b60, t)) return 1;
    if (!census_mode) check_refusals(author(rng, 2u), native);
    report(cases, t, owner::coverage().load(), unsigned(owner::branch_count), mode);
    return 0;
} catch (const std::exception &e) {
    std::fprintf(stderr, "%s\n", e.what());
    return 1;
}
