// Validate native TU1.5 cinematic stop state reset (13F560).
#include "native_tu15_frame_misc_harness.hpp"
#include "campaign/native_tu15_cinematic_stop_state_reset.hpp"

using namespace frame_misc_harness;
namespace owner = halo2::native_cinematic_stop_state_reset_detail;

namespace original {
using namespace halo2::physics_world_runtime_detail;
static std::uint32_t selected(std::uint32_t p, SourcePhysicsContactImage) { return p; }
#include "body.inc"
#include "reference.inc"
} // namespace original

namespace {
Case author(std::mt19937 &rng, unsigned n) {
    Case c;
    auto &m = c.memory;
    const auto pick = [&](std::uint32_t k) { return std::uint32_t(rng() % k); };
    const unsigned shape = n % 6u;
    const auto stack = 0x20010400u + pick(32u) * 4u;
    for (std::uint32_t at = stack - 0x40u; at < stack + 0x20u; at += 4u)
        m.put(at, std::uint32_t(rng()));
    m.put(stack, 0x13f612u);

    constexpr std::uint32_t hud = 0x10020000u;
    constexpr std::uint32_t players = 0x10021000u;
    constexpr std::uint32_t opts = 0x10022000u;
    constexpr std::uint32_t cg = 0x10024000u;
    constexpr std::uint32_t ai = 0x10025000u;
    constexpr std::uint32_t cam = 0x10029000u;
    constexpr std::uint32_t sub = 0x1002b000u;
    constexpr std::uint32_t title = 0x1002c000u;

    m.put(0x4eabc4u, hud);
    m.put(0x4f54f0u, players);
    m.put(0x4f3218u, opts);
    m.put(0x51df50u, cg);
    m.put(0x5020a8u, ai);
    m.put(0x515ec0u, (shape == 0u || shape == 1u) ? 0u : cam);
    m.put(0x46a0d0u, 0x3f800000u);
    m.put(0x515e2cu, sub);
    m.put(0x51df6cu, title);
    m.put(0x515ef5u, 1u, 1);

    m.put(hud + 0x80u, 1u, 1); m.put(hud + 0x81u, 1u, 1);
    m.put(players + 0x6u, 1u, 1);
    m.put(opts + 0x11f8u, 1u, 1);
    m.put(cg + 0x4u, 1u, 1); m.put(cg + 0x5u, 1u, 1);
    m.put(ai + 0x20u, 0u, 1);
    m.put(sub + 0x0u, 1u, 1);
    for (std::uint32_t off = 4u; off < 0x14u; off += 4u)
        m.put(title + off, std::uint32_t(rng()));

    // Map both directions for rep stosd (DF=0 writes [cam, cam+0x3fc), DF=1 writes [cam-0x3f8, cam+4)).
    for (std::uint32_t off = 0u; off < 0x800u; off += 4u)
        m.put(cam - 0x400u + off, std::uint32_t(rng()) | 1u);

    if (shape == 5u) {
        const std::uint32_t drops[]{0x4eabc4u, opts, cam, title};
        m.drop(drops[pick(4u)]);
    }

    random_abi(rng, c, stack);
    return c;
}

bool native(WorldState &s) {
    return owner::bridge(s, [](auto &v) { original::native_frame_misc_reference_13f560(v); });
}
void reference(WorldState &s) { original::run_13f560(s); }
} // namespace

int main(int argc, char **argv) try {
    const unsigned cases = argc > 1 ? unsigned(std::stoul(argv[1])) : 4000;
    const std::string mode = argc > 2 ? argv[2] : "";
    set_mode(mode, "HALO2_VERIFY_CINEMATIC_STOP_STATE_RESET");
    std::mt19937 rng(0x13f560u + (census_mode ? 1u : 0u) + (mode == "verify" ? 2u : 0u));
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
