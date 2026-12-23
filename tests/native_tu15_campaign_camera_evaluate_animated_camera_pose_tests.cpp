// Validate native TU1.5 campaign animated camera pose evaluation (16FE00).
#include "native_tu15_frame_misc_harness.hpp"
#include "gameplay/native_tu15_x87_helpers.hpp"
#include "campaign/native_tu15_campaign_camera_evaluate_animated_camera_pose.hpp"
#include <bit>

using namespace frame_misc_harness;
namespace owner = halo2::native_campaign_camera_evaluate_animated_camera_pose_detail;

namespace original {
using namespace halo2::physics_world_runtime_detail;
static void dispatch(WorldState &s, std::uint32_t target, std::uint32_t site, bool) {
    log_call(entry_hash(s, target));
    (void)s.pop();
    if (target == 0x1d3180u) {
        w(s.memory, s.observe, site, s.gp[0] + 0x68u, 4, 0x00010002u);
    } else if (target == 0x1d3380u || target == 0x1e3150u || target == 0x145560u) {
        s.gp[4] += 4u;
    } else if (target == 0x1e5360u) {
        const std::uint32_t out_id = r(s.memory, s.gp[4], 4);
        const std::uint32_t name_id = r(s.memory, s.gp[4] + 4u, 4);
        s.gp[4] += 8u;
        w(s.memory, s.observe, site, out_id, 4, name_id == 0u ? 0xffffffffu : 0x00030004u);
    } else if (target == 0xbcdf0u) {
        s.gp[4] += 4u;
        s.gp[0] = (s.gp[0] & 1u) ? 0u : 0x10080000u;
    } else if (target == 0x11e010u) {
        s.gp[0] = (s.gp[0] & 0xffffff00u) | ((s.gp[1] & 2u) ? 1u : 0u);
    } else if (target == 0x1d4200u) {
        s.gp[4] += 16u;
        for (std::uint32_t off = 0; off < 0x34u; off += 4u) {
            w(s.memory, s.observe, site, s.gp[3] + off, 4, std::bit_cast<std::uint32_t>(float(off) * 0.25f));
        }
    } else if (target == 0x1751b0u) {
        const std::uint32_t cam = r(s.memory, 0x51df6cu, 4);
        const std::uint32_t zero_flag = r(s.memory, cam + 0x54u, 4);
        s.gp[0] = (s.gp[0] & 0xffffff00u) | (zero_flag ? 0u : 1u);
    } else if (target == 0x11fa50u || target == 0x144bf0u || target == 0x1d3350u) {
        s.gp[0] ^= target;
    }
}
static std::uint32_t native_single_spill(long double x, std::uint16_t &st) { return halo2::native_tu15_x87::single_spill(x, st); }
static long double native_fsin(long double x, std::uint16_t &st) { return halo2::native_tu15_x87::fsin(x, st); }
static long double native_fcos(long double x, std::uint16_t &st) { return halo2::native_tu15_x87::fcos(x, st); }
static long double native_fpatan(long double y, long double x) { return halo2::native_tu15_x87::fpatan(y, x); }
static std::uint64_t native_read64(const halo2::SourcePhysicsContactMemory &mem, std::uint32_t addr) {
    return std::uint64_t(r(mem, addr, 4)) | (std::uint64_t(r(mem, addr + 4u, 4)) << 32u);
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
    const std::uint32_t tags = 0x10020000u;
    const std::uint32_t hdr = 0x10030000u;
    const std::uint32_t entries = 0x10032000u;
    const std::uint32_t obj = 0x10040000u;
    const std::uint32_t gtime = 0x10050000u;
    const std::uint32_t def_fwd = 0x10060000u;
    const std::uint32_t scen = 0x10070000u;
    const std::uint32_t flags_arr = 0x10072000u;
    const std::uint32_t out_xform = 0x10090080u;
    const std::uint32_t out_time = 0x10091000u;
    for (std::uint32_t a = stack - 0x180u; a < stack + 0x40u; a += 4u) m.put(a, std::uint32_t(rng()));
    for (std::uint32_t off = 0; off < 0x80u; off += 4u) m.put(cam + off, 0u);
    for (std::uint32_t off = 0; off < 0x100u; off += 4u) m.put(out_xform - 0x60u + off, 0u);
    m.put(0x51df6cu, cam);
    m.put(0x4f0414u, tags);
    m.put(tags + 2u * 16u + 8u, 0x10028000u);
    m.put(0x4ecbd0u, hdr);
    m.put(hdr + 0x44u, entries);
    m.put(entries + 2u * 12u + 8u, obj);
    m.put(obj + 0x12au, 0x200u, 2);
    m.put(obj + 0x200u, 1u);
    m.put(obj + 0x206u, 1u, 2);
    m.put(obj + 0x21cu, std::bit_cast<std::uint32_t>(12.5f));
    m.put(0x51df54u, gtime);
    m.put(gtime + 4u, std::bit_cast<std::uint32_t>(1.0f / 30.0f));
    m.put(gtime + 8u, 250u);
    m.put(0x46a17cu, std::bit_cast<std::uint32_t>(1.0f / 30.0f));
    m.put(0x474ce8u, def_fwd);
    m.put(def_fwd + 0u, std::bit_cast<std::uint32_t>(1.0f));
    m.put(def_fwd + 4u, std::bit_cast<std::uint32_t>(0.0f));
    m.put(def_fwd + 8u, std::bit_cast<std::uint32_t>(0.0f));
    m.put(0x4ecc20u, scen);
    m.put(scen + 0x1e4u, flags_arr);
    m.put(flags_arr + 0x30u, std::bit_cast<std::uint32_t>(0.5f));
    m.put(flags_arr + 0x34u, std::bit_cast<std::uint32_t>(0.25f));
    m.put(out_time, 0u);

    const unsigned sc = n % 5u;
    m.put(cam + 0x40u, 200u);
    m.put(cam + 0x44u, 0x00010002u);
    m.put(cam + 0x48u, sc == 0u ? 0u : 0x12345678u);
    m.put(cam + 0x4cu, sc == 3u ? 0u : 0xffffu, 2);
    m.put(cam + 0x54u, sc == 3u ? 1u : 0u);
    if (sc == 2u) {
        m.put(cam + 0x3cu, 0x00010002u);
    } else if (sc == 4u) {
        m.put(cam + 0x3cu, 0x00010002u);
        m.put(obj + 0x200u, 0xffffffffu);
    } else {
        m.put(cam + 0x3cu, 0xffffffffu);
    }
    m.put(stack, 0x16ffe0u);
    m.put(stack + 4u, out_xform);
    m.put(stack + 8u, out_time);
    random_abi(rng, c, stack);
    if (sc == 1u && ((n / 5u) & 1u)) c.abi.eflags |= 0x400u;
    return c;
}
bool native(WorldState &s) {
    return owner::bridge(s, [](auto &v) { original::native_frame_misc_reference_16fe00(v); },
                         [](auto &v, std::uint32_t t, std::uint32_t site) { original::dispatch(v, t, site, false); });
}
} // namespace

int main(int argc, char **argv) try {
    const unsigned cases = argc > 1 ? unsigned(std::stoul(argv[1])) : 4000;
    const std::string mode = argc > 2 ? argv[2] : "";
    set_mode(mode, "HALO2_VERIFY_CAMPAIGN_CAMERA_EVALUATE_ANIMATED_CAMERA_POSE");
    std::mt19937 rng(0x16fe00u + (census_mode ? 1u : 0u) + (mode == "verify" ? 2u : 0u));
    Totals t;
    for (unsigned n = 0; n < cases; ++n) {
        if (!compare(n, author(rng, n), native, original::run_16fe00, t)) return 1;
    }
    auto fc = author(rng, 2u);
    fc.memory.drop(0x10040000u);
    if (!compare(cases, fc, native, original::run_16fe00, t)) return 1;
    if (!census_mode) check_refusals(author(rng, 2u), native);
    report(cases, t, owner::coverage().load(), unsigned(owner::branch_count), mode);
    return 0;
} catch (const std::exception &e) {
    std::fprintf(stderr, "%s\n", e.what());
    return 1;
}
