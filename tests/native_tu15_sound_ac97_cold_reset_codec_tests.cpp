// Validate native TU1.5 AC97 codec cold reset (38ED2C).
#include "native_tu15_frame_misc_harness.hpp"
#include "audio/native_tu15_sound_ac97_cold_reset_codec.hpp"

using namespace frame_misc_harness;
namespace owner = halo2::native_sound_ac97_cold_reset_codec_detail;

namespace original {
using namespace halo2::physics_world_runtime_detail;
static constexpr std::uint32_t selected(std::uint32_t v, halo2::SourcePhysicsContactImage) { return v; }
static void dispatch(WorldState &s, std::uint32_t target, std::uint32_t site, bool) {
    log_call(mix(entry_hash(s, target), site));
    if (policy == 3u) throw std::runtime_error("Child rejected");
    s.pop();
    s.gp[4] += 4u;
    if (policy == 1u) {
        std::array<std::byte, 4> ready{std::byte{0}, std::byte{1}, std::byte{0}, std::byte{0}};
        s.memory.write(0xfec00130u, ready);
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
    const unsigned shape = n % 8u;
    const auto stack = 0x20010800u + pick(32u) * 4u;
    for (std::uint32_t at = stack - 0x40u; at < stack + 0x20u; at += 4u) m.put(at, std::uint32_t(rng()));
    m.put(stack, 0x38ee00u);
    m.put(0x41b7b8u, 0x389910u);
    std::uint32_t ctrl = std::uint32_t(rng()) & ~0xau;
    if (shape == 0u) ctrl |= 2u;       // no writes
    else if (shape == 1u) ctrl |= 0u;  // set cold reset only
    else if (shape == 2u) ctrl |= 0xau;// clear shutdown only
    else ctrl |= 8u;                   // both writes
    m.put(0xfec0012cu, ctrl);
    const bool do_timeout = (shape == 5u) && ((n % 40u) == 5u);
    m.put(0xfec00130u, (shape < 4u) ? (std::uint32_t(rng()) | 0x100u) : (std::uint32_t(rng()) & ~0x100u));
    if (shape == 6u) m.drop(0xfec00130u);
    if (shape == 7u) m.denied_write = 0xfec0012cu;
    random_abi(rng, c, stack);
    c.policy = do_timeout ? 2u : (shape == 5u ? 3u : 1u);
    return c;
}
bool native(WorldState &s) {
    return owner::bridge(s, [](auto &v) { original::native_frame_misc_reference_38ed2c(v); },
        [](auto &v, std::uint32_t target, std::uint32_t site) { original::dispatch(v, target, site, false); });
}
void reference(WorldState &s) { original::run_38ed2c(s); }
} // namespace

int main(int argc, char **argv) try {
    const unsigned cases = argc > 1 ? unsigned(std::stoul(argv[1])) : 4000;
    const std::string mode = argc > 2 ? argv[2] : "";
    set_mode(mode, "HALO2_VERIFY_SOUND_AC97_COLD_RESET_CODEC");
    std::mt19937 rng(0x38ed2cu + (census_mode ? 1u : 0u) + (mode == "verify" ? 2u : 0u));
    Totals t;
    for (unsigned n = 0; n < cases; ++n) if (!compare(n, author(rng, n), native, reference, t)) return 1;
    if (!census_mode) check_refusals(author(rng, 0u), native);
    report(cases, t, owner::coverage().load(), unsigned(owner::branch_count), mode);
    return 0;
} catch (const std::exception &e) { std::fprintf(stderr, "%s\n", e.what()); return 1; }
