// Validate native TU1.5 campaign camera spline coefficient solver (172D70).
#include "native_tu15_frame_misc_harness.hpp"
#include "campaign/native_tu15_campaign_camera_solve_camera_spline_coefficients.hpp"
#include <bit>

using namespace frame_misc_harness;
namespace owner = halo2::native_campaign_camera_solve_camera_spline_coefficients_detail;

namespace original {
using namespace halo2::physics_world_runtime_detail;
static void dispatch(WorldState &s, std::uint32_t target, std::uint32_t site, bool) {
    log_call(entry_hash(s, target));
    (void)s.pop();
    s.gp[0] ^= target;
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
    m.put(0x46a0d0u, std::bit_cast<std::uint32_t>(1.0f));
    m.put(0x46a10cu, std::bit_cast<std::uint32_t>(6.0f));
    m.put(0x46a0e4u, std::bit_cast<std::uint32_t>(3.0f));
    m.put(0x46a0ccu, std::bit_cast<std::uint32_t>(0.5f));
    m.put(0x46a108u, std::bit_cast<std::uint32_t>(15.0f));
    m.put(0x46a2b8u, std::bit_cast<std::uint32_t>(7.0f));
    m.put(0x46a110u, std::bit_cast<std::uint32_t>(10.0f));
    m.put(0x46a120u, std::bit_cast<std::uint32_t>(4.0f));
    m.put(0x46a128u, std::bit_cast<std::uint32_t>(8.0f));
    const std::uint16_t counts[6] = {3, 1, 3, 1, 3, 2};
    for (std::uint32_t i = 0; i < 6u; ++i) m.put(0x47529cu + i * 2u, counts[i], 2);
    for (std::uint32_t off = 0x0u; off < 0x358u; off += 4u) m.put(slot + off, 0u);
    const unsigned sc = n % 4u;
    m.put(slot + 0x8u, sc == 0u ? 0u : 1u, 1);
    m.put(slot + 0xb6u, sc == 2u ? 1u : 0u, 1);
    for (std::uint32_t i = 0; i < 6u; ++i) {
        m.put(slot + 0x9cu + i * 4u, std::bit_cast<std::uint32_t>(sc == 1u ? 0.01f : 0.4f));
    }
    for (std::uint32_t k = 0; k < 13u; ++k) {
        const float v = 0.2f + float(k) * 0.05f;
        m.put(slot + 0x4cu + k * 4u, std::bit_cast<std::uint32_t>(v * 0.5f));
        m.put(slot + 0x180u + k * 4u, std::bit_cast<std::uint32_t>(v));
        m.put(slot + 0x1b4u + k * 4u, std::bit_cast<std::uint32_t>(v * 1.1f));
        m.put(slot + 0x320u + k * 4u, std::bit_cast<std::uint32_t>(v * 0.9f));
    }
    m.put(stack, 0x173050u);
    m.put(stack + 4u, idx);
    random_abi(rng, c, stack);
    return c;
}
bool native(WorldState &s) {
    return owner::bridge(s, [](auto &v) { original::native_frame_misc_reference_172d70(v); },
                         [](auto &v, std::uint32_t t, std::uint32_t site) { original::dispatch(v, t, site, false); });
}
} // namespace

int main(int argc, char **argv) try {
    const unsigned cases = argc > 1 ? unsigned(std::stoul(argv[1])) : 4000;
    const std::string mode = argc > 2 ? argv[2] : "";
    set_mode(mode, "HALO2_VERIFY_CAMPAIGN_CAMERA_SOLVE_CAMERA_SPLINE_COEFFICIENTS");
    std::mt19937 rng(0x172d70u + (census_mode ? 1u : 0u) + (mode == "verify" ? 2u : 0u));
    Totals t;
    for (unsigned n = 0; n < cases; ++n) {
        if (!compare(n, author(rng, n), native, original::run_172d70, t)) return 1;
    }
    auto fc = author(rng, 3u);
    fc.memory.drop(0x4f64a0u);
    if (!compare(cases, fc, native, original::run_172d70, t)) return 1;
    if (!census_mode) check_refusals(author(rng, 3u), native);
    report(cases, t, owner::coverage().load(), unsigned(owner::branch_count), mode);
    return 0;
} catch (const std::exception &e) {
    std::fprintf(stderr, "%s\n", e.what());
    return 1;
}
