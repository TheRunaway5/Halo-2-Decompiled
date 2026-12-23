// Validate native TU1.5 campaign camera quartic spline evaluation (173250).
#include "native_tu15_frame_misc_harness.hpp"
#include "gameplay/native_tu15_x87_helpers.hpp"
#include "campaign/native_tu15_campaign_camera_evaluate_camera_quartic_splines.hpp"
#include <bit>

using namespace frame_misc_harness;
namespace owner = halo2::native_campaign_camera_evaluate_camera_quartic_splines_detail;

namespace original {
using namespace halo2::physics_world_runtime_detail;
static std::uint32_t native_single_spill(long double x, std::uint16_t &st) { return halo2::native_tu15_x87::single_spill(x, st); }
static long double native_fsin(long double x, std::uint16_t &st) { return halo2::native_tu15_x87::fsin(x, st); }
static long double native_fcos(long double x, std::uint16_t &st) { return halo2::native_tu15_x87::fcos(x, st); }
static long double native_fpatan(long double y, long double x) { return halo2::native_tu15_x87::fpatan(y, x); }
static std::uint64_t native_read64(const halo2::SourcePhysicsContactMemory &mem, std::uint32_t addr) {
    std::array<std::byte, 8> bytes{};
    mem.read(addr, bytes);
    std::uint64_t res = 0;
    for (unsigned i = 0; i < 8u; ++i) res |= std::uint64_t(std::to_integer<unsigned>(bytes[i])) << (i * 8u);
    return res;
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
    for (std::uint32_t a = stack - 0x60u; a < stack + 0x40u; a += 4u) m.put(a, std::uint32_t(rng()));
    m.put(0x4f64a0u, std::bit_cast<std::uint32_t>(0.033333335f));
    const std::uint64_t one_d = std::bit_cast<std::uint64_t>(1.0);
    m.put(0x46a1d0u, std::uint32_t(one_d));
    m.put(0x46a1d4u, std::uint32_t(one_d >> 32));
    m.put(0x46a100u, std::bit_cast<std::uint32_t>(0.5f));
    m.put(0x46a120u, std::bit_cast<std::uint32_t>(0.3333f));
    m.put(0x46a0e4u, std::bit_cast<std::uint32_t>(0.25f));
    m.put(0x46a11cu, std::bit_cast<std::uint32_t>(1.0f));
    const std::uint16_t counts[6] = {1, 3, 1, 3, 3, 2};
    for (std::uint32_t i = 0; i < 6u; ++i) m.put(0x47529cu + i * 2u, counts[i], 2);
    for (std::uint32_t off = 0x0u; off < 0x358u; off += 4u) m.put(slot + off, 0u);
    const unsigned sc = n % 5u;
    for (std::uint32_t k = 0; k < 13u; ++k) {
        const float v = 0.25f + float(k) * 0.1f;
        m.put(slot + 0x1e8u + k * 4u, std::bit_cast<std::uint32_t>(v * 0.1f));
        m.put(slot + 0x21cu + k * 4u, std::bit_cast<std::uint32_t>(v * 0.2f));
        m.put(slot + 0x250u + k * 4u, std::bit_cast<std::uint32_t>(v * 0.3f));
        m.put(slot + 0x284u + k * 4u, std::bit_cast<std::uint32_t>(v * 0.4f));
        m.put(slot + 0x2b8u + k * 4u, std::bit_cast<std::uint32_t>(v * 0.5f));
        m.put(slot + 0x320u + k * 4u, std::bit_cast<std::uint32_t>(v * 0.6f));
    }
    if (sc == 0u) {
        for (std::uint32_t i = 0; i < 6u; ++i) m.put(slot + 0x9cu + i * 4u, std::bit_cast<std::uint32_t>(0.5f));
    } else if (sc == 1u) {
        m.put(slot + 0x8u, 1u);
        for (std::uint32_t i = 0; i < 6u; ++i) m.put(slot + 0x94u + i, 2u, 1);
    } else if (sc == 2u) {
        m.put(slot + 0x8u, 9u);
    } else if (sc == 3u) {
        m.put(slot + 0x8u, 1u);
    } else {
        m.put(slot + 0x8u, 0u);
    }
    m.put(stack, 0x173490u);
    random_abi(rng, c, stack);
    c.abi.gp[0] = idx;
    if (sc == 1u && ((n / 5u) & 1u)) c.abi.eflags |= 0x400u;
    return c;
}
bool native(WorldState &s) {
    return owner::bridge(s, [](auto &v) { original::native_frame_misc_reference_173250(v); });
}
} // namespace

int main(int argc, char **argv) try {
    const unsigned cases = argc > 1 ? unsigned(std::stoul(argv[1])) : 4000;
    const std::string mode = argc > 2 ? argv[2] : "";
    set_mode(mode, "HALO2_VERIFY_CAMPAIGN_CAMERA_EVALUATE_CAMERA_QUARTIC_SPLINES");
    std::mt19937 rng(0x173250u + (census_mode ? 1u : 0u) + (mode == "verify" ? 2u : 0u));
    Totals t;
    for (unsigned n = 0; n < cases; ++n) {
        if (!compare(n, author(rng, n), native, original::run_173250, t)) return 1;
    }
    auto fc = author(rng, 0u);
    fc.memory.drop(0x4f64a0u);
    if (!compare(cases, fc, native, original::run_173250, t)) return 1;
    if (!census_mode) check_refusals(author(rng, 0u), native);
    report(cases, t, owner::coverage().load(), unsigned(owner::branch_count), mode);
    return 0;
} catch (const std::exception &e) {
    std::fprintf(stderr, "%s\n", e.what());
    return 1;
}
