// Validate native TU1.5 sound SDK alloc_hw_voices (388817).
#include "native_tu15_frame_misc_harness.hpp"
#include "audio/native_tu15_sound_sdk_alloc_hw_voices.hpp"
#include <cstdio>
#include <cstdlib>
#include <random>
#include <string>

using namespace frame_misc_harness;
namespace owner = halo2::native_sound_sdk_alloc_hw_voices_detail;

namespace original {
using namespace halo2::physics_world_runtime_detail;
static constexpr std::uint32_t selected(std::uint32_t v, halo2::SourcePhysicsContactImage) { return v; }
static void dispatch(WorldState &s, std::uint32_t target, std::uint32_t site, bool) {
    log_call(mix(entry_hash(s, target), site));
    s.pop();
}
#include "body.inc"
#include "reference.inc"
} // namespace original

namespace {
void fill_words(Memory &m, std::uint32_t base, std::uint32_t count, std::mt19937 &rng) {
    for (std::uint32_t k = 0; k < count; ++k) m.put(base + k * 4u, std::uint32_t(rng()));
}

Case author(std::mt19937 &rng, unsigned n) {
    Case c;
    auto &m = c.memory;
    const std::uint32_t stack = 0x20010800u + (std::uint32_t(rng() % 32u) * 4u);
    fill_words(m, stack - 0x40u, 0x20u, rng);
    m.put(stack, 0x00123456u);
    random_abi(rng, c, stack);
    const std::uint32_t apu = 0x30001000u;
    const std::uint32_t voice = 0x30002000u;
    const std::uint32_t settings = 0x30002400u;
    const std::uint32_t free2d = 0x30003000u;
    const std::uint32_t free3d = 0x30003004u;
    fill_words(m, apu, 0x24u, rng);
    for (std::uint32_t k = 0; k < 256u; ++k) m.put(apu + 0x88u + k * 4u, (k % 3u == 0u) ? 0x11111111u : 0u);
    fill_words(m, voice, 0x20u, rng);
    c.abi.gp[1] = apu;
    m.put(stack + 4u, voice);
    m.put(apu + 0x58u, free2d);
    m.put(apu + 0x5cu, free3d);
    m.put(voice + 0x70u, settings);
    const unsigned shape = n % 4u;
    m.put(settings + 8u, (shape == 1u) ? 0x10u : 0u);
    const std::uint32_t req = (shape == 3u) ? 0u : (1u + (std::uint32_t(rng()) % 3u));
    m.put(voice + 0x64u, req, 1);
    m.put(free2d, (shape == 0u) ? 0u : 8u);
    m.put(free3d, (shape == 0u) ? 0u : 8u);
    if ((n % 29u) == 28u && shape != 0u) m.denied_write = apu + 0x84u;
    return c;
}

bool native(WorldState &s) {
    return owner::bridge(s, [](auto &v) { original::native_frame_misc_reference_388817(v); },
        [](auto &v, std::uint32_t t, std::uint32_t site) { original::dispatch(v, t, site, false); });
}
void reference(WorldState &s) { original::run_388817(s); }
} // namespace

int main(int argc, char **argv) try {
    const unsigned cases = argc > 1 ? unsigned(std::stoul(argv[1])) : 4000;
    const std::string mode = argc > 2 ? argv[2] : "";
    set_mode(mode, "HALO2_VERIFY_SOUND_SDK_ALLOC_HW_VOICES");
    std::mt19937 rng(0x388817u + (census_mode ? 1u : 0u) + (mode == "verify" ? 2u : 0u));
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
