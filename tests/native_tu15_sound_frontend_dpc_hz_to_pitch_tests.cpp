// Validate native TU1.5 sound frontend DPC hz_to_pitch (38405A).
#include "native_tu15_frame_misc_harness.hpp"
#include "audio/native_tu15_sound_frontend_dpc_hz_to_pitch.hpp"
#include <bit>
#include <cstdio>
#include <cstdlib>
#include <random>
#include <string>

using namespace frame_misc_harness;
namespace owner = halo2::native_sound_frontend_dpc_hz_to_pitch_detail;

namespace original {
using namespace halo2::physics_world_runtime_detail;
static constexpr std::uint32_t selected(std::uint32_t v, halo2::SourcePhysicsContactImage) { return v; }
static std::uint32_t native_single_spill(long double x, std::uint16_t &status) {
    return owner::spill_single(x, status);
}
static void run_383da9(WorldState &s) {
    log_call(mix(entry_hash(s, 0x383da9u), 0x384061u));
    if (policy == 3u) throw std::runtime_error("Lock fault");
    s.pop();
    s.gp[0] ^= 0x1357u;
}
static void run_383dce(WorldState &s) {
    log_call(mix(entry_hash(s, 0x383dceu), 0x384098u));
    s.pop();
    s.gp[0] ^= 0x2468u;
}
static void dispatch(WorldState &s, std::uint32_t target, std::uint32_t site, bool) {
    if (target == 0x383da9u) { run_383da9(s); return; }
    if (target == 0x383dceu) { run_383dce(s); return; }
    log_call(mix(entry_hash(s, target), site));
    s.pop();
    const std::uint32_t arg = r(s.memory, s.gp[4], 4);
    s.gp[4] += 4u;
    s.gp[0] = (arg ^ 0x55aa1122u) + policy;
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
    const unsigned shape = n % 9u;
    std::uint32_t hz = 0xbb80u;
    if (shape >= 3u && shape < 6u) hz = (std::uint32_t(rng()) & 0x7fffffffu);
    else if (shape >= 6u) hz = (std::uint32_t(rng()) | 0x80000000u);
    if (hz == 0xbb80u && shape >= 3u) hz = 0x5622u;
    m.put(stack + 4u, hz);
    std::mt19937_64 frng(rng());
    m.put(0x46a0c8u, (n % 11u == 0u) ? special_float(frng) : 0x4f800000u);
    m.put(0x46a2f0u, (n % 13u == 0u) ? special_float(frng) : 0x37aec33eu);
    if ((n % 29u) == 28u && shape >= 3u) m.drop(0x46a2f0u);
    return c;
}

bool native(WorldState &s) {
    return owner::bridge(s, [](auto &v) { original::native_frame_misc_reference_38405a(v); },
        [](auto &v, std::uint32_t t, std::uint32_t site) { original::dispatch(v, t, site, false); });
}
void reference(WorldState &s) { original::run_38405a(s); }
} // namespace

int main(int argc, char **argv) try {
    const unsigned cases = argc > 1 ? unsigned(std::stoul(argv[1])) : 4000;
    const std::string mode = argc > 2 ? argv[2] : "";
    set_mode(mode, "HALO2_VERIFY_SOUND_FRONTEND_DPC_HZ_TO_PITCH");
    std::mt19937 rng(0x38405au + (census_mode ? 1u : 0u) + (mode == "verify" ? 2u : 0u));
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
