// Validate native TU1.5 campaign activation Havok world handle reset (22C9C0).
#include "native_tu15_frame_misc_harness.hpp"
#include "campaign/native_tu15_campaign_activation_reset_havok_world_handle.hpp"

using namespace frame_misc_harness;
namespace owner = halo2::native_campaign_activation_reset_havok_world_handle_detail;

namespace original {
using namespace halo2::physics_world_runtime_detail;
#include "body.inc"
#include "reference.inc"
} // namespace original

namespace {
Case author(std::mt19937 &rng, unsigned) {
    Case c;
    auto &m = c.memory;
    const std::uint32_t stack = 0x20010800u + (rng() % 16u) * 4u;
    const std::uint32_t slot = 0x10050000u + (rng() % 32u) * 4u;
    for (std::uint32_t a = stack - 0x20u; a < stack + 0x20u; a += 4u) m.put(a, std::uint32_t(rng()));
    m.put(0x52d688u, slot);
    m.put(slot, std::uint32_t(rng()));
    m.put(0x47c904u, std::uint32_t(rng()));
    m.put(stack, 0x22c9e0u);
    random_abi(rng, c, stack);
    return c;
}
bool native(WorldState &s) {
    return owner::bridge(s, [](auto &v) { original::native_frame_misc_reference_22c9c0(v); });
}
} // namespace

int main(int argc, char **argv) try {
    const unsigned cases = argc > 1 ? unsigned(std::stoul(argv[1])) : 4000;
    const std::string mode = argc > 2 ? argv[2] : "";
    set_mode(mode, "HALO2_VERIFY_CAMPAIGN_ACTIVATION_RESET_HAVOK_WORLD_HANDLE");
    std::mt19937 rng(0x22c9c0u + (census_mode ? 1u : 0u) + (mode == "verify" ? 2u : 0u));
    Totals t;
    for (unsigned n = 0; n < cases; ++n) {
        if (!compare(n, author(rng, n), native, original::run_22c9c0, t)) return 1;
    }
    auto fc = author(rng, 0u);
    fc.memory.drop(0x47c904u);
    if (!compare(cases, fc, native, original::run_22c9c0, t)) return 1;
    if (!census_mode) check_refusals(author(rng, 0u), native);
    report(cases, t, owner::coverage().load(), unsigned(owner::branch_count), mode);
    return 0;
} catch (const std::exception &e) {
    std::fprintf(stderr, "%s\n", e.what());
    return 1;
}
