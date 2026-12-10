// Validate native TU1.5 sound scatter-gather buffer entry flag reset (38A9C4).
#include "native_tu15_frame_misc_harness.hpp"
#include "audio/native_tu15_sound_sg_buffer_reset_flags.hpp"

using namespace frame_misc_harness;
namespace owner = halo2::native_sound_sg_buffer_reset_flags_detail;

namespace original {
using namespace halo2::physics_world_runtime_detail;
using frame_misc_harness::sign_extend;
static std::uint32_t selected(std::uint32_t p, halo2::SourcePhysicsContactImage) { return p; }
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
    constexpr std::uint32_t desc = 0x20020000u;
    constexpr std::uint32_t entries = 0x20021000u;

    for (std::uint32_t at = stack - 0x20u; at < stack + 0x10u; at += 4u) m.put(at, std::uint32_t(rng()));
    m.put(stack, 0x38a9e8u);
    const std::uint32_t cnt = (shape == 0u) ? 0u : (1u + pick(6u));
    m.put(desc + 0u, entries);
    m.put(desc + 4u, cnt);
    for (std::uint32_t i = 0; i < 8u; ++i) m.put(entries + i * 0x10u + 0xfu, std::uint8_t(rng()), 1);

    if (shape == 3u) m.drop(desc);
    else if (shape == 4u) m.drop(entries);

    random_abi(rng, c, stack);
    c.abi.gp[1] = desc;
    return c;
}

bool native(WorldState &s) {
    return owner::bridge(s, [](auto &v) { original::native_frame_misc_reference_38a9c4(v); });
}
void reference(WorldState &s) { original::run_38a9c4(s); }
} // namespace

int main(int argc, char **argv) try {
    const unsigned cases = argc > 1 ? unsigned(std::stoul(argv[1])) : 4000;
    const std::string mode = argc > 2 ? argv[2] : "";
    set_mode(mode, "HALO2_VERIFY_SOUND_SG_BUFFER_RESET_FLAGS");
    std::mt19937 rng(0x38a9c4u + (census_mode ? 1u : 0u) + (mode == "verify" ? 2u : 0u));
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
