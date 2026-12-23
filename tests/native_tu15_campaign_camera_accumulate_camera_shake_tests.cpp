// Validate native TU1.5 campaign camera shake accumulation (157220).
#include "native_tu15_frame_misc_harness.hpp"
#include "gameplay/native_tu15_x87_helpers.hpp"
#include "campaign/native_tu15_campaign_camera_accumulate_camera_shake.hpp"
#include <bit>

using namespace frame_misc_harness;
namespace owner = halo2::native_campaign_camera_accumulate_camera_shake_detail;

namespace original {
using namespace halo2::physics_world_runtime_detail;
static void dispatch(WorldState &s, std::uint32_t target, std::uint32_t site, bool) {
    log_call(entry_hash(s, target));
    (void)s.pop();
    if (target == 0x1447e0u) {
        s.gp[4] += 12u;
    } else if (target == 0x145560u) {
        s.gp[4] += 4u;
    } else if (target == 0x17f8a0u) {
        s.xmm[0] = _mm_mul_ss(s.xmm[0], _mm_set_ss(0.5f));
    } else if (target == 0x17f790u) {
        s.gp[4] += 4u;
        s.xmm[0] = _mm_set_ss(0.75f);
    }
}
static void run_157010(WorldState &s) {
    log_call(entry_hash(s, 0x157010u));
    (void)s.pop();
    s.gp[4] += 8u;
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
    const std::uint32_t shake = 0x10010000u;
    const std::uint32_t ident = 0x10020080u;
    const std::uint32_t def_up = 0x10022000u;
    const std::uint32_t rng_obj = 0x10030000u;
    const std::uint32_t rumble = 0x10040000u;
    const std::uint32_t gtime = 0x10050000u;
    const std::uint32_t out_x = 0x10060000u;
    for (std::uint32_t a = stack - 0x100u; a < stack + 0x40u; a += 4u) m.put(a, std::uint32_t(rng()));
    for (std::uint32_t off = 0; off < 0xc0u; off += 4u) m.put(ident - 0x40u + off, std::bit_cast<std::uint32_t>(off == 0x40u ? 1.0f : 0.0f));
    for (std::uint32_t off = 0; off < 0x400u; off += 4u) m.put(shake + off, 0u);
    for (std::uint32_t off = 0; off < 0x300u; off += 4u) m.put(rumble + off, 0u);
    for (std::uint32_t off = 0; off < 0x40u; off += 4u) m.put(out_x + off, 0u);
    m.put(0x51df5cu, shake);
    m.put(0x474d30u, ident);
    m.put(0x474d10u, def_up);
    m.put(def_up + 0u, 0u);
    m.put(def_up + 4u, 0u);
    m.put(def_up + 8u, std::bit_cast<std::uint32_t>(1.0f));
    m.put(0x46a0d0u, std::bit_cast<std::uint32_t>(1.0f));
    m.put(0x46a160u, std::bit_cast<std::uint32_t>(1.0f / 65535.0f));
    m.put(0x46a11cu, std::bit_cast<std::uint32_t>(2.0f));
    m.put(0x46a0c8u, std::bit_cast<std::uint32_t>(4294967296.0f));
    m.put(0x4f3cd8u, rng_obj);
    m.put(rng_obj + 4u, std::uint32_t(rng()));
    m.put(0x50ebf8u, rumble);
    m.put(0x51df54u, gtime);
    m.put(gtime + 4u, std::bit_cast<std::uint32_t>(1.0f / 30.0f));

    const unsigned sc = n % 7u;
    const std::uint32_t pidx = (sc == 0u) ? 0xffffffffu : (rng() % 4u);
    if (sc == 1u || sc == 2u || sc == 3u) {
        m.put(shake + 0x28u, sc == 1u ? 3u : 1u);
        m.put(shake + 0x24u, sc == 3u ? 0u : 5u, 2);
        m.put(shake + 0x26u, 10u, 2);
        m.put(shake + 0x20u, std::bit_cast<std::uint32_t>(sc == 3u ? 1.5f : 0.6f));
        for (std::uint32_t off = 0x8u; off <= 0x1cu; off += 4u)
            m.put(shake + off, std::bit_cast<std::uint32_t>(0.25f));
    } else if (sc == 4u) {
        m.put(shake + 0x28u, 0u);
    } else if (sc == 5u || sc == 6u) {
        m.put(shake + 0x28u, 0u);
        const std::uint32_t slot = shake + 0x30u + pidx * 0xa0u;
        m.put(slot + 0x0u, std::bit_cast<std::uint32_t>(1.0f));
        m.put(slot + 0x4u, std::bit_cast<std::uint32_t>(0.2f));
        m.put(slot + 0x8u, std::bit_cast<std::uint32_t>(0.1f));
        m.put(slot + 0x38u, std::bit_cast<std::uint32_t>(20.0f));
        m.put(slot + 0x40u, std::bit_cast<std::uint32_t>(0.5f));
        m.put(slot + 0x44u, std::bit_cast<std::uint32_t>(0.2f));
        m.put(slot + 0x50u, std::bit_cast<std::uint32_t>(1.0f));
        m.put(slot + 0x58u, std::bit_cast<std::uint32_t>(0.4f));
        m.put(slot + 0x5cu, std::bit_cast<std::uint32_t>(0.3f));
        m.put(slot + 0x64u, std::bit_cast<std::uint32_t>(0.5f));
        m.put(slot + 0x68u, std::bit_cast<std::uint32_t>(0.5f));
        m.put(slot + 0x74u, std::bit_cast<std::uint32_t>(0.1f));
        m.put(slot + 0x78u, std::bit_cast<std::uint32_t>(0.1f));
        m.put(slot + 0x7cu, sc == 5u ? 3u : 0u, 2);
        m.put(slot + 0x80u, sc == 5u ? 4u : 0u, 2);
        m.put(slot + 0x82u, sc == 5u ? 6u : 0u, 2);
        m.put(slot + 0x88u, sc == 6u ? 6u : 0u, 1);
        m.put(slot + 0x98u, std::bit_cast<std::uint32_t>(0.8f));
        m.put(slot + 0x9cu, std::bit_cast<std::uint32_t>(0.9f));
    }
    m.put(stack, 0x1578a0u);
    m.put(stack + 4u, pidx);
    m.put(stack + 8u, out_x);
    random_abi(rng, c, stack);
    if (sc == 6u && ((n / 7u) & 1u)) c.abi.eflags |= 0x400u;
    return c;
}
bool native(WorldState &s) {
    return owner::bridge(s, [](auto &v) { original::native_frame_misc_reference_157220(v); },
                         [](auto &v, std::uint32_t t, std::uint32_t site) {
                             if (t == 0x157010u) original::run_157010(v);
                             else original::dispatch(v, t, site, false);
                         });
}
} // namespace

int main(int argc, char **argv) try {
    const unsigned cases = argc > 1 ? unsigned(std::stoul(argv[1])) : 4000;
    const std::string mode = argc > 2 ? argv[2] : "";
    set_mode(mode, "HALO2_VERIFY_CAMPAIGN_CAMERA_ACCUMULATE_CAMERA_SHAKE");
    std::mt19937 rng(0x157220u + (census_mode ? 1u : 0u) + (mode == "verify" ? 2u : 0u));
    Totals t;
    for (unsigned n = 0; n < cases; ++n) {
        if (!compare(n, author(rng, n), native, original::run_157220, t)) return 1;
    }
    auto fc = author(rng, 1u);
    fc.memory.drop(0x10010000u);
    if (!compare(cases, fc, native, original::run_157220, t)) return 1;
    if (!census_mode) check_refusals(author(rng, 1u), native);
    report(cases, t, owner::coverage().load(), unsigned(owner::branch_count), mode);
    return 0;
} catch (const std::exception &e) {
    std::fprintf(stderr, "%s\n", e.what());
    return 1;
}
