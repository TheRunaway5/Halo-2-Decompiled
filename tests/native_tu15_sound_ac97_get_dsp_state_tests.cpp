// Validate native TU1.5 AC97 DSP manager state pointer getter (38F5EF).
#include "native_tu15_frame_misc_harness.hpp"
#include "audio/native_tu15_sound_ac97_get_dsp_state.hpp"

using namespace frame_misc_harness;
namespace owner = halo2::native_sound_ac97_get_dsp_state_detail;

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
    const unsigned shape = n % 3u;
    const auto stack = 0x20010800u + pick(32u) * 4u;
    constexpr std::uint32_t mgr = 0x20020000u;
    for (std::uint32_t at = stack - 0x20u; at < stack + 0x20u; at += 4u) m.put(at, std::uint32_t(rng()));
    m.put(stack, 0x38f600u);
    m.put(mgr + 8u, std::uint32_t(rng()));
    if (shape == 2u) m.drop(mgr + 8u);
    random_abi(rng, c, stack);
    c.abi.gp[1] = mgr;
    return c;
}
bool native(WorldState &s) {
    return owner::bridge(s, [](auto &v) { original::native_frame_misc_reference_38f5ef(v); });
}
void reference(WorldState &s) { original::run_38f5ef(s); }
} // namespace

int main(int argc, char **argv) try {
    const unsigned cases = argc > 1 ? unsigned(std::stoul(argv[1])) : 4000;
    const std::string mode = argc > 2 ? argv[2] : "";
    set_mode(mode, "HALO2_VERIFY_SOUND_AC97_GET_DSP_STATE");
    std::mt19937 rng(0x38f5efu + (census_mode ? 1u : 0u) + (mode == "verify" ? 2u : 0u));
    Totals t;
    for (unsigned n = 0; n < cases; ++n) if (!compare(n, author(rng, n), native, reference, t)) return 1;
    if (!census_mode) check_refusals(author(rng, 0u), native);
    report(cases, t, owner::coverage().load(), unsigned(owner::branch_count), mode);
    return 0;
} catch (const std::exception &e) { std::fprintf(stderr, "%s\n", e.what()); return 1; }
