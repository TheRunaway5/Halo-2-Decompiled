// Validate native TU1.5 sound frontend DPC service_buffer_notifier (38CAD7).
#include "native_tu15_frame_misc_harness.hpp"
#include "audio/native_tu15_sound_frontend_dpc_service_buffer_notifier.hpp"
#include <cstdio>
#include <cstdlib>
#include <random>
#include <string>

using namespace frame_misc_harness;
namespace owner = halo2::native_sound_frontend_dpc_service_buffer_notifier_detail;

namespace original {
using namespace halo2::physics_world_runtime_detail;
static constexpr std::uint32_t selected(std::uint32_t v, halo2::SourcePhysicsContactImage) { return v; }
static void run_3894e7(WorldState &s) {
    log_call(mix(entry_hash(s, 0x3894e7u), 0x38cae3u));
    s.pop();
    s.gp[4] += 4u;
    s.gp[0] = (policy == 0u) ? 0u : 1u;
}
static void run_38bfd8(WorldState &s) {
    log_call(mix(entry_hash(s, 0x38bfd8u), 0x38caf8u));
    s.pop();
    s.gp[4] += 4u;
}
static void dispatch(WorldState &s, std::uint32_t target, std::uint32_t site, bool) {
    if (target == 0x3894e7u) { run_3894e7(s); return; }
    if (target == 0x38bfd8u) { run_38bfd8(s); return; }
    log_call(mix(entry_hash(s, target), site));
    s.pop();
    s.gp[4] += 16u;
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
    c.policy = n % 3u;
    const std::uint32_t voice = 0x30001000u;
    const std::uint32_t entries = 0x30002000u;
    const std::uint32_t bset = 0x30003000u;
    const std::uint32_t vtbl = 0x30004000u;
    fill_words(m, voice, 0x24u, rng);
    fill_words(m, entries, 0x18u, rng);
    fill_words(m, bset, 0x8u, rng);
    c.abi.gp[1] = voice;
    m.put(voice, vtbl);
    m.put(vtbl + 0x1cu, 0x80050000u);
    m.put(voice + 0x68u, entries);
    m.put(voice + 0x80u, bset);
    m.put(bset + 0xau, (n % 2u == 0u) ? 4u : 0u, 1);
    if ((n % 29u) == 28u && c.policy != 0u) m.denied_write = entries + 0x3fu;
    return c;
}

bool native(WorldState &s) {
    return owner::bridge(s, [](auto &v) { original::native_frame_misc_reference_38cad7(v); },
        [](auto &v, std::uint32_t t, std::uint32_t site) { original::dispatch(v, t, site, false); });
}
void reference(WorldState &s) { original::run_38cad7(s); }
} // namespace

int main(int argc, char **argv) try {
    const unsigned cases = argc > 1 ? unsigned(std::stoul(argv[1])) : 4000;
    const std::string mode = argc > 2 ? argv[2] : "";
    set_mode(mode, "HALO2_VERIFY_SOUND_FRONTEND_DPC_SERVICE_BUFFER_NOTIFIER");
    std::mt19937 rng(0x38cad7u + (census_mode ? 1u : 0u) + (mode == "verify" ? 2u : 0u));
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
