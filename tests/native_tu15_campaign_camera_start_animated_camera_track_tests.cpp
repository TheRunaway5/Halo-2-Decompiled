// Validate native TU1.5 campaign animated camera track startup (16EDD0).
#include "native_tu15_frame_misc_harness.hpp"
#include "campaign/native_tu15_campaign_camera_start_animated_camera_track.hpp"
#include <bit>

using namespace frame_misc_harness;
namespace owner = halo2::native_campaign_camera_start_animated_camera_track_detail;

namespace original {
using namespace halo2::physics_world_runtime_detail;
static void dispatch(WorldState &s, std::uint32_t target, std::uint32_t site, bool) {
    log_call(entry_hash(s, target));
    (void)s.pop();
    if (target == 0x1d3180u) {
        w(s.memory, s.observe, site, s.gp[0] + 0x68u, 4, 0x00010002u);
    } else if (target == 0x1d3380u) {
        s.gp[4] += 4u;
    } else if (target == 0x1e5360u) {
        const std::uint32_t out_id = r(s.memory, s.gp[4], 4);
        const std::uint32_t name_id = r(s.memory, s.gp[4] + 4u, 4);
        s.gp[4] += 8u;
        w(s.memory, s.observe, site, out_id, 4, (name_id == 0u) ? 0xffffffffu : 0x00030004u);
    } else if (target == 0x1e3150u) {
        const std::uint32_t anim_id = r(s.memory, s.gp[4], 4);
        s.gp[4] += 4u;
        s.gp[0] = (s.gp[2] == 0x10040000u && anim_id != 0u) ? 0x10050000u : 0u;
    } else if (target == 0xbcdf0u) {
        s.gp[4] += 4u;
        s.gp[0] = (s.gp[0] & 1u) ? 0u : 0x10060000u;
    } else if (target == 0x11e010u) {
        s.gp[0] = (s.gp[0] & 0xffffff00u) | ((s.gp[1] & 2u) ? 1u : 0u);
    } else if (target == 0x1d3350u) {
        s.gp[0] ^= 0x1d3350u;
    }
}
#include "body.inc"
#include "reference.inc"
} // namespace original

namespace {
Case author(std::mt19937 &rng, unsigned n) {
    Case c;
    auto &m = c.memory;
    const std::uint32_t stack = 0x20010800u + (rng() % 8u) * 4u;
    const std::uint32_t tags = 0x10010000u;
    const std::uint32_t cam = 0x10020000u;
    const std::uint32_t gtime = 0x10030000u;
    const std::uint32_t clip = 0x10050000u;
    for (std::uint32_t a = stack - 0x100u; a < stack + 0x40u; a += 4u) m.put(a, std::uint32_t(rng()));
    for (std::uint32_t off = 0; off < 0x80u; off += 4u) m.put(cam + off, 0u);
    m.put(0x4f0414u, tags);
    m.put(0x51df6cu, cam);
    m.put(0x51df54u, gtime);
    m.put(0x46a0d0u, std::bit_cast<std::uint32_t>(1.0f));
    m.put(0x46a17cu, std::bit_cast<std::uint32_t>(1.0f / 30.0f));
    const unsigned sc = n % 7u;
    m.put(tags + 2u * 16u + 8u, (sc == 2u) ? 0x10040004u : 0x10040000u);
    m.put(clip + 0x14u, std::uint16_t(10u + (rng() % 90u)), 2);
    m.put(gtime + 0x2u, 30u, 2);
    m.put(gtime + 0x8u, 100u + (rng() % 500u));
    m.put(stack, 0x16ef10u);
    std::uint32_t attach_obj = 0xffffffffu;
    if (sc == 4u) attach_obj = 0x1001u; // bcdf0 miss
    else if (sc == 5u) attach_obj = 0x1000u; // 11e010 false
    else if (sc == 6u) attach_obj = 0x1002u; // attached!
    m.put(stack + 4u, attach_obj);
    m.put(stack + 8u, rng() % 16u);
    random_abi(rng, c, stack);
    c.abi.gp[0] = (sc == 0u) ? 0xffffffffu : 0x00010002u;
    c.abi.gp[3] = (sc == 1u) ? 0u : 0x55aa1234u;
    return c;
}
bool native(WorldState &s) {
    return owner::bridge(s, [](auto &v) { original::native_frame_misc_reference_16edd0(v); },
                         [](auto &v, std::uint32_t t, std::uint32_t site) { original::dispatch(v, t, site, false); });
}
} // namespace

int main(int argc, char **argv) try {
    const unsigned cases = argc > 1 ? unsigned(std::stoul(argv[1])) : 4000;
    const std::string mode = argc > 2 ? argv[2] : "";
    set_mode(mode, "HALO2_VERIFY_CAMPAIGN_CAMERA_START_ANIMATED_CAMERA_TRACK");
    std::mt19937 rng(0x16edd0u + (census_mode ? 1u : 0u) + (mode == "verify" ? 2u : 0u));
    Totals t;
    for (unsigned n = 0; n < cases; ++n) {
        if (!compare(n, author(rng, n), native, original::run_16edd0, t)) return 1;
    }
    auto fc = author(rng, 6u);
    fc.memory.drop(0x10020000u);
    if (!compare(cases, fc, native, original::run_16edd0, t)) return 1;
    if (!census_mode) check_refusals(author(rng, 6u), native);
    report(cases, t, owner::coverage().load(), unsigned(owner::branch_count), mode);
    return 0;
} catch (const std::exception &e) {
    std::fprintf(stderr, "%s\n", e.what());
    return 1;
}
