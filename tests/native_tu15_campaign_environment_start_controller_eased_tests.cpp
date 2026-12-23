// Validate native TU1.5 campaign environment start_controller_eased (137C60).
#include "native_tu15_frame_misc_harness.hpp"
#include "campaign/native_tu15_campaign_environment_start_controller_eased.hpp"
#include <cstdio>
#include <cstdlib>
#include <random>
#include <string>

using namespace frame_misc_harness;
namespace owner = halo2::native_campaign_environment_start_controller_eased_detail;
namespace logic = halo2::native_campaign_environment_start_controller_eased;

namespace original {
using namespace halo2::physics_world_runtime_detail;
static void run_137bf0(WorldState &s) {
    log_call(entry_hash(s, 0x137bf0u));
    if (policy == 3u) throw std::runtime_error("Start linear fault");
    s.pop();
    s.gp[4] += 4u;
    s.gp[0] = (policy == 0u) ? 0xffffffffu : 2u;
}
static void dispatch(WorldState &s, std::uint32_t target, std::uint32_t, bool) {
    if (target == 0x137bf0u) { run_137bf0(s); return; }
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
    for (std::uint32_t k = 0; k < 16u; ++k) m.put(stack - 0x20u + k * 4u, std::uint32_t(rng()));
    m.put(stack, 0x00123456u);
    random_abi(rng, c, stack);
    const std::uint32_t bank = 0x20020000u;
    const std::uint32_t scen = 0x20021000u;
    const std::uint32_t arr = 0x20022000u;
    for (std::uint32_t k = 0; k < 40u; ++k) m.put(bank + k * 4u, std::uint32_t(rng()));
    // Note: on miss/early guard, original touches address 0x1cu! Map page 0 cleanly so we test both paths!
    m.put(0x1cu, std::uint32_t(rng() & 0xffu), 1);
    const unsigned shape = n % 6u;
    c.policy = (shape == 0u) ? 0u : ((shape == 1u) ? 3u : 1u);
    m.put(stack + 4u, 0x3f800000u);
    m.put(logic::kEnvControllersPtrAddr, (shape == 2u) ? 0u : bank);
    m.put(logic::kScenarioPtrAddr, scen);
    m.put(scen + 0x3c0u, (shape == 3u) ? 0u : 4u);
    m.put(scen + 0x3c4u, arr);
    for (std::uint32_t i = 0; i < 4u; ++i) m.put(arr + i * 0x18u, (i == 0u) ? 0u : (0x100u + i));
    c.abi.gp[0] = (shape == 4u) ? 0x999u : 0x102u;
    if (n % 23u == 22u && shape == 5u) m.drop(logic::kEnvControllersPtrAddr);
    if (n % 29u == 28u && shape == 5u) m.denied_write = bank + 4u + 2u * 0x20u + 0x1cu;
    return c;
}
bool native(WorldState &s) {
    return owner::bridge(s, [](auto &v) { original::native_frame_misc_reference_137c60(v); },
        [](auto &v, std::uint32_t t, std::uint32_t site) { original::dispatch(v, t, site, false); });
}
void reference(WorldState &s) { original::run_137c60(s); }
} // namespace

int main(int argc, char **argv) try {
    const unsigned cases = argc > 1 ? unsigned(std::stoul(argv[1])) : 4000;
    const std::string mode = argc > 2 ? argv[2] : "";
    set_mode(mode, "HALO2_VERIFY_CAMPAIGN_ENVIRONMENT_START_CONTROLLER_EASED");
    std::mt19937 rng(0x137c60u + (census_mode ? 1u : 0u) + (mode == "verify" ? 2u : 0u));
    Totals t;
    for (unsigned n = 0; n < cases; ++n) if (!compare(n, author(rng, n), native, reference, t)) return 1;
    if (!census_mode) check_refusals(author(rng, 0u), native);
    report(cases, t, owner::coverage().load(), unsigned(owner::branch_count), mode);
    return 0;
} catch (const std::exception &e) { std::fprintf(stderr, "%s\n", e.what()); return 1; }
