// Validate native TU1.5 AC97 channel PICB remaining-samples programmer (38EEB5).
#include "native_tu15_frame_misc_harness.hpp"
#include "audio/native_tu15_sound_ac97_adjust_channel_buffer_length.hpp"

using namespace frame_misc_harness;
namespace owner = halo2::native_sound_ac97_adjust_channel_buffer_length_detail;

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
    const unsigned shape = n % 4u;
    const auto stack = 0x20010800u + pick(32u) * 4u;
    constexpr std::uint32_t ch = 0x20020000u, prd = 0x20021000u;
    for (std::uint32_t at = stack - 0x40u; at < stack + 0x20u; at += 4u) m.put(at, std::uint32_t(rng()));
    m.put(stack, 0x38ef00u);
    m.put(stack + 4u, std::uint32_t(rng()));
    const std::uint32_t civ = pick(32u);
    const std::uint32_t ctype = pick(3u);
    const std::uint32_t off = ctype * 0x10u;
    m.put(ch + 0u, ctype);
    m.put(ch + 0x18u, prd);
    m.put(ch + 0x25u, civ, 1);
    m.put(ch + 0x2cu, std::uint32_t(rng()));
    m.put(prd + civ * 8u + 4u, std::uint32_t(rng()), 2);
    m.put(0x390b94u + ctype * 4u, off);
    m.put(0xfec00108u + off, 0u, 2);
    if (shape == 2u) m.drop(prd + civ * 8u + 4u);
    if (shape == 3u) m.denied_write = 0xfec00108u + off;
    random_abi(rng, c, stack);
    c.abi.gp[1] = ch;
    return c;
}
bool native(WorldState &s) {
    return owner::bridge(s, [](auto &v) { original::native_frame_misc_reference_38eeb5(v); });
}
void reference(WorldState &s) { original::run_38eeb5(s); }
} // namespace

int main(int argc, char **argv) try {
    const unsigned cases = argc > 1 ? unsigned(std::stoul(argv[1])) : 4000;
    const std::string mode = argc > 2 ? argv[2] : "";
    set_mode(mode, "HALO2_VERIFY_SOUND_AC97_ADJUST_CHANNEL_BUFFER_LENGTH");
    std::mt19937 rng(0x38eeb5u + (census_mode ? 1u : 0u) + (mode == "verify" ? 2u : 0u));
    Totals t;
    for (unsigned n = 0; n < cases; ++n) if (!compare(n, author(rng, n), native, reference, t)) return 1;
    if (!census_mode) check_refusals(author(rng, 0u), native);
    report(cases, t, owner::coverage().load(), unsigned(owner::branch_count), mode);
    return 0;
} catch (const std::exception &e) { std::fprintf(stderr, "%s\n", e.what()); return 1; }
