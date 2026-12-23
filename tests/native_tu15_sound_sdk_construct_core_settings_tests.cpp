// Validate native TU1.5 sound SDK construct_core_settings (386D4A).
#include "native_tu15_frame_misc_harness.hpp"
#include "audio/native_tu15_sound_sdk_construct_core_settings.hpp"
#include <cstdio>
#include <cstdlib>
#include <random>
#include <string>

using namespace frame_misc_harness;
namespace owner = halo2::native_sound_sdk_construct_core_settings_detail;

namespace original {
using namespace halo2::physics_world_runtime_detail;
static constexpr std::uint32_t selected(std::uint32_t v, halo2::SourcePhysicsContactImage) { return v; }
static void run_37da9a(WorldState &s) {
    log_call(mix(entry_hash(s, 0x37da9au), 0x386dabu));
    s.pop();
    s.gp[0] = 0x00020001u ^ policy;
}
static void run_3841f0(WorldState &s) {
    log_call(mix(entry_hash(s, 0x3841f0u), 0x386dcdu));
    s.pop();
    s.gp[4] += 4u;
}
static void dispatch(WorldState &s, std::uint32_t target, std::uint32_t site, bool) {
    if (target == 0x37da9au) { run_37da9a(s); return; }
    if (target == 0x3841f0u) { run_3841f0(s); return; }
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
    const std::uint32_t obj = 0x30001100u;
    fill_words(m, 0x30001000u, 0x100u, rng);
    fill_words(m, 0x38f800u, 0x80u, rng);
    c.abi.gp[1] = obj;
    static constexpr std::uint32_t cfgs[]{0u, 1u, 2u, 3u, 0x00040001u, 0x00030002u};
    m.put(0x390be8u, cfgs[n % 6u]);
    m.put(0x390be4u, 0u);
    if ((n % 31u) == 30u) m.denied_write = 0x390be4u;
    return c;
}

bool native(WorldState &s) {
    return owner::bridge(s, [](auto &v) { original::native_frame_misc_reference_386d4a(v); },
        [](auto &v, std::uint32_t t, std::uint32_t site) { original::dispatch(v, t, site, false); });
}
void reference(WorldState &s) { original::run_386d4a(s); }
} // namespace

int main(int argc, char **argv) try {
    const unsigned cases = argc > 1 ? unsigned(std::stoul(argv[1])) : 4000;
    const std::string mode = argc > 2 ? argv[2] : "";
    set_mode(mode, "HALO2_VERIFY_SOUND_SDK_CONSTRUCT_CORE_SETTINGS");
    std::mt19937 rng(0x386d4au + (census_mode ? 1u : 0u) + (mode == "verify" ? 2u : 0u));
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
