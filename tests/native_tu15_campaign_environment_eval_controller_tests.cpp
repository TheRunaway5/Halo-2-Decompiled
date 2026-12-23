// Validate native TU1.5 campaign environment eval_controller (137AC0, self-recursive!).
#include "native_tu15_frame_misc_harness.hpp"
#include "campaign/native_tu15_campaign_environment_eval_controller.hpp"
#include <bit>
#include <cstdio>
#include <cstdlib>
#include <random>
#include <string>

using namespace frame_misc_harness;
namespace owner = halo2::native_campaign_environment_eval_controller_detail;
namespace logic = halo2::native_campaign_environment_eval_controller;

namespace original {
using namespace halo2::physics_world_runtime_detail;
static void dispatch(WorldState &s, std::uint32_t target, std::uint32_t site, bool) {
    log_call(mix(entry_hash(s, target), site));
    if (policy == 3u && target == 0x13de70u) throw std::runtime_error("Curve fault");
    s.pop();
    s.gp[4] += 8u;
    s.xmm[0] = _mm_set_ss((policy == 0u) ? -0.25f : ((policy == 1u) ? 0.5f : 1.5f));
}
#include "body.inc"
#include "reference.inc"
} // namespace original

namespace {
Case author(std::mt19937 &rng, unsigned n) {
    Case c;
    auto &m = c.memory;
    const std::uint32_t stack = 0x20010800u + (std::uint32_t(rng() % 16u) * 4u);
    for (std::uint32_t k = 0; k < 32u; ++k) m.put(stack - 0x60u + k * 4u, std::uint32_t(rng()));
    m.put(stack, 0x00123456u);
    random_abi(rng, c, stack);
    const std::uint32_t bank = 0x20020000u;
    const std::uint32_t scen = 0x20021000u;
    const std::uint32_t arr = 0x20022000u;
    const std::uint32_t cdata = 0x20023000u;
    for (std::uint32_t k = 0; k < 40u; ++k) m.put(bank + k * 4u, 0x3f000000u);
    const unsigned shape = n % 6u;
    // shape 0: bank+idx*32+4 == 0 (null ctrl via bank = -4, idx = 0)
    m.put(logic::kEnvControllersPtrAddr, (shape == 0u) ? 0xfffffffcu : bank);
    m.put(logic::kScenarioPtrAddr, scen);
    m.put(scen + 0x3c0u, 3u);
    m.put(scen + 0x3c4u, arr);
    m.put(logic::kOneFloatAddr, 0x3f800000u);

    m.put(stack + 4u, 0u); // idx = 0
    m.put(stack + 8u, 0x3e800000u); // input_val

    // Entry 0..2
    for (std::uint32_t i = 0; i < 3u; ++i) {
        const std::uint32_t d = arr + i * 0x18u;
        m.put(d + 0x10u, cdata);
        m.put(d + 0x14u, 0xffffu, 2);
        m.put(d + 0x16u, 0xffffu, 2);
    }
    if (shape == 1u) {
        m.put(arr + 0x16u, 0xffffu, 2); // no parent -> scalar
    } else if (shape == 2u) {
        m.put(arr + 0x16u, 1u, 2);
        m.put(arr + 0x18u + 0x16u, 2u, 2); // parent 1 has grandparent 2 -> skipped_grandparent
    } else if (shape == 3u) {
        m.put(arr + 0x16u, 1u, 2); // parent 1 has no grandparent; flags 0x10 -> range_raw
        m.put(cdata + 1u, 0x10u, 1);
    } else {
        m.put(arr + 0x16u, 1u, 2); // parent 1 has no grandparent; flags 0 -> range_lerp
        m.put(cdata + 1u, 0x00u, 1);
    }
    m.put(cdata + 4u, 0x3e800000u);
    m.put(cdata + 8u, 0x3f800000u);
    if (n % 23u == 22u && shape >= 3u) m.drop(cdata);
    return c;
}
bool native(WorldState &s) {
    return owner::bridge(s, [](auto &v) { original::native_frame_misc_reference_137ac0(v); },
        [](auto &v, std::uint32_t t, std::uint32_t site) {
            if (t == 0x137ac0u) { if (!native(v)) original::run_137ac0(v); return; }
            original::dispatch(v, t, site, false);
        });
}
void reference(WorldState &s) { original::run_137ac0(s); }
} // namespace

int main(int argc, char **argv) try {
    const unsigned cases = argc > 1 ? unsigned(std::stoul(argv[1])) : 4000;
    const std::string mode = argc > 2 ? argv[2] : "";
    set_mode(mode, "HALO2_VERIFY_CAMPAIGN_ENVIRONMENT_EVAL_CONTROLLER");
    std::mt19937 rng(0x137ac0u + (census_mode ? 1u : 0u) + (mode == "verify" ? 2u : 0u));
    Totals t;
    for (unsigned n = 0; n < cases; ++n) if (!compare(n, author(rng, n), native, reference, t)) return 1;
    if (!census_mode) check_refusals(author(rng, 0u), native);
    report(cases, t, owner::coverage().load(), unsigned(owner::branch_count), mode);
    return 0;
} catch (const std::exception &e) { std::fprintf(stderr, "%s\n", e.what()); return 1; }
