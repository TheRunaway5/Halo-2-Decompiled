// Validate native TU1.5 game options flag +0x1120 query (13B2E0).
#include "native_tu15_frame_misc_harness.hpp"
#include "rendering/native_tu15_game_options_flag_1120_query.hpp"

using namespace frame_misc_harness;
namespace owner = halo2::native_game_options_flag_1120_query_detail;

namespace original {
using namespace halo2::physics_world_runtime_detail;
using frame_misc_harness::sign_extend;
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
    constexpr std::uint32_t opts = 0x20020000u;

    m.put(stack, 0x13b300u);
    m.put(0x4f3218u, (shape == 0u) ? 0u : opts);
    m.put(opts + 0x1120u, (shape == 1u) ? 0u : (1u + pick(254u)), 1);
    if (shape == 3u) m.drop(0x4f3218u);
    else if (shape == 4u) m.drop(opts + 0x1120u);

    random_abi(rng, c, stack);
    return c;
}

bool native(WorldState &s) {
    return owner::bridge(s, [](auto &v) { original::native_frame_misc_reference_13b2e0(v); });
}
void reference(WorldState &s) { original::run_13b2e0(s); }
} // namespace

int main(int argc, char **argv) try {
    const unsigned cases = argc > 1 ? unsigned(std::stoul(argv[1])) : 4000;
    const std::string mode = argc > 2 ? argv[2] : "";
    set_mode(mode, "HALO2_VERIFY_GAME_OPTIONS_FLAG_1120_QUERY");
    std::mt19937 rng(0x13b2e0u + (census_mode ? 1u : 0u) + (mode == "verify" ? 2u : 0u));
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
