// Validate native TU1.5 sound APU FIFO/voice register configuration (38E75B)
// against its source body in source_sound_configuration_tu15_generated.cpp.
#include "audio/native_tu15_sound_apu_fifo_config.hpp"
#include "native_tu15_frame_misc_harness.hpp"

using namespace frame_misc_harness;
namespace owner = halo2::native_sound_apu_fifo_config_detail;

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
    const unsigned shape = n % 8u;
    const auto stack = 0x20010200u + pick(32u) * 4u;
    for (std::uint32_t at = stack - 0x20u; at < stack + 0x20u; at += 4u)
        m.put(at, std::uint32_t(rng()));

    std::uint32_t guard = std::uint32_t(rng());
    if (shape < 3u) guard &= ~1u;
    else if (shape < 6u) guard |= 1u;
    m.put(0x391460u, guard);
    m.put(0x38f848u, std::uint32_t(rng()));
    for (std::uint32_t off = 0x08u; off <= 0x28u; off += 4u)
        m.put(0xfe802000u + off, 0u);
    m.put(0xfe80402cu, 0u);
    m.put(0xfe80403cu, 0u);
    m.put(stack, 0x388a52u);

    if (shape == 7u) {
        const std::uint32_t drops[]{0x391460u, 0x38f848u, 0xfe802008u, 0xfe80403cu};
        m.drop(drops[pick(4u)]);
    }

    random_abi(rng, c, stack);
    return c;
}

bool native(WorldState &s) {
    return owner::bridge(s, [](auto &v) { original::native_frame_misc_reference_38e75b(v); });
}
void reference(WorldState &s) { original::run_38e75b(s); }
} // namespace

int main(int argc, char **argv) try {
    const unsigned cases = argc > 1 ? unsigned(std::stoul(argv[1])) : 4000;
    const std::string mode = argc > 2 ? argv[2] : "";
    set_mode(mode, "HALO2_VERIFY_SOUND_APU_FIFO_CONFIG");
    std::mt19937 rng(0x38e75bu + (census_mode ? 1u : 0u) + (mode == "verify" ? 2u : 0u));
    Totals t;
    for (unsigned n = 0; n < cases; ++n) {
        if (!compare(n, author(rng, n), native, reference, t)) return 1;
    }
    if (!census_mode) check_refusals(author(rng, 0u), native);
    report(cases, t, owner::coverage().load(), unsigned(owner::branch_count), mode);
    return 0;
} catch (const std::exception &e) {
    std::fprintf(stderr, "%s\n", e.what());
    return 1;
}
