// Validate native TU1.5 campaign scripted camera mode evaluator (16F6A0).
#include "native_tu15_frame_misc_harness.hpp"
#include "gameplay/native_tu15_x87_helpers.hpp"
#include "campaign/native_tu15_campaign_camera_evaluate_scripted_camera_mode.hpp"
#include <bit>

using namespace frame_misc_harness;
namespace owner = halo2::native_campaign_camera_evaluate_scripted_camera_mode_detail;

namespace original {
using namespace halo2::physics_world_runtime_detail;
static std::uint32_t canonical_branch(std::uint32_t p, SourcePhysicsContactImage) { return p; }
static void dispatch(WorldState &s, std::uint32_t target, std::uint32_t site, bool) {
    log_call(entry_hash(s, target));
    (void)s.pop();
    if (target == 0xbcdf0u) {
        s.gp[4] += 4u;
        s.gp[0] = (s.gp[0] & 1u) ? 0u : 0x10080000u;
    } else if (target == 0x16ecb0u) {
        s.xmm[0] = _mm_set_ss(float(int(s.gp[1]) - 5) * 0.25f);
    } else if (target == 0x145810u) {
        for (std::uint32_t off = 0; off < 0x24u; off += 4u)
            w(s.memory, s.observe, site, s.gp[0] + off, 4, std::bit_cast<std::uint32_t>(0.5f));
    } else if (target == 0x144a60u) {
        w(s.memory, s.observe, site, s.gp[3] + 0u, 4, std::bit_cast<std::uint32_t>(0.0f));
        w(s.memory, s.observe, site, s.gp[3] + 4u, 4, std::bit_cast<std::uint32_t>(0.0f));
        w(s.memory, s.observe, site, s.gp[3] + 8u, 4, std::bit_cast<std::uint32_t>(0.0f));
        w(s.memory, s.observe, site, s.gp[3] + 12u, 4, std::bit_cast<std::uint32_t>(1.0f));
    } else if (target == 0x1203d0u) {
        const float t = std::bit_cast<float>(r(s.memory, s.gp[4], 4));
        s.gp[4] += 4u;
        const float qv = (t == 0.0f) ? 0.0f : 0.5f;
        w(s.memory, s.observe, site, s.gp[7] + 0u, 4, std::bit_cast<std::uint32_t>(qv));
        w(s.memory, s.observe, site, s.gp[7] + 4u, 4, std::bit_cast<std::uint32_t>(qv));
        w(s.memory, s.observe, site, s.gp[7] + 8u, 4, std::bit_cast<std::uint32_t>(qv));
        w(s.memory, s.observe, site, s.gp[7] + 12u, 4, std::bit_cast<std::uint32_t>(qv));
    } else if (target == 0x144910u || target == 0x2453d0u || target == 0x175380u) {
        s.gp[0] ^= target;
    }
}
static void run_16f550(WorldState &s) {
    log_call(entry_hash(s, 0x16f550u));
    (void)s.pop();
    for (std::uint32_t off = 0; off < 0x34u; off += 4u)
        w(s.memory, s.observe, 0x16f550u, s.gp[0] + off, 4, std::bit_cast<std::uint32_t>(float(off) * 0.05f + 0.5f));
}
static void run_16fe00(WorldState &s) {
    log_call(entry_hash(s, 0x16fe00u));
    (void)s.pop();
    const std::uint32_t dst = r(s.memory, s.gp[4], 4);
    s.gp[4] += 8u;
    for (std::uint32_t off = 0; off < 0x34u; off += 4u)
        w(s.memory, s.observe, 0x16fe00u, dst + off, 4, std::bit_cast<std::uint32_t>(0.25f));
    const std::uint32_t cam = r(s.memory, 0x51df6cu, 4);
    const std::uint32_t ok = r(s.memory, cam + 0x14u, 4);
    s.gp[0] = (s.gp[0] & 0xffffff00u) | (ok ? 1u : 0u);
}
static void run_16f110(WorldState &s) {
    log_call(entry_hash(s, 0x16f110u));
    (void)s.pop();
    const std::uint32_t cam = r(s.memory, 0x51df6cu, 4);
    s.gp[0] = r(s.memory, cam + 0x3cu, 4);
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
    const std::uint32_t gtime = 0x10010000u;
    const std::uint32_t cam = 0x10020000u;
    const std::uint32_t cin = 0x10030000u;
    const std::uint32_t out = 0x10040000u;
    const std::uint32_t vecs = 0x10050000u;
    for (std::uint32_t a = stack - 0xa0u; a < stack + 0x40u; a += 4u) m.put(a, std::uint32_t(rng()));
    for (std::uint32_t off = 0; off < 0x80u; off += 4u) m.put(cam + off, 0u);
    for (std::uint32_t off = 0; off < 0xc0u; off += 4u) m.put(out + off, 0u);
    m.put(0x51df54u, gtime);
    m.put(0x51df6cu, cam);
    m.put(0x51df50u, cin);
    m.put(0x55d6e4u, std::bit_cast<std::uint32_t>(1.2217305f));
    m.put(0x46a0d0u, std::bit_cast<std::uint32_t>(1.0f));
    m.put(0x474d08u, vecs + 0x0u);
    m.put(0x474d0cu, vecs + 0x10u);
    m.put(0x474d10u, vecs + 0x20u);
    m.put(0x474ce8u, vecs + 0x30u);
    for (std::uint32_t i = 0; i < 16u; ++i) m.put(vecs + i * 4u, std::bit_cast<std::uint32_t>(float(i % 3u) * 0.5f));
    m.put(0x16fd30u, 0x16f6f4u);
    m.put(0x16fd34u, 0x16fa29u);
    m.put(0x16fd38u, 0x16fbf2u);
    m.put(0x16fd3cu, 0x16fc79u);

    m.put(gtime + 4u, std::bit_cast<std::uint32_t>(1.0f / 30.0f));
    m.put(gtime + 8u, 100u);
    m.put(gtime + 12u, std::bit_cast<std::uint32_t>(1.0f));
    m.put(gtime + 0u, (n & 1u) ? 1u : 0u, 1);
    m.put(gtime + 1u, (n & 2u) ? 1u : 0u, 1);
    m.put(cin + 5u, (n % 3u) == 0u ? 0u : 1u, 1);
    m.put(cam + 0x4u, std::bit_cast<std::uint32_t>((n % 4u) == 0u ? 2.0f : 0.4f));
    m.put(cam + 0x8u, std::bit_cast<std::uint32_t>(1.0f));
    m.put(cam + 0xcu, std::bit_cast<std::uint32_t>(1.0f));
    m.put(cam + 0x10u, std::bit_cast<std::uint32_t>(1.4f));
    m.put(cam + 0x14u, 30u);
    m.put(cam + 0x18u, std::bit_cast<std::uint32_t>(1.0f));
    m.put(cam + 0x1cu, std::bit_cast<std::uint32_t>(2.0f));
    m.put(cam + 0x20u, std::bit_cast<std::uint32_t>(3.0f));
    m.put(cam + 0x24u, std::bit_cast<std::uint32_t>(1.0f));
    m.put(cam + 0x28u, std::bit_cast<std::uint32_t>(0.2f));
    m.put(cam + 0x2cu, std::bit_cast<std::uint32_t>(0.0f));
    m.put(cam + 0x30u, std::bit_cast<std::uint32_t>(0.0f));
    m.put(cam + 0x34u, std::bit_cast<std::uint32_t>(0.0f));
    m.put(cam + 0x38u, std::bit_cast<std::uint32_t>(1.0f));
    m.put(cam + 0x50u, std::bit_cast<std::uint32_t>(1.0f));
    m.put(cam + 0x54u, std::bit_cast<std::uint32_t>(0.5f));
    m.put(cam + 0x58u, std::bit_cast<std::uint32_t>(0.25f));

    const unsigned sc = n % 10u;
    if (sc == 0u) {
        m.put(cam + 2u, 0u, 2);
    } else if (sc == 1u) {
        m.put(cam + 2u, 1u, 2);
        m.put(cam + 0x3cu, 0xffffffffu);
    } else if (sc == 2u) {
        m.put(cam + 2u, 1u, 2);
        m.put(cam + 0x3cu, 0x100u);
        m.put(cam + 0x42u, 1u, 2);
    } else if (sc == 3u) {
        m.put(cam + 2u, 1u, 2);
        m.put(cam + 0x3cu, 0x100u);
        m.put(cam + 0x42u, 2u, 2);
    } else if (sc == 4u) {
        m.put(cam + 2u, 1u, 2);
        m.put(cam + 0x3cu, 0x100u);
        m.put(cam + 0x42u, 3u, 2);
    } else if (sc == 5u) {
        m.put(cam + 2u, 1u, 2);
        m.put(cam + 0x3cu, 0x101u); // bcdf0 fail
    } else if (sc == 6u) {
        m.put(cam + 2u, 2u, 2);
        m.put(cam + 0x5cu, 93u);
    } else if (sc == 7u) {
        m.put(cam + 2u, 2u, 2);
        m.put(cam + 0x5cu, 95u); // t==0 triggers zero quat fallback
    } else if (sc == 8u) {
        m.put(cam + 2u, 3u, 2);
        m.put(cam + 0x14u, (n / 10u) & 1u);
    } else {
        m.put(cam + 2u, 4u, 2);
        m.put(cam + 0x3cu, ((n / 10u) & 1u) ? 0xffffffffu : 0x100u);
    }

    m.put(stack, 0x16fd40u);
    m.put(stack + 4u, 0u);
    m.put(stack + 8u, 0u);
    m.put(stack + 12u, out);
    random_abi(rng, c, stack);
    return c;
}
bool native(WorldState &s) {
    return owner::bridge(s, [](auto &v) { original::native_frame_misc_reference_16f6a0(v); },
                         [](auto &v, std::uint32_t t, std::uint32_t site) {
                             if (t == 0x16f550u) original::run_16f550(v);
                             else if (t == 0x16fe00u) original::run_16fe00(v);
                             else if (t == 0x16f110u) original::run_16f110(v);
                             else original::dispatch(v, t, site, false);
                         },
                         [](std::uint32_t p, SourcePhysicsContactImage img) { return original::canonical_branch(p, img); });
}
} // namespace

int main(int argc, char **argv) try {
    const unsigned cases = argc > 1 ? unsigned(std::stoul(argv[1])) : 4000;
    const std::string mode = argc > 2 ? argv[2] : "";
    set_mode(mode, "HALO2_VERIFY_CAMPAIGN_CAMERA_EVALUATE_SCRIPTED_CAMERA_MODE");
    std::mt19937 rng(0x16f6a0u + (census_mode ? 1u : 0u) + (mode == "verify" ? 2u : 0u));
    Totals t;
    for (unsigned n = 0; n < cases; ++n) {
        if (!compare(n, author(rng, n), native, original::run_16f6a0, t)) return 1;
    }
    auto fc = author(rng, 1u);
    fc.memory.drop(0x10040000u);
    if (!compare(cases, fc, native, original::run_16f6a0, t)) return 1;
    if (!census_mode) check_refusals(author(rng, 1u), native);
    report(cases, t, owner::coverage().load(), unsigned(owner::branch_count), mode);
    return 0;
} catch (const std::exception &e) {
    std::fprintf(stderr, "%s\n", e.what());
    return 1;
}
