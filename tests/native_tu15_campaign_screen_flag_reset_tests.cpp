// Validate native TU1.5 campaign screen active-flag reset (1FCE0)
// against its source body in source_campaign_screen_tu15_generated.cpp.
#include "native_tu15_frame_misc_harness.hpp"
#include "campaign/native_tu15_campaign_screen_flag_reset.hpp"

using namespace frame_misc_harness;
namespace owner = halo2::native_campaign_screen_flag_reset_detail;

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
    const auto stack = 0x20010400u + pick(32u) * 4u;
    for (std::uint32_t at = stack - 0x20u; at < stack + 0x20u; at += 4u)
        m.put(at, std::uint32_t(rng()));
    m.put(stack + 0u, 0x1fd20u);

    const std::uint32_t buf = 0x10020000u + pick(32u) * 4u;
    m.put(buf + 0xa0u, static_cast<std::uint8_t>(1u + pick(254u)), 1);

    if (shape == 0u) {
        m.put(0x515ec0u, 0u);
    } else if (shape == 4u) {
        if (pick(2u) == 0u) {
            m.drop(0x515ec0u);
        } else {
            m.put(0x515ec0u, buf);
            m.drop(buf + 0xa0u);
        }
    } else {
        m.put(0x515ec0u, buf);
    }

    random_abi(rng, c, stack);
    return c;
}

bool native(WorldState &s) {
    return owner::bridge(s, [](auto &v) { original::native_frame_misc_reference_1fce0(v); });
}
void reference(WorldState &s) { original::run_1fce0(s); }
} // namespace

int main(int argc, char **argv) try {
    const unsigned cases = argc > 1 ? unsigned(std::stoul(argv[1])) : 4000;
    const std::string mode = argc > 2 ? argv[2] : "";
    set_mode(mode, "HALO2_VERIFY_CAMPAIGN_SCREEN_FLAG_RESET");
    std::mt19937 rng(0x1fce0u + (census_mode ? 1u : 0u) + (mode == "verify" ? 2u : 0u));
    Totals t;
    for (unsigned n = 0; n < cases; ++n) {
        if (!compare(n, author(rng, n), native, reference, t)) return 1;
    }
    if (!census_mode) check_refusals(author(rng, 1u), native);
    report(cases, t, owner::coverage().load(), unsigned(owner::branch_count), mode);
    return 0;
} catch (const std::exception &e) {
    std::fprintf(stderr, "%s\n", e.what());
    return 1;
}
