// Validate native TU1.5 campaign camera collision distance bisection (174690).
#include "native_tu15_frame_misc_harness.hpp"
#include "campaign/native_tu15_campaign_camera_bisect_camera_collision_distance.hpp"
#include <bit>

using namespace frame_misc_harness;
namespace owner = halo2::native_campaign_camera_bisect_camera_collision_distance_detail;

namespace original {
using namespace halo2::physics_world_runtime_detail;
static void dispatch(WorldState &s, std::uint32_t target, std::uint32_t site, bool) {
    log_call(entry_hash(s, target));
    (void)s.pop();
    if (target == 0x11e600u) {
        w(s.memory, s.observe, site, s.gp[6] + 4u, 4, 0u);
    } else if (target == 0x16c620u) {
        const std::uint32_t delta_ptr = r(s.memory, s.gp[4] + 8u, 4);
        const std::uint32_t res_ptr = r(s.memory, s.gp[4] + 20u, 4);
        s.gp[4] += 24u;
        const float dx = std::bit_cast<float>(r(s.memory, delta_ptr, 4));
        const float dy = std::bit_cast<float>(r(s.memory, delta_ptr + 4u, 4));
        const float dz = std::bit_cast<float>(r(s.memory, delta_ptr + 8u, 4));
        const float mag = dx * dx + dy * dy + dz * dz;
        const std::uint32_t mode = r(s.memory, 0x10090000u, 4);
        bool hit = false;
        float t = 0.8f;
        if (mode == 1u) {
            hit = (dz > 0.1f);
            t = (site == 0x174933u) ? 0.5f : ((mag > 2.0f) ? 0.505f : 0.75f);
        } else if (mode == 2u) {
            hit = (dz < -0.1f);
            t = (site == 0x174933u) ? 0.4f : ((mag > 2.5f) ? 0.405f : 0.7f);
        }
        w(s.memory, s.observe, site, res_ptr + 4u, 4, std::bit_cast<std::uint32_t>(t));
        s.gp[0] = (s.gp[0] & 0xffffff00u) | (hit ? 1u : 0u);
    }
}
static void run_174b60(WorldState &s) {
    log_call(entry_hash(s, 0x174b60u));
    (void)s.pop();
    const std::uint32_t out_t = r(s.memory, s.gp[4], 4);
    s.gp[4] += 4u;
    w(s.memory, s.observe, 0x174b60u, out_t, 4, std::bit_cast<std::uint32_t>(0.9f));
    s.gp[0] = (s.gp[0] & 0xffffff00u) | 1u;
}
#include "body.inc"
#include "reference.inc"
} // namespace original

namespace {
Case author(std::mt19937 &rng, unsigned n) {
    Case c;
    auto &m = c.memory;
    const std::uint32_t stack = 0x20010800u + (rng() % 8u) * 4u;
    const std::uint32_t up = 0x10010000u;
    const std::uint32_t fwd = 0x10020000u;
    const std::uint32_t focus = 0x10030000u;
    const std::uint32_t dist = 0x10040000u;
    const std::uint32_t bsp = 0x10050000u;
    const std::uint32_t clusters = 0x10052000u;
    const std::uint32_t fog = 0x10054000u;
    for (std::uint32_t a = stack - 0x140u; a < stack + 0x40u; a += 4u) m.put(a, std::uint32_t(rng()));
    m.put(0x46a0d0u, std::bit_cast<std::uint32_t>(1.0f));
    m.put(0x46a0ccu, std::bit_cast<std::uint32_t>(0.5f));
    m.put(0x45f854u, std::bit_cast<std::uint32_t>(0.35f));
    m.put(0x46a178u, std::bit_cast<std::uint32_t>(0.02f));
    m.put(0x4ecc18u, bsp);
    m.put(bsp + 0xa0u, clusters);
    m.put(bsp + 0x68u, fog);
    const unsigned sc = n % 4u;
    m.put(clusters + 0x70u, sc == 3u ? 0x01u : (sc == 2u ? 0x80u : 0xffu), 1);
    m.put(fog + 2u, 1u, 2);
    m.put(fog + 4u, 0u);
    m.put(fog + 8u, 0u);
    m.put(fog + 12u, std::bit_cast<std::uint32_t>(1.0f));
    m.put(fog + 16u, std::bit_cast<std::uint32_t>(10.0f));
    m.put(0x10090000u, sc == 0u ? 0u : (sc == 2u ? 2u : 1u));
    m.put(up + 0u, 0u);
    m.put(up + 4u, 0u);
    m.put(up + 8u, std::bit_cast<std::uint32_t>(1.0f));
    m.put(fwd + 0u, std::bit_cast<std::uint32_t>(1.0f));
    m.put(fwd + 4u, 0u);
    m.put(fwd + 8u, 0u);
    m.put(focus + 0u, 0u);
    m.put(focus + 4u, 0u);
    m.put(focus + 8u, 0u);
    m.put(dist, std::bit_cast<std::uint32_t>(2.0f));
    m.put(stack, 0x174b60u);
    m.put(stack + 4u, focus);
    m.put(stack + 8u, dist);
    m.put(stack + 12u, std::bit_cast<std::uint32_t>(0.25f));
    random_abi(rng, c, stack);
    c.abi.gp[0] = up;
    c.abi.gp[1] = fwd;
    return c;
}
bool native(WorldState &s) {
    return owner::bridge(s, [](auto &v) { original::native_frame_misc_reference_174690(v); },
                         [](auto &v, std::uint32_t t, std::uint32_t site) {
                             if (t == 0x174b60u) original::run_174b60(v);
                             else original::dispatch(v, t, site, false);
                         });
}
} // namespace

int main(int argc, char **argv) try {
    const unsigned cases = argc > 1 ? unsigned(std::stoul(argv[1])) : 4000;
    const std::string mode = argc > 2 ? argv[2] : "";
    set_mode(mode, "HALO2_VERIFY_CAMPAIGN_CAMERA_BISECT_CAMERA_COLLISION_DISTANCE");
    std::mt19937 rng(0x174690u + (census_mode ? 1u : 0u) + (mode == "verify" ? 2u : 0u));
    Totals t;
    for (unsigned n = 0; n < cases; ++n) {
        if (!compare(n, author(rng, n), native, original::run_174690, t)) return 1;
    }
    auto fc = author(rng, 1u);
    fc.memory.drop(0x10040000u);
    if (!compare(cases, fc, native, original::run_174690, t)) return 1;
    if (!census_mode) check_refusals(author(rng, 1u), native);
    report(cases, t, owner::coverage().load(), unsigned(owner::branch_count), mode);
    return 0;
} catch (const std::exception &e) {
    std::fprintf(stderr, "%s\n", e.what());
    return 1;
}
