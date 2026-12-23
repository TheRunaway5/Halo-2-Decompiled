// Validate native TU1.5 sound SDK initialize_core (3876D1).
#include "native_tu15_frame_misc_harness.hpp"
#include "audio/native_tu15_sound_sdk_initialize_core.hpp"
#include <cstdio>
#include <cstdlib>
#include <random>
#include <string>

using namespace frame_misc_harness;
namespace owner = halo2::native_sound_sdk_initialize_core_detail;

namespace original {
using namespace halo2::physics_world_runtime_detail;
static constexpr std::uint32_t selected(std::uint32_t v, halo2::SourcePhysicsContactImage) { return v; }
static void run_383d5f(WorldState &s) {
    log_call(mix(entry_hash(s, 0x383d5fu), 0x3876dcu));
    s.pop();
    const std::uint32_t sz = r(s.memory, s.gp[4], 4);
    const std::uint32_t mode = r(s.memory, 0x30009000u, 4);
    if (sz == 0xb4u) s.gp[0] = (mode == 0u) ? 0u : 0x30002000u;
    else s.gp[0] = (mode == 1u) ? 0u : 0x30003000u;
}
static void run_386d4a(WorldState &s) { log_call(mix(entry_hash(s, 0x386d4au), 0x3876e8u)); s.pop(); s.gp[0] = s.gp[1]; }
static void run_38871c(WorldState &s) { log_call(mix(entry_hash(s, 0x38871cu), 0x387726u)); s.pop(); s.gp[4] += 4u; s.gp[0] = s.gp[1]; }
static void run_389378(WorldState &s) {
    log_call(mix(entry_hash(s, 0x389378u), 0x387744u));
    s.pop();
    const std::uint32_t mode = r(s.memory, 0x30009000u, 4);
    s.gp[0] = (mode == 2u) ? 0x80004005u : 0u;
}
static void run_387a32(WorldState &s) {
    log_call(mix(entry_hash(s, 0x387a32u), 0x38778du));
    s.pop();
    s.gp[4] += 12u;
    const std::uint32_t mode = r(s.memory, 0x30009000u, 4);
    s.gp[0] = (mode == 3u) ? 0u : 0x30004000u;
}
static void dispatch(WorldState &s, std::uint32_t target, std::uint32_t site, bool) {
    if (target == 0x383d5fu) { run_383d5f(s); return; }
    if (target == 0x386d4au) { run_386d4a(s); return; }
    if (target == 0x38871cu) { run_38871c(s); return; }
    if (target == 0x389378u) { run_389378(s); return; }
    if (target == 0x387a32u) { run_387a32(s); return; }
    log_call(mix(entry_hash(s, target), site));
    s.pop();
    const std::uint32_t mode = r(s.memory, 0x30009000u, 4);
    if (target == 0x387239u) {
        const std::uint32_t out_slot = r(s.memory, s.gp[4] + 8u, 4);
        s.gp[4] += 16u;
        w(s.memory, s.observe, 0x387239u, out_slot, 4, 0x30005000u);
        s.gp[0] = (mode == 4u) ? 0x80004005u : 0u;
    } else if (target == 0x386d2au) {
        s.gp[4] += 12u;
        s.gp[0] = (mode == 5u) ? 0x80004005u : 0u;
    } else {
        s.gp[4] += 16u;
        s.gp[0] = 0u;
    }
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
    fill_words(m, stack - 0x100u, 0x60u, rng);
    m.put(stack, 0x00123456u);
    random_abi(rng, c, stack);
    const std::uint32_t core = 0x30001000u;
    fill_words(m, core, 0x20u, rng);
    m.put(stack + 4u, core);
    m.put(0x30009000u, n % 8u);
    if ((n % 31u) == 30u && (n % 8u) >= 4u) m.denied_write = core + 0x28u;
    return c;
}

bool native(WorldState &s) {
    return owner::bridge(s, [](auto &v) { original::native_frame_misc_reference_3876d1(v); },
        [](auto &v, std::uint32_t t, std::uint32_t site) { original::dispatch(v, t, site, false); });
}
void reference(WorldState &s) { original::run_3876d1(s); }
} // namespace

int main(int argc, char **argv) try {
    const unsigned cases = argc > 1 ? unsigned(std::stoul(argv[1])) : 4000;
    const std::string mode = argc > 2 ? argv[2] : "";
    set_mode(mode, "HALO2_VERIFY_SOUND_SDK_INITIALIZE_CORE");
    std::mt19937 rng(0x3876d1u + (census_mode ? 1u : 0u) + (mode == "verify" ? 2u : 0u));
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
