// Validate native TU1.5 scenario netgame flag position/facing query (11EF30).
#include "native_tu15_frame_misc_harness.hpp"
#include "gameplay/world/native_tu15_netgame_flag_pose_query.hpp"

using namespace frame_misc_harness;
namespace owner = halo2::native_netgame_flag_pose_query_detail;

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
    const unsigned shape = n % 10u;
    const auto stack = 0x20010400u + pick(32u) * 4u;
    constexpr std::uint32_t scen = 0x20020000u;
    constexpr std::uint32_t flags = 0x20021000u;
    constexpr std::uint32_t out_pos = 0x20022000u;
    constexpr std::uint32_t out_fac = 0x20023000u;
    const auto idx = pick(7u) | 1u;

    for (std::uint32_t at = stack - 0x20u; at < stack + 0x10u; at += 4u)
        m.put(at, std::uint32_t(rng()));
    m.put(stack, 0x1a6bd5u);

    m.put(0x4ecc20u, scen);
    m.put(scen + 0x11cu, flags);
    for (unsigned i = 0; i < 8u; ++i) {
        const std::uint32_t f = flags + i * 0x20u;
        m.put(f + 0u, std::uint32_t(rng()));
        m.put(f + 4u, std::uint32_t(rng()));
        m.put(f + 8u, std::uint32_t(rng()));
        m.put(f + 0xcu, std::uint32_t(rng()));
    }
    for (std::uint32_t at = out_pos; at < out_pos + 0x10u; at += 4u) m.put(at, 0u);
    m.put(out_fac, 0u);

    if (shape == 7u) m.drop(0x4ecc20u);
    else if (shape == 8u) m.drop(flags);
    else if (shape == 9u) m.drop(out_pos);

    random_abi(rng, c, stack);
    c.abi.gp[0] = idx;
    c.abi.gp[1] = (shape == 0u || shape == 2u) ? 0u : out_pos;
    c.abi.gp[2] = (shape == 0u || shape == 1u) ? 0u : out_fac;
    return c;
}

bool native(WorldState &s) {
    return owner::bridge(s, [](auto &v) { original::native_frame_misc_reference_11ef30(v); });
}
void reference(WorldState &s) { original::run_11ef30(s); }
} // namespace

int main(int argc, char **argv) try {
    const unsigned cases = argc > 1 ? unsigned(std::stoul(argv[1])) : 4000;
    const std::string mode = argc > 2 ? argv[2] : "";
    set_mode(mode, "HALO2_VERIFY_NETGAME_FLAG_POSE_QUERY");
    std::mt19937 rng(0x11ef30u + (census_mode ? 1u : 0u) + (mode == "verify" ? 2u : 0u));
    Totals t;
    for (unsigned n = 0; n < cases; ++n) {
        if (!compare(n, author(rng, n), native, reference, t)) return 1;
    }
    if (!census_mode) check_refusals(author(rng, 3u), native);
    report(cases, t, owner::coverage().load(), unsigned(owner::branch_count), mode);
    return 0;
} catch (const std::exception &e) {
    std::fprintf(stderr, "%s\n", e.what());
    return 1;
}
