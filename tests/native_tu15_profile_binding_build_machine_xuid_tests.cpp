// Validate native TU1.5 synthetic machine-based XUID builder (14DF40).
#include "native_tu15_frame_misc_harness.hpp"
#include "input/native_tu15_profile_binding_build_machine_xuid.hpp"

using namespace frame_misc_harness;
namespace owner = halo2::native_profile_binding_build_machine_xuid_detail;

namespace original {
using namespace halo2::physics_world_runtime_detail;
static constexpr std::uint32_t selected(std::uint32_t v, halo2::SourcePhysicsContactImage) { return v; }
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
    constexpr std::uint32_t out = 0x20020000u;
    for (std::uint32_t at = stack - 0x20u; at < stack + 0x20u; at += 4u) m.put(at, std::uint32_t(rng()));
    m.put(stack, 0x656c9u);
    m.put(stack + 4u, (shape == 0u) ? (0x80000000u | std::uint32_t(rng())) : pick(16u));
    m.put(0x4dc42cu, std::uint32_t(rng()));
    m.put(0x4dc430u, std::uint32_t(rng()));
    for (std::uint32_t i = 0u; i < 3u; ++i) m.put(out + i * 4u, 0x11111111u);
    if (shape == 4u) m.drop(0x4dc430u);
    random_abi(rng, c, stack);
    c.abi.gp[1] = out;
    return c;
}

bool native(WorldState &s) {
    return owner::bridge(s, [](auto &v) { original::native_frame_misc_reference_14df40(v); });
}
void reference(WorldState &s) { original::run_14df40(s); }
} // namespace

int main(int argc, char **argv) try {
    const unsigned cases = argc > 1 ? unsigned(std::stoul(argv[1])) : 4000;
    const std::string mode = argc > 2 ? argv[2] : "";
    set_mode(mode, "HALO2_VERIFY_PROFILE_BINDING_BUILD_MACHINE_XUID");
    std::mt19937 rng(0x14df40u + (census_mode ? 1u : 0u) + (mode == "verify" ? 2u : 0u));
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
