// Validate native TU1.5 campaign scripted camera point configuration (16F150).
#include "native_tu15_frame_misc_harness.hpp"
#include "campaign/native_tu15_campaign_camera_set_scripted_camera_point.hpp"
#include <bit>

using namespace frame_misc_harness;
namespace owner = halo2::native_campaign_camera_set_scripted_camera_point_detail;

namespace original {
using namespace halo2::physics_world_runtime_detail;
static std::uint32_t canonical_branch(std::uint32_t p, SourcePhysicsContactImage) { return p; }
static void dispatch(WorldState &s, std::uint32_t target, std::uint32_t site, bool) {
    log_call(entry_hash(s, target));
    (void)s.pop();
    if (target == 0x120920u) {
        w(s.memory, s.observe, site, s.gp[2] + 0u, 4, std::bit_cast<std::uint32_t>(1.0f));
        w(s.memory, s.observe, site, s.gp[2] + 4u, 4, std::bit_cast<std::uint32_t>(0.25f));
        w(s.memory, s.observe, site, s.gp[2] + 8u, 4, std::bit_cast<std::uint32_t>(-0.5f));
        w(s.memory, s.observe, site, s.gp[1] + 0u, 4, std::bit_cast<std::uint32_t>(0.0f));
        w(s.memory, s.observe, site, s.gp[1] + 4u, 4, std::bit_cast<std::uint32_t>(0.5f));
        w(s.memory, s.observe, site, s.gp[1] + 8u, 4, std::bit_cast<std::uint32_t>(1.0f));
    } else if (target == 0x145070u || target == 0x157fe0u) {
        s.gp[4] += 4u;
    } else if (target == 0x145140u || target == 0x30bd0u) {
        s.gp[0] ^= target;
    }
}
static void run_16f550(WorldState &s) {
    log_call(entry_hash(s, 0x16f550u));
    (void)s.pop();
    for (std::uint32_t off = 0; off < 0x34u; off += 4u) {
        w(s.memory, s.observe, 0x16f550u, s.gp[0] + off, 4, std::bit_cast<std::uint32_t>(float(off) * 0.1f));
    }
}
static void run_1720e0(WorldState &s) {
    log_call(entry_hash(s, 0x1720e0u));
    (void)s.pop();
    s.gp[4] += 4u;
}
#include "body.inc"
#include "reference.inc"
} // namespace original

namespace {
Case author(std::mt19937 &rng, unsigned n) {
    Case c;
    auto &m = c.memory;
    const std::uint32_t stack = 0x20010800u + (rng() % 8u) * 4u;
    const std::uint32_t scen = 0x10010000u;
    const std::uint32_t pts = 0x10020000u;
    const std::uint32_t cam = 0x10030000u;
    const std::uint32_t gtime = 0x10040000u;
    for (std::uint32_t a = stack - 0x80u; a < stack + 0x40u; a += 4u) m.put(a, std::uint32_t(rng()));
    for (std::uint32_t off = 0; off < 0x80u; off += 4u) m.put(cam + off, 0u);
    m.put(0x4ecc20u, scen);
    m.put(scen + 0x1e8u, 4u);
    m.put(scen + 0x1ecu, pts);
    m.put(0x51df6cu, cam);
    m.put(0x51df54u, gtime);
    m.put(0x46a17cu, std::bit_cast<std::uint32_t>(1.0f / 30.0f));
    m.put(gtime + 2u, 30u, 2);
    m.put(0x16f33cu, 0x16f21bu);
    m.put(0x16f340u, 0x16f247u);
    m.put(0x16f344u, 0x16f265u);
    m.put(0x16f348u, 0x16f29cu);
    for (std::uint32_t i = 0; i < 4u; ++i) {
        const std::uint32_t p = pts + i * 0x40u;
        m.put(p + 2u, std::uint16_t(i), 2);
        m.put(p + 0x28u, std::bit_cast<std::uint32_t>(1.0f + float(i)));
        m.put(p + 0x2cu, std::bit_cast<std::uint32_t>(2.0f));
        m.put(p + 0x30u, std::bit_cast<std::uint32_t>(3.0f));
    }
    const unsigned sc = n % 7u;
    std::uint16_t idx = 0;
    std::uint32_t obj = 0x00010002u;
    if (sc == 0u) idx = 0xffffu;
    else if (sc == 1u) idx = 5u;
    else if (sc == 2u) { idx = 0u; obj = 0xffffffffu; }
    else if (sc == 3u) idx = 0u; // attached_mode_a
    else if (sc == 4u) idx = 1u; // world_space_point via jump table
    else if (sc == 5u) idx = 2u; // attached_mode_b
    else idx = 3u;               // attached_mode_c
    m.put(stack, 0x16f350u);
    m.put(stack + 4u, rng() % 60u);
    m.put(stack + 8u, obj);
    random_abi(rng, c, stack);
    c.abi.gp[2] = (c.abi.gp[2] & 0xffff0000u) | idx;
    return c;
}
bool native(WorldState &s) {
    return owner::bridge(s, [](auto &v) { original::native_frame_misc_reference_16f150(v); },
                         [](auto &v, std::uint32_t t, std::uint32_t site) {
                             if (t == 0x16f550u) original::run_16f550(v);
                             else if (t == 0x1720e0u) original::run_1720e0(v);
                             else original::dispatch(v, t, site, false);
                         },
                         [](std::uint32_t p, SourcePhysicsContactImage img) { return original::canonical_branch(p, img); });
}
} // namespace

int main(int argc, char **argv) try {
    const unsigned cases = argc > 1 ? unsigned(std::stoul(argv[1])) : 4000;
    const std::string mode = argc > 2 ? argv[2] : "";
    set_mode(mode, "HALO2_VERIFY_CAMPAIGN_CAMERA_SET_SCRIPTED_CAMERA_POINT");
    std::mt19937 rng(0x16f150u + (census_mode ? 1u : 0u) + (mode == "verify" ? 2u : 0u));
    Totals t;
    for (unsigned n = 0; n < cases; ++n) {
        if (!compare(n, author(rng, n), native, original::run_16f150, t)) return 1;
    }
    auto fc = author(rng, 3u);
    fc.memory.drop(0x10030000u);
    if (!compare(cases, fc, native, original::run_16f150, t)) return 1;
    if (!census_mode) check_refusals(author(rng, 3u), native);
    report(cases, t, owner::coverage().load(), unsigned(owner::branch_count), mode);
    return 0;
} catch (const std::exception &e) {
    std::fprintf(stderr, "%s\n", e.what());
    return 1;
}
