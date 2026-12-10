// Validate native TU1.5 cinematic globals map-reset helper (13EA40).
#include "native_tu15_frame_misc_harness.hpp"
#include "campaign/native_tu15_cinematic_globals_reset_for_map.hpp"

using namespace frame_misc_harness;
namespace owner = halo2::native_cinematic_globals_reset_for_map_detail;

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
    const unsigned shape = n % 5u;
    const auto stack = 0x20010400u + pick(32u) * 4u;
    for (std::uint32_t at = stack - 0x20u; at < stack + 0x20u; at += 4u)
        m.put(at, std::uint32_t(rng()));
    m.put(stack, 0x13ea97u);

    constexpr std::uint32_t cg = 0x10020000u;
    constexpr std::uint32_t opts = 0x10021000u;
    m.put(0x51df50u, cg);
    m.put(0x4f3218u, opts);
    m.put(0x46a0d0u, 0x3f800000u);
    for (std::uint32_t off = 0u; off < 0x24u; off += 4u)
        m.put(cg + off, std::uint32_t(rng()));
    m.put(opts + 8u, (shape & 1u) ? 1u : (shape == 2u ? 2u : 0u));
    if (shape == 4u) m.drop((n & 1u) ? 0x51df50u : opts);

    random_abi(rng, c, stack);
    return c;
}

bool native(WorldState &s) {
    return owner::bridge(s, [](auto &v) { original::native_frame_misc_reference_13ea40(v); });
}
void reference(WorldState &s) { original::run_13ea40(s); }
} // namespace

int main(int argc, char **argv) try {
    const unsigned cases = argc > 1 ? unsigned(std::stoul(argv[1])) : 4000;
    const std::string mode = argc > 2 ? argv[2] : "";
    set_mode(mode, "HALO2_VERIFY_CINEMATIC_GLOBALS_RESET_FOR_MAP");
    std::mt19937 rng(0x13ea40u + (census_mode ? 1u : 0u) + (mode == "verify" ? 2u : 0u));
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
