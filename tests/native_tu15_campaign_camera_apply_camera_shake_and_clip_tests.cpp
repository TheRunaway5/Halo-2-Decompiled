// Validate native TU1.5 campaign camera shake composition and collision clip (171A50).
#include "native_tu15_frame_misc_harness.hpp"
#include "campaign/native_tu15_campaign_camera_apply_camera_shake_and_clip.hpp"
#include <bit>

using namespace frame_misc_harness;
namespace owner = halo2::native_campaign_camera_apply_camera_shake_and_clip_detail;

namespace original {
using namespace halo2::physics_world_runtime_detail;
static void dispatch(WorldState &s, std::uint32_t target, std::uint32_t site, bool) {
    log_call(entry_hash(s, target));
    (void)s.pop();
    if (target == 0x158290u) {
        s.gp[0] = (s.gp[0] & 1u) ? 2u : 0u;
    } else if (target == 0x145560u) {
        s.gp[4] += 4u;
    } else if (target == 0xb1720u) {
        const float fx = std::bit_cast<float>(r(s.memory, s.gp[6], 4));
        s.gp[0] = (s.gp[0] & 0xffffff00u) | (fx != 0.0f ? 1u : 0u);
    } else if (target == 0x122b60u) {
        w(s.memory, s.observe, site, s.gp[0], 4, std::bit_cast<std::uint32_t>(0.0f));
    } else if (target == 0x11e600u) {
        w(s.memory, s.observe, site, s.gp[6] + 4u, 4, 0u);
    }
}
static void run_157220(WorldState &s) { (void)s.pop(); s.gp[4] += 8u; }
static void run_174b60(WorldState &s) {
    log_call(entry_hash(s, 0x174b60u));
    (void)s.pop();
    const std::uint32_t out_t = r(s.memory, s.gp[4], 4);
    s.gp[4] += 4u;
    const bool hit = (s.gp[2] & 1u) != 0u;
    if (hit) w(s.memory, s.observe, 0x174b60u, out_t, 4, std::bit_cast<std::uint32_t>(0.5f));
    s.gp[0] = (s.gp[0] & 0xffffff00u) | (hit ? 1u : 0u);
}
#include "body.inc"
#include "reference.inc"
} // namespace original

