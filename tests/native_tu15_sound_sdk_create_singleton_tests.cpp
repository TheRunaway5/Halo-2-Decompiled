// Validate native TU1.5 sound SDK create_singleton (38780A).
#include "native_tu15_frame_misc_harness.hpp"
#include "audio/native_tu15_sound_sdk_create_singleton.hpp"
#include <cstdio>
#include <cstdlib>
#include <random>
#include <string>

using namespace frame_misc_harness;
namespace owner = halo2::native_sound_sdk_create_singleton_detail;

namespace original {
using namespace halo2::physics_world_runtime_detail;
static constexpr std::uint32_t selected(std::uint32_t v, halo2::SourcePhysicsContactImage) { return v; }
static void run_38524f(WorldState &s) { log_call(mix(entry_hash(s, 0x38524fu), 0x387817u)); s.pop(); s.gp[0] = r(s.memory, s.gp[4], 4); s.gp[4] += 4u; }
static void run_383d5f(WorldState &s) { log_call(mix(entry_hash(s, 0x383d5fu), 0x387827u)); s.pop(); s.gp[0] = (policy == 1u) ? 0u : 0x30002000u; }
static void run_384212(WorldState &s) { log_call(mix(entry_hash(s, 0x384212u), 0x387833u)); s.pop(); s.gp[0] = s.gp[1]; }
static void run_3876d1(WorldState &s) { log_call(mix(entry_hash(s, 0x3876d1u), 0x387853u)); s.pop(); s.gp[4] += 4u; s.gp[0] = (policy == 2u) ? 0x80004005u : 0u; }
static void dispatch(WorldState &s, std::uint32_t target, std::uint32_t site, bool) {
    if (target == 0x38524fu) { run_38524f(s); return; }
    if (target == 0x383d5fu) { run_383d5f(s); return; }
    if (target == 0x384212u) { run_384212(s); return; }
    if (target == 0x3876d1u) { run_3876d1(s); return; }
    log_call(mix(entry_hash(s, target), site));
    s.pop();
    s.gp[4] += 4u;
    s.gp[0] = 0u;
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
    const std::uint32_t out = 0x30001000u;
    const std::uint32_t vtbl = 0x30003000u;
    m.put(stack + 4u, out);
    m.put(out, 0u);
    m.put(0x391278u, (c.policy == 0u) ? 0x30002000u : 0u);
    m.put(0x30002000u, vtbl);
    m.put(vtbl + 8u, 0x80060000u);
    if ((n % 29u) == 28u && c.policy != 1u && c.policy != 2u) m.denied_write = out;
    return c;
}

bool native(WorldState &s) {
    return owner::bridge(s, [](auto &v) { original::native_frame_misc_reference_38780a(v); },
        [](auto &v, std::uint32_t t, std::uint32_t site) { original::dispatch(v, t, site, false); });
}
void reference(WorldState &s) { original::run_38780a(s); }
} // namespace

int main(int argc, char **argv) try {
    const unsigned cases = argc > 1 ? unsigned(std::stoul(argv[1])) : 4000;
    const std::string mode = argc > 2 ? argv[2] : "";
    set_mode(mode, "HALO2_VERIFY_SOUND_SDK_CREATE_SINGLETON");
    std::mt19937 rng(0x38780au + (census_mode ? 1u : 0u) + (mode == "verify" ? 2u : 0u));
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
