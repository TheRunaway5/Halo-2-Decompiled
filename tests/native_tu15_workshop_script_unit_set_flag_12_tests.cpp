// Validate native TU1.5 workshop script unit flag toggle (11DB00).
#include "native_tu15_frame_misc_harness.hpp"
#include "campaign/scripting/native_tu15_workshop_script_unit_set_flag_12.hpp"

using namespace frame_misc_harness;
namespace owner = halo2::native_workshop_script_unit_set_flag_12_detail;

namespace original {
using namespace halo2::physics_world_runtime_detail;
#include "body.inc"
#include "reference.inc"
} // namespace original

namespace {
Case author(std::mt19937 &rng, unsigned n) {
    Case c;
    auto &m = c.memory;
    const auto pick = [&](std::uint32_t k) { return std::uint32_t(rng() % k); };
    const unsigned shape = n % 5u;
    const auto stack = 0x20010800u + pick(32u) * 4u;
    constexpr std::uint32_t tbl = 0x20020000u, data = 0x20021000u, unit = 0x20022000u;
    for (std::uint32_t at = stack - 0x40u; at < stack + 0x20u; at += 4u) m.put(at, std::uint32_t(rng()));
    m.put(stack, 0x11dc00u);
    m.put(stack + 4u, shape == 1u ? 0u : 1u);
    m.put(0x4ecbd0u, tbl);
    m.put(tbl + 0x44u, data);
    m.put(data + 5u * 12u + 8u, unit);
    m.put(unit + 0x134u, std::uint32_t(rng()));
    if (shape == 3u) m.drop(unit + 0x134u);
    if (shape == 4u) m.denied_write = unit + 0x134u;
    random_abi(rng, c, stack);
    c.abi.gp[0] = (shape == 0u) ? 0xffffffffu : 0x00020005u;
    return c;
}

bool native(WorldState &s) {
    return owner::bridge(s, [](auto &v) { original::native_frame_misc_reference_11db00(v); });
}
void reference(WorldState &s) { original::run_11db00(s); }
} // namespace

int main(int argc, char **argv) try {
    const unsigned cases = argc > 1 ? unsigned(std::stoul(argv[1])) : 4000;
    const std::string mode = argc > 2 ? argv[2] : "";
    set_mode(mode, "HALO2_VERIFY_WORKSHOP_SCRIPT_UNIT_SET_FLAG_12");
    std::mt19937 rng(0x11db00u + (census_mode ? 1u : 0u) + (mode == "verify" ? 2u : 0u));
    Totals t;
    for (unsigned n = 0; n < cases; ++n) {
        if (!compare(n, author(rng, n), native, reference, t)) return 1;
    }
    if (!census_mode) check_refusals(author(rng, 2u), native);
    report(cases, t, owner::coverage().load(), unsigned(owner::branch_count), mode);
    return 0;
} catch (const std::exception &e) {
    std::fprintf(stderr, "%s\n", e.what());
    return 1;
}
