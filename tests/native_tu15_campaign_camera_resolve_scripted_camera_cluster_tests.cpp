// Validate native TU1.5 campaign scripted camera BSP cluster resolution (16FD40).
#include "native_tu15_frame_misc_harness.hpp"
#include "campaign/native_tu15_campaign_camera_resolve_scripted_camera_cluster.hpp"

using namespace frame_misc_harness;
namespace owner = halo2::native_campaign_camera_resolve_scripted_camera_cluster_detail;

namespace original {
using namespace halo2::physics_world_runtime_detail;
static std::uint32_t canonical_branch(std::uint32_t p, SourcePhysicsContactImage) { return p; }
static void dispatch(WorldState &s, std::uint32_t target, std::uint32_t site, bool) {
    log_call(entry_hash(s, target));
    (void)s.pop();
    if (target == 0x244f80u) {
        const std::uint32_t p0 = r(s.memory, s.gp[4], 4);
        const std::uint32_t p1 = r(s.memory, s.gp[4] + 4u, 4);
        s.gp[4] += 8u;
        w(s.memory, s.observe, site, p0, 4, s.gp[1] ^ 0x1111u);
        w(s.memory, s.observe, site, p1, 4, s.gp[1] ^ 0x2222u);
    } else if (target == 0x14cdb0u) {
        const std::uint32_t v = r(s.memory, s.gp[2], 4);
        s.gp[0] = (v == 0xffffffffu) ? 0xffffffffu : (v & 7u);
    }
}
static void run_16fe00(WorldState &s) {
    log_call(entry_hash(s, 0x16fe00u));
    (void)s.pop();
    const std::uint32_t dst = r(s.memory, s.gp[4], 4);
    const std::uint32_t out_t = r(s.memory, s.gp[4] + 4u, 4);
    s.gp[4] += 8u;
    const std::uint32_t cam = r(s.memory, 0x51df6cu, 4);
    const std::uint32_t flag = r(s.memory, cam + 0x10u, 4);
    w(s.memory, s.observe, 0x16fe00u, out_t, 4, flag);
    w(s.memory, s.observe, 0x16fe00u, dst + 0x28u, 4, flag);
    s.gp[0] = (s.gp[0] & 0xffffff00u) | (flag ? 1u : 0u);
}
static void run_16f110(WorldState &s) {
    log_call(entry_hash(s, 0x16f110u));
    (void)s.pop();
    const std::uint32_t cam = r(s.memory, 0x51df6cu, 4);
    s.gp[0] = r(s.memory, cam + 0x3cu, 4);
}
static void run_11e720(WorldState &s) {
    log_call(entry_hash(s, 0x11e720u));
    (void)s.pop();
    s.gp[0] = (s.gp[0] == 0xffffffffu) ? 0xffffffffu : (s.gp[0] + 10u);
}
#include "body.inc"
#include "reference.inc"
} // namespace original

namespace {
Case author(std::mt19937 &rng, unsigned n) {
    Case c;
    auto &m = c.memory;
    const std::uint32_t stack = 0x20010800u + (rng() % 8u) * 4u;
    const std::uint32_t cam = 0x10010000u;
    const std::uint32_t bsp = 0x10020000u;
    const std::uint32_t leaves = 0x10030000u;
    const std::uint32_t col = 0x10040000u;
    for (std::uint32_t a = stack - 0xa0u; a < stack + 0x40u; a += 4u) m.put(a, std::uint32_t(rng()));
    for (std::uint32_t off = 0; off < 0x80u; off += 4u) m.put(cam + off, std::uint32_t(rng()));
    m.put(0x51df6cu, cam);
    m.put(0x4ecc0cu, col);
    m.put(0x4ecc18u, bsp);
    m.put(bsp + 0x30u, leaves);
    for (std::uint32_t i = 0; i < 16u; ++i) m.put(leaves + i * 8u, std::uint32_t(rng()));
    m.put(0x16fdf0u, 0x16fd62u);
    m.put(0x16fdf4u, 0x16fd67u);
    m.put(0x16fdf8u, 0x16fd9au);
    m.put(0x16fdfcu, 0x16fdb3u);
    const unsigned sc = n % 8u;
    if (sc == 0u) {
        m.put(cam + 2u, 0u, 2);
    } else if (sc == 1u) {
        m.put(cam + 2u, 1u, 2);
        m.put(cam + 0x18u, 0xffffffffu);
    } else if (sc == 2u) {
        m.put(cam + 2u, 1u, 2);
        m.put(cam + 0x18u, rng() % 8u);
    } else if (sc == 3u) {
        m.put(cam + 2u, 2u, 2);
        m.put(cam + 0x40u, rng() % 8u);
    } else if (sc == 4u) {
        m.put(cam + 2u, 3u, 2);
        m.put(cam + 0x10u, 0u);
    } else if (sc == 5u) {
        m.put(cam + 2u, 3u, 2);
        m.put(cam + 0x10u, (rng() % 7u) + 1u);
    } else if (sc == 6u) {
        m.put(cam + 2u, 4u, 2);
        m.put(cam + 0x3cu, 0xffffffffu);
    } else {
        m.put(cam + 2u, 4u, 2);
        m.put(cam + 0x3cu, 0x100u + (rng() % 16u));
    }
    m.put(stack, 0x16fe00u);
    random_abi(rng, c, stack);
    return c;
}
bool native(WorldState &s) {
    return owner::bridge(s, [](auto &v) { original::native_frame_misc_reference_16fd40(v); },
                         [](auto &v, std::uint32_t t, std::uint32_t site) {
                             if (t == 0x11e720u) original::run_11e720(v);
                             else if (t == 0x16f110u) original::run_16f110(v);
                             else if (t == 0x16fe00u) original::run_16fe00(v);
                             else original::dispatch(v, t, site, false);
                         },
                         [](std::uint32_t p, SourcePhysicsContactImage img) { return original::canonical_branch(p, img); });
}
} // namespace

int main(int argc, char **argv) try {
    const unsigned cases = argc > 1 ? unsigned(std::stoul(argv[1])) : 4000;
    const std::string mode = argc > 2 ? argv[2] : "";
    set_mode(mode, "HALO2_VERIFY_CAMPAIGN_CAMERA_RESOLVE_SCRIPTED_CAMERA_CLUSTER");
    std::mt19937 rng(0x16fd40u + (census_mode ? 1u : 0u) + (mode == "verify" ? 2u : 0u));
    Totals t;
    for (unsigned n = 0; n < cases; ++n) {
        if (!compare(n, author(rng, n), native, original::run_16fd40, t)) return 1;
    }
    auto fc = author(rng, 2u);
    fc.memory.drop(0x10030000u);
    if (!compare(cases, fc, native, original::run_16fd40, t)) return 1;
    if (!census_mode) check_refusals(author(rng, 2u), native);
    report(cases, t, owner::coverage().load(), unsigned(owner::branch_count), mode);
    return 0;
} catch (const std::exception &e) {
    std::fprintf(stderr, "%s\n", e.what());
    return 1;
}
