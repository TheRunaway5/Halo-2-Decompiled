// Validate native TU1.5 sound SDK directsound_create (387877).
#include "native_tu15_frame_misc_harness.hpp"
#include "audio/native_tu15_sound_sdk_directsound_create.hpp"
#include <cstdio>
#include <cstdlib>
#include <random>
#include <string>

using namespace frame_misc_harness;
namespace owner = halo2::native_sound_sdk_directsound_create_detail;

namespace original {
using namespace halo2::physics_world_runtime_detail;
static constexpr std::uint32_t selected(std::uint32_t v, halo2::SourcePhysicsContactImage) { return v; }
static void run_383f7e(WorldState &s) { log_call(mix(entry_hash(s, 0x383f7eu), 0x38787du)); s.pop(); s.gp[0] = (policy & 1u); }
static void run_38780a(WorldState &s) {
    log_call(mix(entry_hash(s, 0x38780au), 0x387889u));
    s.pop();
    const std::uint32_t out = r(s.memory, s.gp[4], 4);
    s.gp[4] += 4u;
    if (policy & 2u) {
        s.gp[0] = 0x8007000eu;
    } else {
        w(s.memory, s.observe, 0x38780au, out, 4, (policy == 0u) ? 0u : 0x30002000u);
        s.gp[0] = 0u;
    }
}
static void dispatch(WorldState &s, std::uint32_t target, std::uint32_t site, bool) {
    if (target == 0x383f7eu) { run_383f7e(s); return; }
    if (target == 0x38780au) { run_38780a(s); return; }
    log_call(mix(entry_hash(s, target), site));
    s.pop();
    s.gp[4] += 4u;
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
    m.put(stack + 8u, out);
    m.put(out, 0u);
    m.put(0x41b67cu, 0x80020000u);
    if ((n % 29u) == 28u && (c.policy & 2u) == 0u) m.denied_write = out;
    return c;
}

bool native(WorldState &s) {
    return owner::bridge(s, [](auto &v) { original::native_frame_misc_reference_387877(v); },
        [](auto &v, std::uint32_t t, std::uint32_t site) { original::dispatch(v, t, site, false); });
}
void reference(WorldState &s) { original::run_387877(s); }
} // namespace

int main(int argc, char **argv) try {
    const unsigned cases = argc > 1 ? unsigned(std::stoul(argv[1])) : 4000;
    const std::string mode = argc > 2 ? argv[2] : "";
    set_mode(mode, "HALO2_VERIFY_SOUND_SDK_DIRECTSOUND_CREATE");
    std::mt19937 rng(0x387877u + (census_mode ? 1u : 0u) + (mode == "verify" ? 2u : 0u));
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
