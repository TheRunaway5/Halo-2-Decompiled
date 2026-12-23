// Validate native TU1.5 sound SDK initialize_mapping_pool (38A37C).
#include "native_tu15_frame_misc_harness.hpp"
#include "audio/native_tu15_sound_sdk_initialize_mapping_pool.hpp"
#include <cstdio>
#include <cstdlib>
#include <random>
#include <string>

using namespace frame_misc_harness;
namespace owner = halo2::native_sound_sdk_initialize_mapping_pool_detail;

namespace original {
using namespace halo2::physics_world_runtime_detail;
static constexpr std::uint32_t selected(std::uint32_t v, halo2::SourcePhysicsContactImage) { return v; }
static void run_387a32(WorldState &s) {
    log_call(mix(entry_hash(s, 0x387a32u), 0x38a39cu));
    s.pop();
    s.gp[4] += 12u;
    s.gp[0] = (policy == 0u) ? 0u : 0x30002000u;
}
static void run_38a2dd(WorldState &s) {
    log_call(mix(entry_hash(s, 0x38a2ddu), 0x38a3c4u));
    s.pop();
    const std::uint32_t entry = r(s.memory, s.gp[4], 4);
    s.gp[4] += 16u;
    s.gp[0] = entry;
}
static void dispatch(WorldState &s, std::uint32_t target, std::uint32_t site, bool) {
    if (target == 0x387a32u) { run_387a32(s); return; }
    if (target == 0x38a2ddu) { run_38a2dd(s); return; }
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
    c.policy = n % 3u;
    const std::uint32_t pool = 0x30001000u;
    const std::uint32_t ctr = 0x30001800u;
    fill_words(m, pool, 0x10u, rng);
    fill_words(m, 0x30002000u, 0x80u, rng);
    c.abi.gp[1] = pool;
    m.put(pool + 0x4u, pool + 0x4u);
    m.put(pool + 0x8u, pool + 0x4u);
    m.put(pool + 0xcu, pool + 0xcu);
    m.put(pool + 0x10u, pool + 0xcu);
    m.put(pool + 0x1cu, ctr);
    m.put(ctr, 0u);
    const std::uint32_t pages = (c.policy == 1u) ? 0u : (1u + (std::uint32_t(rng()) % 5u));
    m.put(stack + 4u, pages);
    if ((n % 29u) == 28u && c.policy != 0u) m.denied_write = pool + 0x18u;
    return c;
}

bool native(WorldState &s) {
    return owner::bridge(s, [](auto &v) { original::native_frame_misc_reference_38a37c(v); },
        [](auto &v, std::uint32_t t, std::uint32_t site) { original::dispatch(v, t, site, false); });
}
void reference(WorldState &s) { original::run_38a37c(s); }
} // namespace

int main(int argc, char **argv) try {
    const unsigned cases = argc > 1 ? unsigned(std::stoul(argv[1])) : 4000;
    const std::string mode = argc > 2 ? argv[2] : "";
    set_mode(mode, "HALO2_VERIFY_SOUND_SDK_INITIALIZE_MAPPING_POOL");
    std::mt19937 rng(0x38a37cu + (census_mode ? 1u : 0u) + (mode == "verify" ? 2u : 0u));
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
