// Validate native TU1.5 campaign environment start_controller_linear (137BF0).
#include "native_tu15_frame_misc_harness.hpp"
#include "campaign/native_tu15_campaign_environment_start_controller_linear.hpp"
#include <bit>
#include <cstdio>
#include <cstdlib>
#include <random>
#include <string>

using namespace frame_misc_harness;
namespace owner = halo2::native_campaign_environment_start_controller_linear_detail;
namespace logic = halo2::native_campaign_environment_start_controller_linear;

namespace original {
using namespace halo2::physics_world_runtime_detail;
static void run_137800(WorldState &s) {
    log_call(entry_hash(s, 0x137800u));
    if (policy == 3u) throw std::runtime_error("Find fault");
    s.pop();
    if (policy == 0u) {
        s.gp[0] = 0u;
    } else {
        w(s.memory, s.observe, 0x13785eu, s.gp[0], 4, 2u);
        s.gp[0] = 0x20020000u;
    }
}
static void dispatch(WorldState &s, std::uint32_t target, std::uint32_t, bool) {
    if (target == 0x137800u) { run_137800(s); return; }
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
    const std::uint32_t ctrl = 0x20020000u;
    const std::uint32_t tglob = 0x20021000u;
    for (std::uint32_t k = 0; k < 10u; ++k) m.put(ctrl + k * 4u, std::uint32_t(rng()));
    const unsigned shape = n % 5u;
    c.policy = (shape == 0u) ? 0u : ((shape == 1u) ? 3u : 1u);
    m.put(stack + 4u, (n % 7u == 0u) ? 0x3f800000u : 0x40400000u);
    m.put(logic::kGameTimeGlobalsPtrAddr, (shape == 2u) ? 0u : tglob);
    m.put(tglob + 0u, (shape == 3u) ? 0u : 1u, 1);
    m.put(tglob + 4u, 0x3d088889u);
    m.put(tglob + 8u, 120u + (rng() % 50u));
    if (n % 23u == 22u && shape >= 2u) m.drop(logic::kGameTimeGlobalsPtrAddr);
    if (n % 29u == 28u && shape == 4u) m.denied_write = ctrl + 0x14u;
    return c;
}
bool native(WorldState &s) {
    return owner::bridge(s, [](auto &v) { original::native_frame_misc_reference_137bf0(v); },
        [](auto &v, std::uint32_t t, std::uint32_t site) { original::dispatch(v, t, site, false); });
}
void reference(WorldState &s) { original::run_137bf0(s); }
} // namespace

int main(int argc, char **argv) try {
    const unsigned cases = argc > 1 ? unsigned(std::stoul(argv[1])) : 4000;
    const std::string mode = argc > 2 ? argv[2] : "";
    set_mode(mode, "HALO2_VERIFY_CAMPAIGN_ENVIRONMENT_START_CONTROLLER_LINEAR");
    std::mt19937 rng(0x137bf0u + (census_mode ? 1u : 0u) + (mode == "verify" ? 2u : 0u));
    Totals t;
    for (unsigned n = 0; n < cases; ++n) if (!compare(n, author(rng, n), native, reference, t)) return 1;
    if (!census_mode) check_refusals(author(rng, 0u), native);
    report(cases, t, owner::coverage().load(), unsigned(owner::branch_count), mode);
    return 0;
} catch (const std::exception &e) { std::fprintf(stderr, "%s\n", e.what()); return 1; }
