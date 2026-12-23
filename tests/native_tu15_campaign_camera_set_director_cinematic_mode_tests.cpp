// Validate native TU1.5 campaign director cinematic camera mode switch (158560).
#include "native_tu15_frame_misc_harness.hpp"
#include "campaign/native_tu15_campaign_camera_set_director_cinematic_mode.hpp"
#include <bit>

using namespace frame_misc_harness;
namespace owner = halo2::native_campaign_camera_set_director_cinematic_mode_detail;

namespace original {
using namespace halo2::physics_world_runtime_detail;
static void run_158340(WorldState &s) {
    log_call(entry_hash(s, 0x158340u));
    (void)s.pop();
    const std::uint32_t out_ptr = r(s.memory, s.gp[4], 4);
    s.gp[4] += 4u;
    const bool is_unit = (s.gp[3] != 0xffffffffu && (s.gp[3] & 1u) != 0u);
    w(s.memory, s.observe, 0x158340u, out_ptr, 2, is_unit ? 0x12u : 0x34u);
    s.gp[0] = is_unit ? 1u : 2u;
}
static void run_158900(WorldState &s) {
    log_call(entry_hash(s, 0x158900u));
    (void)s.pop();
    s.gp[4] += 4u;
    s.gp[0] ^= s.gp[2];
}
#include "body.inc"
#include "reference.inc"
} // namespace original

namespace {
Case author(std::mt19937 &rng, unsigned n) {
    Case c;
    auto &m = c.memory;
    const std::uint32_t stack = 0x20010800u + (rng() % 8u) * 4u;
    const std::uint32_t dstate = 0x10010000u;
    const std::uint32_t pmap = 0x10020000u;
    const std::uint32_t ptbl = 0x10030000u;
    const std::uint32_t pdata = 0x10040000u;
    const std::uint32_t scam = 0x10050000u;
    for (std::uint32_t a = stack - 0x60u; a < stack + 0x40u; a += 4u) m.put(a, std::uint32_t(rng()));
    m.put(0x4f5504u, dstate);
    m.put(0x46a0d0u, std::bit_cast<std::uint32_t>(1.0f));
    m.put(0x4f54f0u, pmap);
    m.put(0x4f54f4u, ptbl);
    m.put(ptbl + 0x44u, pdata);
    m.put(0x51df6cu, scam);
    m.put(dstate, 0u);
    m.put(scam, 0u);
    for (std::uint32_t a = 0x4f5520u; a < 0x4f5b40u; a += 4u) m.put(a, 0u);
    const unsigned sc = n % 3u;
    for (std::uint32_t i = 0; i < 4u; ++i) {
        m.put(pmap + 0xcu + i * 4u, (sc == 2u && i == 0u) ? 0xffffffffu : i);
        m.put(pdata + i * 0x21cu + 0x2cu, (sc == 1u) ? (0x101u | (i << 4)) : (0x100u | (i << 4)));
    }
    m.put(stack, 0x158690u);
    m.put(stack + 4u, sc == 0u ? 1u : 0u);
    random_abi(rng, c, stack);
    return c;
}
bool native(WorldState &s) {
    return owner::bridge(s, [](auto &v) { original::native_frame_misc_reference_158560(v); },
                         [](auto &v, std::uint32_t t, std::uint32_t) {
                             if (t == 0x158340u) original::run_158340(v);
                             else original::run_158900(v);
                         });
}
} // namespace

int main(int argc, char **argv) try {
    const unsigned cases = argc > 1 ? unsigned(std::stoul(argv[1])) : 4000;
    const std::string mode = argc > 2 ? argv[2] : "";
    set_mode(mode, "HALO2_VERIFY_CAMPAIGN_CAMERA_SET_DIRECTOR_CINEMATIC_MODE");
    std::mt19937 rng(0x158560u + (census_mode ? 1u : 0u) + (mode == "verify" ? 2u : 0u));
    Totals t;
    for (unsigned n = 0; n < cases; ++n) {
        if (!compare(n, author(rng, n), native, original::run_158560, t)) return 1;
    }
    auto fc = author(rng, 1u);
    fc.memory.drop(0x10040000u);
    if (!compare(cases, fc, native, original::run_158560, t)) return 1;
    if (!census_mode) check_refusals(author(rng, 1u), native);
    report(cases, t, owner::coverage().load(), unsigned(owner::branch_count), mode);
    return 0;
} catch (const std::exception &e) {
    std::fprintf(stderr, "%s\n", e.what());
    return 1;
}
