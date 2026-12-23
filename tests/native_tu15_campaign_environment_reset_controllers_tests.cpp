// Validate native TU1.5 campaign environment reset_controllers (1378C0).
#include "native_tu15_frame_misc_harness.hpp"
#include "campaign/native_tu15_campaign_environment_reset_controllers.hpp"
#include <cstdio>
#include <cstdlib>
#include <random>
#include <string>

using namespace frame_misc_harness;
namespace owner = halo2::native_campaign_environment_reset_controllers_detail;
namespace logic = halo2::native_campaign_environment_reset_controllers;

namespace original {
using namespace halo2::physics_world_runtime_detail;
#include "body.inc"
#include "reference.inc"
} // namespace original

namespace {
Case author(std::mt19937 &rng, unsigned n) {
    Case c;
    auto &m = c.memory;
    const std::uint32_t stack = 0x20010800u + (std::uint32_t(rng() % 16u) * 4u);
    m.put(stack - 4u, 0u);
    m.put(stack, 0x00123456u);
    random_abi(rng, c, stack);
    const std::uint32_t bank = 0x20020800u;
    for (std::uint32_t k = 0; k < 0x180u; ++k) m.put(bank - 0x240u + k * 4u, std::uint32_t(rng()));
    const unsigned shape = n % 3u;
    if (shape == 0u) {
        m.put(logic::kEnvControllersPtrAddr, 0u);
    } else if (shape == 1u) {
        m.put(logic::kEnvControllersPtrAddr, bank);
        c.abi.eflags &= ~0x400u;
    } else {
        m.put(logic::kEnvControllersPtrAddr, bank);
        c.abi.eflags |= 0x400u;
    }
    if (n % 23u == 22u) m.drop(logic::kEnvControllersPtrAddr);
    if (n % 29u == 28u && shape != 0u) m.denied_write = bank + ((shape == 1u) ? 16u : (0u - 16u));
    return c;
}
bool native(WorldState &s) { return owner::bridge(s, [](auto &v) { original::native_frame_misc_reference_1378c0(v); }); }
void reference(WorldState &s) { original::run_1378c0(s); }
} // namespace

int main(int argc, char **argv) try {
    const unsigned cases = argc > 1 ? unsigned(std::stoul(argv[1])) : 4000;
    const std::string mode = argc > 2 ? argv[2] : "";
    set_mode(mode, "HALO2_VERIFY_CAMPAIGN_ENVIRONMENT_RESET_CONTROLLERS");
    std::mt19937 rng(0x1378c0u + (census_mode ? 1u : 0u) + (mode == "verify" ? 2u : 0u));
    Totals t;
    for (unsigned n = 0; n < cases; ++n) if (!compare(n, author(rng, n), native, reference, t)) return 1;
    if (!census_mode) check_refusals(author(rng, 0u), native);
    report(cases, t, owner::coverage().load(), unsigned(owner::branch_count), mode);
    return 0;
} catch (const std::exception &e) { std::fprintf(stderr, "%s\n", e.what()); return 1; }
