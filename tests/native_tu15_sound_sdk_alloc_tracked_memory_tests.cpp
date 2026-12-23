// Validate native TU1.5 sound SDK alloc_tracked_memory (387A32).
#include "native_tu15_frame_misc_harness.hpp"
#include "audio/native_tu15_sound_sdk_alloc_tracked_memory.hpp"
#include <cstdio>
#include <cstdlib>
#include <random>
#include <string>

using namespace frame_misc_harness;
namespace owner = halo2::native_sound_sdk_alloc_tracked_memory_detail;

namespace original {
using namespace halo2::physics_world_runtime_detail;
static constexpr std::uint32_t selected(std::uint32_t v, halo2::SourcePhysicsContactImage) { return v; }
static void run_38796c(WorldState &s) {
    log_call(mix(entry_hash(s, 0x38796cu), 0x387a80u));
    s.pop();
    s.gp[4] += 12u;
    s.gp[0] = (policy == 3u) ? 0u : 0x30003100u;
}
static void dispatch(WorldState &s, std::uint32_t target, std::uint32_t site, bool) {
    if (target == 0x38796cu) { run_38796c(s); return; }
    log_call(mix(entry_hash(s, target), site));
    s.pop();
    s.gp[4] += 4u;
    s.gp[0] = (policy == 2u) ? 0u : 0x30002100u;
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
    c.policy = n % 4u;
    fill_words(m, 0x30002000u, 0x100u, rng);
    fill_words(m, 0x30003000u, 0x100u, rng);
    m.put(0x3911ecu, (n % 3u == 0u) ? 0u : 0x30001000u);
    m.put(stack + 4u, 0x626f5344u);
    m.put(stack + 8u, 13u + (std::uint32_t(rng()) % 24u));
    m.put(stack + 12u, (n % 2u == 0u) ? 0u : 1u);
    if ((n % 29u) == 28u && c.policy != 3u) m.denied_write = 0x30003100u;
    return c;
}

bool native(WorldState &s) {
    return owner::bridge(s, [](auto &v) { original::native_frame_misc_reference_387a32(v); },
        [](auto &v, std::uint32_t t, std::uint32_t site) { original::dispatch(v, t, site, false); });
}
void reference(WorldState &s) { original::run_387a32(s); }
} // namespace

int main(int argc, char **argv) try {
    const unsigned cases = argc > 1 ? unsigned(std::stoul(argv[1])) : 4000;
    const std::string mode = argc > 2 ? argv[2] : "";
    set_mode(mode, "HALO2_VERIFY_SOUND_SDK_ALLOC_TRACKED_MEMORY");
    std::mt19937 rng(0x387a32u + (census_mode ? 1u : 0u) + (mode == "verify" ? 2u : 0u));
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
