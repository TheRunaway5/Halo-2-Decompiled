// Validate native TU1.5 sound frontend DPC update_pause_state (38B2DA).
#include "native_tu15_frame_misc_harness.hpp"
#include "audio/native_tu15_sound_frontend_dpc_update_pause_state.hpp"
#include <cstdio>
#include <cstdlib>
#include <random>
#include <string>

using namespace frame_misc_harness;
namespace owner = halo2::native_sound_frontend_dpc_update_pause_state_detail;

namespace original {
using namespace halo2::physics_world_runtime_detail;
static constexpr std::uint32_t selected(std::uint32_t v, halo2::SourcePhysicsContactImage) { return v; }
static void run_383d70(WorldState &s) { log_call(mix(entry_hash(s, 0x383d70u), 0x38b2f0u)); s.pop(); }
static void run_383d92(WorldState &s) { log_call(mix(entry_hash(s, 0x383d92u), 0x38b3b1u)); s.pop(); }
static void run_38a99e(WorldState &s) {
    log_call(mix(entry_hash(s, 0x38a99eu), 0x38b3a9u));
    s.pop();
    w(s.memory, s.observe, 0x38a99eu, s.gp[1], 2, r(s.memory, s.gp[1], 2) | (s.gp[2] & 0xffffu));
}
static void dispatch(WorldState &s, std::uint32_t target, std::uint32_t site, bool) {
    if (target == 0x383d70u) { run_383d70(s); return; }
    if (target == 0x383d92u) { run_383d92(s); return; }
    if (target == 0x38a99eu) { run_38a99eu(s); return; }
    log_call(mix(entry_hash(s, target), site));
    s.pop();
    if (target == 0x38c5cau) {
        w(s.memory, s.observe, 0x38c5cau, s.gp[1], 2, r(s.memory, s.gp[1], 2) & (s.gp[2] & 0xffffu));
    } else {
        s.gp[4] += 4u;
        s.gp[0] = (policy == 3u) ? 0x80004005u : 0u;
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
    fill_words(m, stack - 0x40u, 0x20u, rng);
    m.put(stack, 0x00123456u);
    random_abi(rng, c, stack);
    const std::uint32_t voice = 0x30001000u;
    fill_words(m, voice, 0x20u, rng);
    c.abi.gp[1] = voice;
    const unsigned shape = n % 8u;
    static constexpr std::uint16_t cur_tbl[]{0x0043u, 0x0003u, 0x0040u, 0x0003u, 0x0043u, 0x0007u, 0x0003u, 0x0403u};
    static constexpr std::uint32_t arg_tbl[]{0x0040u, 0x0040u, 0x0000u, 0x0004u, 0x0000u, 0x0400u, 0x0444u, 0x0000u};
    m.put(voice + 0x12u, cur_tbl[shape], 2);
    m.put(stack + 4u, arg_tbl[shape] | (std::uint32_t(rng()) & ~0x444u));
    m.put(voice + 0x64u, (shape == 6u) ? 0u : (1u + (std::uint32_t(rng()) % 3u)), 1);
    m.put(0xfe820010u, 0x40u);
    m.put(0xfe820140u, 0u);
    if ((n % 31u) == 30u && shape == 1u) m.denied_write = 0xfe820140u;
    return c;
}

bool native(WorldState &s) {
    return owner::bridge(s, [](auto &v) { original::native_frame_misc_reference_38b2da(v); },
        [](auto &v, std::uint32_t t, std::uint32_t site) { original::dispatch(v, t, site, false); });
}
void reference(WorldState &s) { original::run_38b2da(s); }
} // namespace

int main(int argc, char **argv) try {
    const unsigned cases = argc > 1 ? unsigned(std::stoul(argv[1])) : 4000;
    const std::string mode = argc > 2 ? argv[2] : "";
    set_mode(mode, "HALO2_VERIFY_SOUND_FRONTEND_DPC_UPDATE_PAUSE_STATE");
    std::mt19937 rng(0x38b2dau + (census_mode ? 1u : 0u) + (mode == "verify" ? 2u : 0u));
    Totals t;
    for (unsigned n = 0; n < cases; ++n) {
        if (!compare(n, author(rng, n), native, reference, t)) return 1;
    }
    if (!census_mode) check_refusals(author(rng, 0u), native);
    report(cases, t, owner::coverage().load(), unsigned(owner::branch_count), mode);
    return 0;
} catch (const std::exception &e) {
    std::fprintf(stderr, "%s
", e.what());
    return 1;
}
