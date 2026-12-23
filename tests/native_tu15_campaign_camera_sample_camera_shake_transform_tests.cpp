// Validate native TU1.5 campaign camera shake random transform sampling (157010).
#include "native_tu15_frame_misc_harness.hpp"
#include "gameplay/native_tu15_x87_helpers.hpp"
#include "campaign/native_tu15_campaign_camera_sample_camera_shake_transform.hpp"
#include <bit>
#include <cmath>

using namespace frame_misc_harness;
namespace owner = halo2::native_campaign_camera_sample_camera_shake_transform_detail;

namespace original {
using namespace halo2::physics_world_runtime_detail;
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
    const std::uint32_t seed_obj = 0x10010000u;
    const std::uint32_t out_xform = 0x10020000u;
    for (std::uint32_t a = stack - 0x60u; a < stack + 0x40u; a += 4u) m.put(a, std::uint32_t(rng()));
    m.put(0x4f3cd8u, seed_obj);
    m.put(0x46a0d0u, std::bit_cast<std::uint32_t>(1.0f));
    const std::uint32_t seed = std::uint32_t(rng());
    m.put(seed_obj + 4u, seed);
    for (std::uint32_t off = 0; off < 0x34u; off += 4u) m.put(out_xform + off, 0u);
    auto populate_idx = [&](std::uint32_t s) {
        std::uint32_t s1 = s * 0x19660du + 0x3c6ef35fu;
        std::uint32_t idx = ((s1 >> 16) * 0x402u) >> 16;
        std::uint32_t base = 0x44b8e8u + idx * 12u;
        m.put(base + 0u, std::bit_cast<std::uint32_t>(0.57735026f));
        m.put(base + 4u, std::bit_cast<std::uint32_t>(0.57735026f));
        m.put(base + 8u, std::bit_cast<std::uint32_t>(-0.57735026f));
        return s1;
    };
    std::uint32_t s1 = populate_idx(seed);
    populate_idx(s1);
    const unsigned sc = n % 4u;
    const float trans = (sc & 2u) ? (0.05f + float(rng() % 20u) * 0.01f) : 0.0f;
    const float rot = (sc & 1u) ? (0.02f + float(rng() % 30u) * 0.01f) : 0.0f;
    m.put(stack, 0x157220u);
    m.put(stack + 4u, std::bit_cast<std::uint32_t>(trans));
    m.put(stack + 8u, std::bit_cast<std::uint32_t>(rot));
    random_abi(rng, c, stack);
    c.abi.gp[1] = out_xform;
    return c;
}
bool native(WorldState &s) {
    return owner::bridge(s, [](auto &v) { original::native_frame_misc_reference_157010(v); });
}
} // namespace

int main(int argc, char **argv) try {
    const unsigned cases = argc > 1 ? unsigned(std::stoul(argv[1])) : 4000;
    const std::string mode = argc > 2 ? argv[2] : "";
    set_mode(mode, "HALO2_VERIFY_CAMPAIGN_CAMERA_SAMPLE_CAMERA_SHAKE_TRANSFORM");
    std::mt19937 rng(0x157010u + (census_mode ? 1u : 0u) + (mode == "verify" ? 2u : 0u));
    Totals t;
    for (unsigned n = 0; n < cases; ++n) {
        if (!compare(n, author(rng, n), native, original::run_157010, t)) return 1;
    }
    auto fc = author(rng, 3u);
    fc.memory.drop(0x10020000u);
    if (!compare(cases, fc, native, original::run_157010, t)) return 1;
    if (!census_mode) check_refusals(author(rng, 3u), native);
    report(cases, t, owner::coverage().load(), unsigned(owner::branch_count), mode);
    return 0;
} catch (const std::exception &e) {
    std::fprintf(stderr, "%s\n", e.what());
    return 1;
}