namespace {
Case author(std::mt19937 &rng, unsigned n) {
    Case c;
    auto &m = c.memory;
    const std::uint32_t stack = 0x20010800u + (rng() % 8u) * 4u;
    const std::uint32_t ident = 0x10010080u;
    const std::uint32_t fp_glob = 0x10020000u;
    const std::uint32_t gtime = 0x10030000u;
    const std::uint32_t def_fwd = 0x10040000u;
    const std::uint32_t def_up = 0x10040020u;
    const std::uint32_t bsp = 0x10050000u;
    const std::uint32_t clusters = 0x10052000u;
    const std::uint32_t fog = 0x10054000u;
    for (std::uint32_t a = stack - 0x100u; a < stack + 0x40u; a += 4u) m.put(a, std::uint32_t(rng()));
    for (std::uint32_t off = 0; off < 0xc0u; off += 4u) m.put(ident - 0x40u + off, std::bit_cast<std::uint32_t>(off == 0x40u ? 1.0f : 0.0f));
    m.put(0x474d30u, ident);
    m.put(0x4f6498u, fp_glob);
    m.put(0x51df54u, gtime);
    m.put(0x46a0d0u, std::bit_cast<std::uint32_t>(1.0f));
    m.put(0x46a194u, std::bit_cast<std::uint32_t>(0.9f));
    m.put(0x474d08u, def_fwd);
    m.put(0x474d10u, def_up);
    m.put(def_fwd + 0u, std::bit_cast<std::uint32_t>(1.0f));
    m.put(def_fwd + 4u, 0u);
    m.put(def_fwd + 8u, 0u);
    m.put(def_up + 0u, 0u);
    m.put(def_up + 4u, 0u);
    m.put(def_up + 8u, std::bit_cast<std::uint32_t>(1.0f));
    m.put(0x4ecc18u, bsp);
    m.put(bsp + 0xa0u, clusters);
    m.put(bsp + 0x68u, fog);
    m.put(gtime + 0u, 0u, 1);
    m.put(gtime + 1u, 0u, 1);
    const unsigned sc = n % 5u;
    const std::uint32_t idx = (sc == 0u) ? 0xffffffffu : (sc % 4u);
    const std::uint32_t slot = 0x4f64a4u + idx * 0x358u;
    if (sc != 0u) {
        m.put(fp_glob + idx * 0x20ccu + 0x2094u, 1u);
        m.put(fp_glob + idx * 0x20ccu, 4u, 1);
    }
    for (std::uint32_t off = 0; off < 0x100u; off += 4u) m.put(slot + off, 0u);
    m.put(slot + 0x8u, sc == 1u ? 0x10u : 0x0u, 1);
    m.put(slot + 0xb8u, std::bit_cast<std::uint32_t>(1.0f));
    m.put(slot + 0xbcu, std::bit_cast<std::uint32_t>(2.0f));
    m.put(slot + 0xc0u, std::bit_cast<std::uint32_t>(3.0f));
    m.put(slot + 0xd8u, std::bit_cast<std::uint32_t>(sc == 3u ? 0.0f : 1.0f));
    m.put(slot + 0xdcu, std::bit_cast<std::uint32_t>(0.0f));
    m.put(slot + 0xe0u, std::bit_cast<std::uint32_t>(0.0f));
    m.put(slot + 0xe4u, std::bit_cast<std::uint32_t>(0.0f));
    m.put(slot + 0xe8u, std::bit_cast<std::uint32_t>(0.0f));
    m.put(slot + 0xecu, std::bit_cast<std::uint32_t>(1.0f));
    m.put(clusters + 0x70u, (sc == 2u || sc == 3u) ? 0x80u : 0xffu, 1);
    m.put(fog + 2u, 1u, 2);
    m.put(fog + 4u, std::bit_cast<std::uint32_t>(0.0f));
    m.put(fog + 8u, std::bit_cast<std::uint32_t>(0.0f));
    m.put(fog + 12u, std::bit_cast<std::uint32_t>(1.0f));
    m.put(fog + 16u, std::bit_cast<std::uint32_t>(10.0f));
    m.put(stack, 0x171e10u);
    random_abi(rng, c, stack);
    c.abi.gp[0] = idx;
    if (sc == 4u) c.abi.eflags |= 0x400u;
    return c;
}
bool native(WorldState &s) {
    return owner::bridge(s, [](auto &v) { original::native_frame_misc_reference_171a50(v); },
                         [](auto &v, std::uint32_t t, std::uint32_t site) {
                             if (t == 0x157220u) original::run_157220(v);
                             else if (t == 0x174b60u) original::run_174b60(v);
                             else original::dispatch(v, t, site, false);
                         });
}
} // namespace

int main(int argc, char **argv) try {
    const unsigned cases = argc > 1 ? unsigned(std::stoul(argv[1])) : 4000;
    const std::string mode = argc > 2 ? argv[2] : "";
    set_mode(mode, "HALO2_VERIFY_CAMPAIGN_CAMERA_APPLY_CAMERA_SHAKE_AND_CLIP");
    std::mt19937 rng(0x171a50u + (census_mode ? 1u : 0u) + (mode == "verify" ? 2u : 0u));
    Totals t;
    for (unsigned n = 0; n < cases; ++n) {
        if (!compare(n, author(rng, n), native, original::run_171a50, t)) return 1;
    }
    auto fc = author(rng, 2u);
    fc.memory.drop(0x10010080u);
    if (!compare(cases, fc, native, original::run_171a50, t)) return 1;
    if (!census_mode) check_refusals(author(rng, 2u), native);
    report(cases, t, owner::coverage().load(), unsigned(owner::branch_count), mode);
    return 0;
} catch (const std::exception &e) {
    std::fprintf(stderr, "%s\n", e.what());
    return 1;
}
