// Validate native TU1.5 campaign camera cubic spline evaluation (173050).
#include "native_tu15_frame_misc_harness.hpp"
#include "campaign/native_tu15_campaign_camera_evaluate_camera_cubic_splines.hpp"
#include <bit>

using namespace frame_misc_harness;
namespace owner = halo2::native_campaign_camera_evaluate_camera_cubic_splines_detail;

namespace original {
using namespace halo2::physics_world_runtime_detail;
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
    m.put(0x46a118u, std::bit_cast<std::uint32_t>(0.5f));
    m.put(0x46a124u, std::bit_cast<std::uint32_t>(0.25f));
    m.put(0x46a10cu, std::bit_cast<std::uint32_t>(0.125f));
    m.put(0x46a11cu, std::bit_cast<std::uint32_t>(1.0f));
    const std::uint16_t counts[6] = {1, 3, 1, 3, 3, 2};
    for (std::uint32_t i = 0; i < 6u; ++i) {
        m.put(0x47529cu + i * 2u, counts[i], 2);
        m.put(0x44eab8u + i * 4u, std::bit_cast<std::uint32_t>(2.0f));
    }
    for (std::uint32_t off = 0x90u; off < 0x2d0u; off += 4u) m.put(slot + off, 0u);
    const unsigned sc = n % 4u;
    for (std::uint32_t i = 0; i < 6u; ++i) {
        float tv = (sc == 0u) ? 0.01f : (0.5f + float(i % 2u) * 0.25f);
        m.put(slot + 0x9cu + i * 4u, std::bit_cast<std::uint32_t>(tv));
    }
    for (std::uint32_t k = 0; k < 13u; ++k) {
        float v = (sc == 2u) ? 3.5f : ((sc == 3u) ? -3.5f : 0.25f);
        m.put(slot + 0x1e8u + k * 4u, std::bit_cast<std::uint32_t>(v * 0.2f));
        m.put(slot + 0x21cu + k * 4u, std::bit_cast<std::uint32_t>(v * 0.3f));
        m.put(slot + 0x250u + k * 4u, std::bit_cast<std::uint32_t>(v * 0.4f));
        m.put(slot + 0x284u + k * 4u, std::bit_cast<std::uint32_t>(v));
    }
    m.put(stack, 0x173250u);
    random_abi(rng, c, stack);
    c.abi.gp[0] = idx;
    if (sc == 0u && ((n >> 2) & 1u)) {
        // Also verify DF=1 for rep stosd/stosb on expired path with safe buffer below slot+0x1b4!
        for (std::uint32_t off = 0x160u; off < 0x1b4u; off += 4u) m.put(slot + off, 0u);
        c.abi.eflags |= 0x400u;
    }
    return c;
}
bool native(WorldState &s) {
    return owner::bridge(s, [](auto &v) { original::native_frame_misc_reference_173050(v); });
}
} // namespace

int main(int argc, char **argv) try {
    const unsigned cases = argc > 1 ? unsigned(std::stoul(argv[1])) : 4000;
    const std::string mode = argc > 2 ? argv[2] : "";
    set_mode(mode, "HALO2_VERIFY_CAMPAIGN_CAMERA_EVALUATE_CAMERA_CUBIC_SPLINES");
    std::mt19937 rng(0x173050u + (census_mode ? 1u : 0u) + (mode == "verify" ? 2u : 0u));
    Totals t;
    for (unsigned n = 0; n < cases; ++n) {
        if (!compare(n, author(rng, n), native, original::run_173050, t)) return 1;
    }
    auto fc = author(rng, 1u);
    fc.memory.drop(0x4f64a0u);
    if (!compare(cases, fc, native, original::run_173050, t)) return 1;
    if (!census_mode) check_refusals(author(rng, 1u), native);
    report(cases, t, owner::coverage().load(), unsigned(owner::branch_count), mode);
    return 0;
} catch (const std::exception &e) {
    std::fprintf(stderr, "%s\n", e.what());
    return 1;
}
