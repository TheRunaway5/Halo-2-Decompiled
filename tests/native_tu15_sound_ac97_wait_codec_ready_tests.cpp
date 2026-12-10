// Validate native TU1.5 AC97 codec semaphore wait (38ECFF).
#include "native_tu15_frame_misc_harness.hpp"
#include "audio/native_tu15_sound_ac97_wait_codec_ready.hpp"

using namespace frame_misc_harness;
namespace owner = halo2::native_sound_ac97_wait_codec_ready_detail;

namespace original {
using namespace halo2::physics_world_runtime_detail;
static constexpr std::uint32_t selected(std::uint32_t v, halo2::SourcePhysicsContactImage) { return v; }
static void dispatch(WorldState &s, std::uint32_t target, std::uint32_t site, bool) {
    log_call(mix(entry_hash(s, target), site));
    if (policy == 3u) throw std::runtime_error("Child rejected");
    s.pop();
    s.gp[4] += 4u;
    if (policy == 1u) {
        std::byte zero{0};
        s.memory.write(0xfec00134u, std::span<const std::byte>(&zero, 1));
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
    const unsigned shape = n % 5u;
    const auto stack = 0x20010800u + pick(32u) * 4u;
    for (std::uint32_t at = stack - 0x40u; at < stack + 0x20u; at += 4u) m.put(at, std::uint32_t(rng()));
    m.put(stack, 0x38ee00u);
    m.put(0x41b7b8u, 0x389910u);
    const bool do_timeout = (shape == 2u) && ((n % 40u) == 2u);
    m.put(0xfec00134u, (shape == 0u) ? (std::uint32_t(rng()) & ~1u) : (std::uint32_t(rng()) | 1u), 1);
    if (shape == 3u) m.drop(0xfec00134u);
    if (shape == 4u) m.denied_write = stack - 4u;
    random_abi(rng, c, stack);
    c.policy = do_timeout ? 2u : (shape == 2u ? 3u : 1u);
    return c;
}
bool native(WorldState &s) {
    return owner::bridge(s, [](auto &v) { original::native_frame_misc_reference_38ecff(v); },
        [](auto &v, std::uint32_t target, std::uint32_t site) { original::dispatch(v, target, site, false); });
}
void reference(WorldState &s) { original::run_38ecff(s); }
} // namespace

int main(int argc, char **argv) try {
    const unsigned cases = argc > 1 ? unsigned(std::stoul(argv[1])) : 4000;
    const std::string mode = argc > 2 ? argv[2] : "";
    set_mode(mode, "HALO2_VERIFY_SOUND_AC97_WAIT_CODEC_READY");
    std::mt19937 rng(0x38ecffu + (census_mode ? 1u : 0u) + (mode == "verify" ? 2u : 0u));
    Totals t;
    for (unsigned n = 0; n < cases; ++n) if (!compare(n, author(rng, n), native, reference, t)) return 1;
    if (!census_mode) check_refusals(author(rng, 0u), native);
    report(cases, t, owner::coverage().load(), unsigned(owner::branch_count), mode);
    return 0;
} catch (const std::exception &e) { std::fprintf(stderr, "%s\n", e.what()); return 1; }
