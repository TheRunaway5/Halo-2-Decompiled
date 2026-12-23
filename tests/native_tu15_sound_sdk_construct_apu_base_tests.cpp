// Validate native TU1.5 sound SDK construct_apu_base (38E801).
#include "native_tu15_frame_misc_harness.hpp"
#include "audio/native_tu15_sound_sdk_construct_apu_base.hpp"
#include <cstdio>
#include <cstdlib>
#include <random>
#include <string>

using namespace frame_misc_harness;
namespace owner = halo2::native_sound_sdk_construct_apu_base_detail;

namespace original {
using namespace halo2::physics_world_runtime_detail;
static constexpr std::uint32_t selected(std::uint32_t v, halo2::SourcePhysicsContactImage) { return v; }
static void run_38ecf7(WorldState &s) { log_call(mix(entry_hash(s, 0x38ecf7u), 0x38e80du)); s.pop(); s.gp[0] = s.gp[1]; }
static void run_38524f(WorldState &s) { log_call(mix(entry_hash(s, 0x38524fu), 0x38e816u)); s.pop(); s.gp[0] = r(s.memory, s.gp[4], 4); s.gp[4] += 4u; }
static void dispatch(WorldState &s, std::uint32_t target, std::uint32_t site, bool) {
    if (target == 0x38ecf7u) { run_38ecf7(s); return; }
    if (target == 0x38524fu) { run_38524f(s); return; }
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
    const std::uint32_t base = 0x30001000u;
    fill_words(m, base, 0x10u, rng);
    c.abi.gp[1] = base;
    m.put(stack + 4u, 0x30002000u);
    if ((n % 29u) == 28u) m.denied_write = base + 4u;
    return c;
}

bool native(WorldState &s) {
    return owner::bridge(s, [](auto &v) { original::native_frame_misc_reference_38e801(v); },
        [](auto &v, std::uint32_t t, std::uint32_t site) { original::dispatch(v, t, site, false); });
}
void reference(WorldState &s) { original::run_38e801(s); }
} // namespace

int main(int argc, char **argv) try {
    const unsigned cases = argc > 1 ? unsigned(std::stoul(argv[1])) : 4000;
    const std::string mode = argc > 2 ? argv[2] : "";
    set_mode(mode, "HALO2_VERIFY_SOUND_SDK_CONSTRUCT_APU_BASE");
    std::mt19937 rng(0x38e801u + (census_mode ? 1u : 0u) + (mode == "verify" ? 2u : 0u));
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
