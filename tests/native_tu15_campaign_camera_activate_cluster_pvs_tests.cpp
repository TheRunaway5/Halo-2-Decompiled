// Validate native TU1.5 campaign camera cluster PVS activation (3F440).
#include "native_tu15_frame_misc_harness.hpp"
#include "campaign/native_tu15_campaign_camera_activate_cluster_pvs.hpp"

using namespace frame_misc_harness;
namespace owner = halo2::native_campaign_camera_activate_cluster_pvs_detail;

namespace original {
using namespace halo2::physics_world_runtime_detail;
static void dispatch(WorldState &s, std::uint32_t target, std::uint32_t site, bool) {
    log_call(entry_hash(s, target));
    (void)s.pop();
    const std::uint32_t ptr = r(s.memory, s.gp[4], 4);
    s.gp[4] += 4u;
    w(s.memory, s.observe, site, ptr, 4, (ptr ^ s.gp[7]) + 1u);
    s.gp[0] ^= ptr;
}
#include "body.inc"
#include "reference.inc"
} // namespace original

namespace {
Case author(std::mt19937 &rng, unsigned n) {
    Case c;
    auto &m = c.memory;
    const std::uint32_t stack = 0x20010800u + (rng() % 8u) * 4u;
    const std::uint32_t bsp = 0x10010000u;
    const std::uint32_t pvs = 0x10020000u;
    const std::uint32_t clusters = 0x10030000u;
    for (std::uint32_t a = stack - 0x60u; a < stack + 0x40u; a += 4u) m.put(a, std::uint32_t(rng()));
    m.put(0x4ecc18u, bsp);
    m.put(bsp + 0x58u, pvs);
    m.put(bsp + 0xa0u, clusters);
    const unsigned sc = n % 4u;
    const std::uint32_t count = (sc == 1u) ? 0u : ((rng() % 8u) + 1u);
    m.put(bsp + 0x9cu, count);
    for (std::uint32_t i = 0; i < 16u; ++i) {
        m.put(pvs + i * 4u, sc == 2u ? 0u : (std::uint32_t(rng()) | 1u));
        m.put(clusters + i * 0xb0u + 0x84u, 0u);
    }
    m.put(stack, 0x3f4f0u);
    random_abi(rng, c, stack);
    c.abi.gp[0] = (sc == 0u) ? 0xffffffffu : (rng() % (count > 0u ? count : 4u));
    return c;
}
bool native(WorldState &s) {
    return owner::bridge(s, [](auto &v) { original::native_frame_misc_reference_3f440(v); },
                         [](auto &v, std::uint32_t t, std::uint32_t site) { original::dispatch(v, t, site, false); });
}
} // namespace

int main(int argc, char **argv) try {
    const unsigned cases = argc > 1 ? unsigned(std::stoul(argv[1])) : 4000;
    const std::string mode = argc > 2 ? argv[2] : "";
    set_mode(mode, "HALO2_VERIFY_CAMPAIGN_CAMERA_ACTIVATE_CLUSTER_PVS");
    std::mt19937 rng(0x3f440u + (census_mode ? 1u : 0u) + (mode == "verify" ? 2u : 0u));
    Totals t;
    for (unsigned n = 0; n < cases; ++n) {
        if (!compare(n, author(rng, n), native, original::run_3f440, t)) return 1;
    }
    auto fc = author(rng, 3u);
    fc.memory.drop(0x10020000u);
    if (!compare(cases, fc, native, original::run_3f440, t)) return 1;
    if (!census_mode) check_refusals(author(rng, 3u), native);
    report(cases, t, owner::coverage().load(), unsigned(owner::branch_count), mode);
    return 0;
} catch (const std::exception &e) {
    std::fprintf(stderr, "%s\n", e.what());
    return 1;
}
