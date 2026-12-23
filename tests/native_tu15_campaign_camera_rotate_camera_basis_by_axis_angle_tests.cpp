// Validate native TU1.5 campaign camera axis-angle basis rotation (173BD0).
#include "native_tu15_frame_misc_harness.hpp"
#include "gameplay/native_tu15_x87_helpers.hpp"
#include "campaign/native_tu15_campaign_camera_rotate_camera_basis_by_axis_angle.hpp"
#include <bit>

using namespace frame_misc_harness;
namespace owner = halo2::native_campaign_camera_rotate_camera_basis_by_axis_angle_detail;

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
    const std::uint32_t axis = 0x10010000u;
    const std::uint32_t up = 0x10020000u;
    const std::uint32_t fwd = 0x10030000u;
    for (std::uint32_t a = stack - 0x60u; a < stack + 0x40u; a += 4u) m.put(a, std::uint32_t(rng()));
    m.put(0x46a0d0u, std::bit_cast<std::uint32_t>(1.0f));
    const unsigned sc = n % 3u;
    if (sc == 0u) {
        m.put(0x46a0ecu, std::bit_cast<std::uint32_t>(1.0e-4f));
        m.put(0x46a0e8u, std::bit_cast<std::uint32_t>(0.0f));
        m.put(axis + 0u, std::bit_cast<std::uint32_t>(1.0e-6f));
        m.put(axis + 4u, std::bit_cast<std::uint32_t>(0.0f));
        m.put(axis + 8u, std::bit_cast<std::uint32_t>(0.0f));
    } else if (sc == 1u) {
        // Trigger second guard: angle > eps but equals kZeroFloatConst
        m.put(0x46a0ecu, std::bit_cast<std::uint32_t>(1.0e-4f));
        m.put(0x46a0e8u, std::bit_cast<std::uint32_t>(0.5f));
        m.put(axis + 0u, std::bit_cast<std::uint32_t>(0.5f));
        m.put(axis + 4u, std::bit_cast<std::uint32_t>(0.0f));
        m.put(axis + 8u, std::bit_cast<std::uint32_t>(0.0f));
    } else {
        m.put(0x46a0ecu, std::bit_cast<std::uint32_t>(1.0e-4f));
        m.put(0x46a0e8u, std::bit_cast<std::uint32_t>(0.0f));
        m.put(axis + 0u, std::bit_cast<std::uint32_t>(0.1f + float(rng() % 50u) * 0.01f));
        m.put(axis + 4u, std::bit_cast<std::uint32_t>(-0.2f + float(rng() % 40u) * 0.01f));
        m.put(axis + 8u, std::bit_cast<std::uint32_t>(0.05f + float(rng() % 30u) * 0.01f));
    }
    m.put(fwd + 0u, std::bit_cast<std::uint32_t>(1.0f));
    m.put(fwd + 4u, std::bit_cast<std::uint32_t>(0.2f));
    m.put(fwd + 8u, std::bit_cast<std::uint32_t>(-0.1f));
    m.put(up + 0u, std::bit_cast<std::uint32_t>(0.0f));
    m.put(up + 4u, std::bit_cast<std::uint32_t>(0.1f));
    m.put(up + 8u, std::bit_cast<std::uint32_t>(1.0f));
    m.put(stack, 0x173e30u);
    random_abi(rng, c, stack);
    c.abi.gp[0] = axis;
    c.abi.gp[1] = up;
    c.abi.gp[2] = fwd;
    return c;
}
bool native(WorldState &s) {
    return owner::bridge(s, [](auto &v) { original::native_frame_misc_reference_173bd0(v); });
}
} // namespace

int main(int argc, char **argv) try {
    const unsigned cases = argc > 1 ? unsigned(std::stoul(argv[1])) : 4000;
    const std::string mode = argc > 2 ? argv[2] : "";
    set_mode(mode, "HALO2_VERIFY_CAMPAIGN_CAMERA_ROTATE_CAMERA_BASIS_BY_AXIS_ANGLE");
    std::mt19937 rng(0x173bd0u + (census_mode ? 1u : 0u) + (mode == "verify" ? 2u : 0u));
    Totals t;
    for (unsigned n = 0; n < cases; ++n) {
        if (!compare(n, author(rng, n), native, original::run_173bd0, t)) return 1;
    }
    auto fc = author(rng, 2u);
    fc.memory.drop(0x10010000u);
    if (!compare(cases, fc, native, original::run_173bd0, t)) return 1;
    if (!census_mode) check_refusals(author(rng, 2u), native);
    report(cases, t, owner::coverage().load(), unsigned(owner::branch_count), mode);
    return 0;
} catch (const std::exception &e) {
    std::fprintf(stderr, "%s\n", e.what());
    return 1;
}
