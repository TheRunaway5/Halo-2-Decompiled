// Validate native TU1.5 campaign environment init_one_constant (3811B0).
#include "native_tu15_frame_misc_harness.hpp"
#include "campaign/native_tu15_campaign_environment_init_one_constant.hpp"
#include <cstdio>
#include <cstdlib>
#include <random>
#include <string>

using namespace frame_misc_harness;
namespace owner = halo2::native_campaign_environment_init_one_constant_detail;
namespace logic = halo2::native_campaign_environment_init_one_constant;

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
    m.put(stack, 0x00123456u);
    random_abi(rng, c, stack);
    std::mt19937_64 f(rng());
    m.put(logic::kOneConstAddr, (n % 4u == 0u) ? special_float(f) : 0x3f800000u);
    m.put(logic::kEnvScaleGlobalAddr, std::uint32_t(rng()));
    if (n % 23u == 22u) m.drop(logic::kOneConstAddr);
    if (n % 29u == 28u) m.denied_write = logic::kEnvScaleGlobalAddr;
    return c;
}
bool native(WorldState &s) { return owner::bridge(s, [](auto &v) { original::native_frame_misc_reference_3811b0(v); }); }
void reference(WorldState &s) { original::run_3811b0(s); }
} // namespace

int main(int argc, char **argv) try {
    const unsigned cases = argc > 1 ? unsigned(std::stoul(argv[1])) : 4000;
    const std::string mode = argc > 2 ? argv[2] : "";
    set_mode(mode, "HALO2_VERIFY_CAMPAIGN_ENVIRONMENT_INIT_ONE_CONSTANT");
    std::mt19937 rng(0x3811b0u + (census_mode ? 1u : 0u) + (mode == "verify" ? 2u : 0u));
    Totals t;
    for (unsigned n = 0; n < cases; ++n) if (!compare(n, author(rng, n), native, reference, t)) return 1;
    if (!census_mode) check_refusals(author(rng, 0u), native);
    report(cases, t, owner::coverage().load(), unsigned(owner::branch_count), mode);
    return 0;
} catch (const std::exception &e) { std::fprintf(stderr, "%s\n", e.what()); return 1; }
