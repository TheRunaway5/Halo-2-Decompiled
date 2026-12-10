// Validate native TU1.5 campaign completion weapon snapshot (155190).
#include "native_tu15_frame_misc_harness.hpp"
#include "campaign/native_tu15_campaign_completion_snapshot_weapons.hpp"

using namespace frame_misc_harness;
namespace owner = halo2::native_campaign_completion_snapshot_weapons_detail;

namespace original {
using namespace halo2::physics_world_runtime_detail;
using frame_misc_harness::sign_extend;
static void dispatch(WorldState &s, std::uint32_t target, std::uint32_t site, bool) {
    log_call(mix(entry_hash(s, target), site));
    if (policy == 3u && target == 0x1550b0u) throw std::runtime_error("Child rejected");
    s.pop();
    if (target == 0xce340u) {
        s.gp[0] = (policy == 0u) ? 0xffffffffu : 0x55551234u;
    } else {
        w(s.memory, s.observe, site, s.gp[3], 2, 0x1234u);
    }
}
#include "body.inc"
#include "reference.inc"
} // namespace original

namespace {
Case author(std::mt19937 &rng, unsigned n) {
    Case c;
    auto &m = c.memory;
    const auto pick = [&](std::uint32_t k) { return std::uint32_t(rng() % k); };
    const unsigned shape = n % 10u;
    const auto stack = 0x20010800u + pick(32u) * 4u;
    constexpr std::uint32_t dest = 0x20020000u;
    constexpr std::uint32_t globals = 0x20024000u;
    constexpr std::uint32_t scen = 0x20027000u;
    constexpr std::uint32_t scen_sub = 0x20027400u;
    constexpr std::uint32_t ptbl = 0x20028000u;
    constexpr std::uint32_t pbmp = 0x20028400u;
    constexpr std::uint32_t pdata = 0x20029000u;
    constexpr std::uint32_t otbl = 0x2002b000u;
    constexpr std::uint32_t odata = 0x2002b400u;
    constexpr std::uint32_t unit = 0x2002c000u;
    constexpr std::uint32_t gtime = 0x2002d000u;

    for (std::uint32_t at = stack - 0x80u; at < stack + 0x40u; at += 4u) m.put(at, std::uint32_t(rng()));
    m.put(stack, 0x155500u);
    m.put(stack + 4u, dest);
    for (std::uint32_t at = dest - 0x400u; at < dest + 0x1400u; at += 4u) m.put(at, std::uint32_t(rng()));
    for (std::uint32_t at = globals - 0x400u; at < globals + 0x1400u; at += 4u) m.put(at, std::uint32_t(rng()));
    m.put(0x4f3218u, globals);
    m.put(0x4ecc20u, scen);
    m.put(scen + 0x100u, (shape & 1u) ? 1u : 0u);
    m.put(scen + 0x104u, scen_sub);
    m.put(scen_sub + 0x2cu, (shape == 1u || shape == 3u) ? 1u : 2u, 2);

    m.put(0x4f54f4u, ptbl);
    m.put(ptbl + 0x24u, 0x40u);
    m.put(ptbl + 0x38u, shape == 0u ? 0u : 2u);
    m.put(ptbl + 0x44u, pdata);
    m.put(ptbl + 0x48u, pbmp);
    m.put(pbmp, shape == 0u ? 0u : 0x3u);

    // Match player 0 id with slot 1 (and optionally mismatch player 1)
    for (std::uint32_t p = 0u; p < 2u; ++p) {
        const std::uint32_t pe = pdata + p * 0x40u;
        for (std::uint32_t off = 0u; off < 0x40u; off += 4u) m.put(pe + off, std::uint32_t(rng()));
        if (shape != 0u && p == 0u) {
            for (std::uint32_t b = 0u; b < 12u; ++b) {
                const std::uint32_t val = std::uint32_t(rng()) & 0xffu;
                m.put(pe + 4u + b, val, 1);
                m.put(dest + 0x2e2u + 0xe4u + b, val, 1);
            }
        }
        m.put(pe + 0x2cu, shape == 1u ? 0xffffffffu : 0x00010002u);
    }

    m.put(0x4ecbd0u, otbl);
    m.put(otbl + 0x44u, odata);
    m.put(odata + 2u * 12u + 8u, unit);
    for (std::uint32_t off = 0u; off < 0x260u; off += 4u) m.put(unit + off, std::uint32_t(rng()));
    m.put(unit + 0x1fcu, (shape == 2u || shape == 4u) ? 0xffffu : 0x0001u, 2);
    m.put(unit + 0x212u, (shape == 4u) ? 0xffu : pick(4u), 1);
    m.put(unit + 0x213u, (shape == 2u) ? 0xffu : pick(4u), 1);
    for (std::uint32_t w = 0u; w < 4u; ++w) {
        m.put(unit + 0x218u + w * 4u, (pick(4u) == 0u) ? 0xffffffffu : (0x100u + w));
        m.put(unit + 0x228u + w * 4u, 1000u - pick(500u));
    }
    m.put(0x51df54u, gtime);
    m.put(gtime + 8u, 1200u);

    if (shape == 8u) m.drop(unit + 0x23eu);
    if (shape == 9u) m.drop(scen + 0x100u);

    random_abi(rng, c, stack);
    c.policy = (shape == 7u) ? 3u : pick(3u);
    c.abi.eflags &= ~0x400u;
    if (shape == 6u) c.abi.eflags |= 0x400u;
    return c;
}

bool native(WorldState &s) {
    return owner::bridge(s, [](auto &v) { original::native_frame_misc_reference_155190(v); },
        [](auto &v, std::uint32_t target, std::uint32_t site) { original::dispatch(v, target, site, false); });
}
void reference(WorldState &s) { original::run_155190(s); }
} // namespace

int main(int argc, char **argv) try {
    const unsigned cases = argc > 1 ? unsigned(std::stoul(argv[1])) : 4000;
    const std::string mode = argc > 2 ? argv[2] : "";
    set_mode(mode, "HALO2_VERIFY_CAMPAIGN_COMPLETION_SNAPSHOT_WEAPONS");
    std::mt19937 rng(0x155190u + (census_mode ? 1u : 0u) + (mode == "verify" ? 2u : 0u));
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
