// Validate native TU1.5 campaign environment find_controller (137800).
#include "native_tu15_frame_misc_harness.hpp"
#include "campaign/native_tu15_campaign_environment_find_controller.hpp"
#include <cstdio>
#include <cstdlib>
#include <random>
#include <string>

using namespace frame_misc_harness;
namespace owner = halo2::native_campaign_environment_find_controller_detail;
namespace logic = halo2::native_campaign_environment_find_controller;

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
    for (std::uint32_t k = 0; k < 16u; ++k) m.put(stack - 0x20u + k * 4u, std::uint32_t(rng()));
    m.put(stack, 0x00123456u);
    random_abi(rng, c, stack);
    const std::uint32_t bank = 0x20020000u;
    const std::uint32_t scen = 0x20021000u;
    const std::uint32_t arr = 0x20022000u;
    const std::uint32_t out = 0x20023000u;
    m.put(bank, 0u);
    m.put(out, 0u);
    const unsigned shape = n % 8u;
    m.put(logic::kEnvControllersPtrAddr, (shape == 0u) ? 0u : bank);
    m.put(logic::kScenarioPtrAddr, (shape == 1u) ? 0u : scen);
    m.put(scen + 0x3c0u, (shape == 2u) ? 0u : 4u);
    m.put(scen + 0x3c4u, arr);
    for (std::uint32_t i = 0; i < 4u; ++i) {
        m.put(arr + i * 0x18u, (i == 0u) ? 0u : (0x100u + i));
    }
    c.abi.gp[0] = (shape % 2u == 0u) ? 0u : out; // out_idx_ptr
    c.abi.gp[3] = (shape == 3u) ? 0u : ((shape >= 4u && shape < 6u) ? 0x102u : 0x999u); // target_id
    if (n % 23u == 22u) m.drop(logic::kEnvControllersPtrAddr);
    if (n % 29u == 28u && shape == 5u) m.denied_write = out;
    return c;
}
bool native(WorldState &s) { return owner::bridge(s, [](auto &v) { original::native_frame_misc_reference_137800(v); }); }
void reference(WorldState &s) { original::run_137800(s); }
} // namespace

int main(int argc, char **argv) try {
    const unsigned cases = argc > 1 ? unsigned(std::stoul(argv[1])) : 4000;
    const std::string mode = argc > 2 ? argv[2] : "";
    set_mode(mode, "HALO2_VERIFY_CAMPAIGN_ENVIRONMENT_FIND_CONTROLLER");
    std::mt19937 rng(0x137800u + (census_mode ? 1u : 0u) + (mode == "verify" ? 2u : 0u));
    Totals t;
    for (unsigned n = 0; n < cases; ++n) if (!compare(n, author(rng, n), native, reference, t)) return 1;
    if (!census_mode) check_refusals(author(rng, 0u), native);
    report(cases, t, owner::coverage().load(), unsigned(owner::branch_count), mode);
    return 0;
} catch (const std::exception &e) { std::fprintf(stderr, "%s\n", e.what()); return 1; }
