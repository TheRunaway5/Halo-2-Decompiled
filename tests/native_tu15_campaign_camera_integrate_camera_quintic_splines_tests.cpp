// Validate native TU1.5 campaign camera quintic spline integration (173490).
#include "native_tu15_frame_misc_harness.hpp"
#include "gameplay/native_tu15_x87_helpers.hpp"
#include "campaign/native_tu15_campaign_camera_integrate_camera_quintic_splines.hpp"
#include <bit>

using namespace frame_misc_harness;
namespace owner = halo2::native_campaign_camera_integrate_camera_quintic_splines_detail;

namespace original {
using namespace halo2::physics_world_runtime_detail;
static void run_173bd0(WorldState &s) {
    log_call(entry_hash(s, 0x173bd0u));
    (void)s.pop();
    s.gp[0] ^= 0x173bd0u;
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
    const std::uint32_t idx = rng() % 4u;
    const std::uint32_t slot = 0x4f64a4u + idx * 0x358u;
    for (std::uint32_t a = stack - 0xa0u; a < stack + 0x40u; a += 4u) m.put(a, std::uint32_t(rng()));
    m.put(0x4f64a0u, std::bit_cast<std::uint32_t>(0.033333335f));
    m.put(0x46a0d0u, std::bit_cast<std::uint32_t>(1.0f));
    m.put(0x46a180u, std::bit_cast<std::uint32_t>(0.001f));
    m.put(0x46a0ecu, std::bit_cast<std::uint32_t>(0.0001f));
    const std::uint16_t in_cnt[6] = {3, 1, 3, 1, 2, 6};
    const std::uint16_t dl_cnt[6] = {3, 1, 3, 1, 2, 3};
    for (std::uint32_t i = 0; i < 6u; ++i) {
        m.put(0x475290u + i * 2u, in_cnt[i], 2);
        m.put(0x47529cu + i * 2u, dl_cnt[i], 2);
    }
    for (std::uint32_t off = 0; off < 0x358u; off += 4u) m.put(slot + off, 0u);
    const unsigned sc = n % 5u;
    m.put(slot + 0x8u, sc == 0u ? 1u : 0u, 1);
    for (std::uint32_t i = 0; i < 6u; ++i) {
        float tv = (sc == 1u) ? 0.5f : 0.01f;
        m.put(slot + 0x9cu + i * 4u, std::bit_cast<std::uint32_t>(tv));
    }
    // Set forward/up at 0x134..0x148 (and target at 0x34..0x48 for snap case)
    const float fx = (sc == 2u) ? 2.0f : 1.0f;
    const float fy = 0.0f;
    const float fz = 0.0f;
    const float ux = (sc == 3u) ? 0.5f : 0.0f;
    const float uy = 0.0f;
    const float uz = (sc == 4u) ? 2.0f : 1.0f;
    m.put(slot + 0x34u, std::bit_cast<std::uint32_t>(fx));
    m.put(slot + 0x38u, std::bit_cast<std::uint32_t>(fy));
    m.put(slot + 0x3cu, std::bit_cast<std::uint32_t>(fz));
    m.put(slot + 0x40u, std::bit_cast<std::uint32_t>(ux));
    m.put(slot + 0x44u, std::bit_cast<std::uint32_t>(uy));
    m.put(slot + 0x48u, std::bit_cast<std::uint32_t>(uz));
    m.put(slot + 0x134u, std::bit_cast<std::uint32_t>(fx));
    m.put(slot + 0x138u, std::bit_cast<std::uint32_t>(fy));
    m.put(slot + 0x13cu, std::bit_cast<std::uint32_t>(fz));
    m.put(slot + 0x140u, std::bit_cast<std::uint32_t>(ux));
    m.put(slot + 0x144u, std::bit_cast<std::uint32_t>(uy));
    m.put(slot + 0x148u, std::bit_cast<std::uint32_t>(uz));
    for (std::uint32_t k = 0; k < 13u; ++k) {
        const float v = 0.05f * float(k + 1u);
        m.put(slot + 0x180u + k * 4u, std::bit_cast<std::uint32_t>(v));
        m.put(slot + 0x1e8u + k * 4u, std::bit_cast<std::uint32_t>(v * 0.1f));
        m.put(slot + 0x21cu + k * 4u, std::bit_cast<std::uint32_t>(v * 0.2f));
        m.put(slot + 0x250u + k * 4u, std::bit_cast<std::uint32_t>(v * 0.3f));
        m.put(slot + 0x284u + k * 4u, std::bit_cast<std::uint32_t>(v * 0.4f));
        m.put(slot + 0x2b8u + k * 4u, std::bit_cast<std::uint32_t>(v * 0.5f));
        m.put(slot + 0x2ecu + k * 4u, std::bit_cast<std::uint32_t>(v * 0.6f));
    }
    m.put(stack, 0x173a10u);
    random_abi(rng, c, stack);
    c.abi.gp[0] = idx;
    return c;
}
bool native(WorldState &s) {
    return owner::bridge(s, [](auto &v) { original::native_frame_misc_reference_173490(v); },
                         [](auto &v, std::uint32_t, std::uint32_t) { original::run_173bd0(v); });
}
} // namespace

int main(int argc, char **argv) try {
    const unsigned cases = argc > 1 ? unsigned(std::stoul(argv[1])) : 4000;
    const std::string mode = argc > 2 ? argv[2] : "";
    set_mode(mode, "HALO2_VERIFY_CAMPAIGN_CAMERA_INTEGRATE_CAMERA_QUINTIC_SPLINES");
    std::mt19937 rng(0x173490u + (census_mode ? 1u : 0u) + (mode == "verify" ? 2u : 0u));
    Totals t;
    for (unsigned n = 0; n < cases; ++n) {
        if (!compare(n, author(rng, n), native, original::run_173490, t)) return 1;
    }
    auto fc = author(rng, 2u);
    fc.memory.drop(0x4f64a0u);
    if (!compare(cases, fc, native, original::run_173490, t)) return 1;
    if (!census_mode) check_refusals(author(rng, 2u), native);
    report(cases, t, owner::coverage().load(), unsigned(owner::branch_count), mode);
    return 0;
} catch (const std::exception &e) {
    std::fprintf(stderr, "%s\n", e.what());
    return 1;
}
