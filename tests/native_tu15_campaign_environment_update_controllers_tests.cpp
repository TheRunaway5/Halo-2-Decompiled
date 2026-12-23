// Validate native TU1.5 campaign environment update_controllers (1378E0).
#include "native_tu15_frame_misc_harness.hpp"
#include "campaign/native_tu15_campaign_environment_update_controllers.hpp"
#include <bit>
#include <cstdio>
#include <cstdlib>
#include <random>
#include <string>

using namespace frame_misc_harness;
namespace owner = halo2::native_campaign_environment_update_controllers_detail;
namespace logic = halo2::native_campaign_environment_update_controllers;

namespace original {
using namespace halo2::physics_world_runtime_detail;
static void run_137730(WorldState &s) {
    log_call(entry_hash(s, 0x137730u));
    if (policy == 3u) throw std::runtime_error("Ease fault");
    s.pop();
    s.xmm[0] = _mm_set_ss(0.5f);
}
static void dispatch(WorldState &s, std::uint32_t target, std::uint32_t, bool) {
    if (target == 0x137730u) { run_137730(s); return; }
    s.pop();
}
#include "body.inc"
#include "reference.inc"
} // namespace original

namespace {
Case author(std::mt19937 &rng, unsigned n) {
    Case c;
    auto &m = c.memory;
    const std::uint32_t stack = 0x20010800u + (std::uint32_t(rng() % 16u) * 4u);
    for (std::uint32_t k = 0; k < 24u; ++k) m.put(stack - 0x40u + k * 4u, std::uint32_t(rng()));
    m.put(stack, 0x00123456u);
    random_abi(rng, c, stack);
    const std::uint32_t bank = 0x20020000u;
    const std::uint32_t scen = 0x20021000u;
    const std::uint32_t arr = 0x20022000u;
    const std::uint32_t f0 = 0x20023000u;
    const std::uint32_t tglob = 0x20024000u;
    for (std::uint32_t k = 0; k < 64u; ++k) m.put(bank + k * 4u, 0x3f000000u);
    const unsigned shape = n % 7u;
    m.put(stack + 4u, 0x3d088889u); // dt
    m.put(logic::kEnvControllersPtrAddr, (shape == 0u) ? 0u : bank);
    m.put(logic::kScenarioPtrAddr, (shape == 1u) ? 0u : scen);
    m.put(scen + 0x3c0u, (shape == 2u) ? 0u : 3u);
    m.put(scen + 0x3c4u, arr);
    m.put(logic::kGameTimeGlobalsPtrAddr, (shape == 3u) ? 0u : tglob);
    m.put(tglob + 0u, (shape == 4u) ? 0u : 1u, 1);
    m.put(tglob + 4u, 0x3d088889u);
    m.put(tglob + 8u, 100u + (rng() % 50u));
    m.put(logic::kOneFloatAddr, 0x3f800000u);
    m.put(f0, (shape == 5u) ? 3u : 1u, 1);

    for (std::uint32_t i = 0; i < 3u; ++i) {
        const std::uint32_t d = arr + i * 0x18u;
        m.put(d + 0x10u, f0);
        m.put(d + 0x14u, (i == 1u) ? 0u : 0xffffu, 2); // entry 1 references parent 0
        m.put(d + 0x16u, 0xffffu, 2);
        const std::uint32_t sslot = bank + 4u + i * 0x20u;
        m.put(sslot + 0x0u, 0x3f000000u);
        m.put(sslot + 0x4u, 0x00000000u);
        m.put(sslot + 0x8u, 0x3f800000u);
        m.put(sslot + 0xcu, 0x3f800000u); // start_time = 1.0
        m.put(sslot + 0x10u, 0x40000000u);
        m.put(sslot + 0x14u, (i == 2u) ? 0x3f000000u : 0x41200000u); // end_time
        m.put(sslot + 0x18u, 0x3e800000u);
        m.put(sslot + 0x1cu, (i == 0u) ? 3u : ((i == 1u) ? 1u : 0u), 1); // eased, linear, inactive
    }
    if (n % 23u == 22u && shape >= 3u) m.drop(logic::kGameTimeGlobalsPtrAddr);
    if (n % 29u == 28u && shape == 6u) m.denied_write = bank + 4u + 0x1cu;
    return c;
}
bool native(WorldState &s) {
    return owner::bridge(s, [](auto &v) { original::native_frame_misc_reference_1378e0(v); },
        [](auto &v, std::uint32_t t, std::uint32_t site) { original::dispatch(v, t, site, false); });
}
void reference(WorldState &s) { original::run_1378e0(s); }
} // namespace

int main(int argc, char **argv) try {
    const unsigned cases = argc > 1 ? unsigned(std::stoul(argv[1])) : 4000;
    const std::string mode = argc > 2 ? argv[2] : "";
    set_mode(mode, "HALO2_VERIFY_CAMPAIGN_ENVIRONMENT_UPDATE_CONTROLLERS");
    std::mt19937 rng(0x1378e0u + (census_mode ? 1u : 0u) + (mode == "verify" ? 2u : 0u));
    Totals t;
    for (unsigned n = 0; n < cases; ++n) if (!compare(n, author(rng, n), native, reference, t)) return 1;
    if (!census_mode) check_refusals(author(rng, 0u), native);
    report(cases, t, owner::coverage().load(), unsigned(owner::branch_count), mode);
    return 0;
} catch (const std::exception &e) { std::fprintf(stderr, "%s\n", e.what()); return 1; }
