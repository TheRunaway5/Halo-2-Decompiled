// Validate native TU1.5 sound frontend DPC wait_dsp_idle (388915).
#include "native_tu15_frame_misc_harness.hpp"
#include "audio/native_tu15_sound_frontend_dpc_wait_dsp_idle.hpp"
#include <cstdio>
#include <cstdlib>
#include <random>
#include <string>

using namespace frame_misc_harness;
namespace owner = halo2::native_sound_frontend_dpc_wait_dsp_idle_detail;

namespace original {
using namespace halo2::physics_world_runtime_detail;
static constexpr std::uint32_t selected(std::uint32_t v, halo2::SourcePhysicsContactImage) { return v; }
static void run_38e574(WorldState &s) {
    log_call(mix(entry_hash(s, 0x38e574u), 0x388937u));
    s.pop();
    const std::uint32_t flag = r(s.memory, s.gp[4], 4);
    s.gp[4] += 4u;
    if (flag == 0u && policy == 0u) {
        const std::uint32_t wb = r(s.memory, 0x391380u, 4);
        const std::uint32_t seq = r(s.memory, 0x3911e4u, 4);
        w(s.memory, s.observe, 0x38e574u, wb, 4, seq);
    }
}
static void dispatch(WorldState &s, std::uint32_t target, std::uint32_t site, bool) {
    if (target == 0x38e574u) { run_38e574(s); return; }
    log_call(mix(entry_hash(s, target), site));
    s.pop();
    s.gp[4] += 4u;
    if (policy == 1u) {
        const std::uint32_t wb = r(s.memory, 0x391380u, 4);
        const std::uint32_t seq = r(s.memory, 0x3911e4u, 4);
        w(s.memory, s.observe, 0x41b7b8u, wb, 4, seq);
    } else if (policy == 2u && s.gp[3] <= 98u) {
        const std::uint32_t wb = r(s.memory, 0x391380u, 4);
        const std::uint32_t seq = r(s.memory, 0x3911e4u, 4);
        w(s.memory, s.observe, 0x41b7b8u, wb, 4, seq);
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
    c.policy = n % 4u;
    const std::uint32_t wb = 0x30001000u;
    m.put(0x3911e4u, std::uint32_t(rng()));
    m.put(0x391380u, wb);
    m.put(0x391384u, std::uint32_t(rng()));
    m.put(wb, 0u);
    m.put(0xfe801324u, 0u);
    m.put(0xfe801334u, 0u);
    m.put(0x41b7b8u, 0x80030000u);
    if ((n % 37u) == 36u) m.denied_write = 0xfe801324u;
    return c;
}

bool native(WorldState &s) {
    return owner::bridge(s, [](auto &v) { original::native_frame_misc_reference_388915(v); },
        [](auto &v, std::uint32_t t, std::uint32_t site) { original::dispatch(v, t, site, false); });
}
void reference(WorldState &s) { original::run_388915(s); }
} // namespace

int main(int argc, char **argv) try {
    const unsigned cases = argc > 1 ? unsigned(std::stoul(argv[1])) : 4000;
    const std::string mode = argc > 2 ? argv[2] : "";
    set_mode(mode, "HALO2_VERIFY_SOUND_FRONTEND_DPC_WAIT_DSP_IDLE");
    std::mt19937 rng(0x388915u + (census_mode ? 1u : 0u) + (mode == "verify" ? 2u : 0u));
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
