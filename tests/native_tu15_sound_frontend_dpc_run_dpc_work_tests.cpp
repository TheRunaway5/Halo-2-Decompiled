// Validate native TU1.5 sound frontend DPC run_dpc_work (3890F0).
#include "native_tu15_frame_misc_harness.hpp"
#include "audio/native_tu15_sound_frontend_dpc_run_dpc_work.hpp"
#include <cstdio>
#include <cstdlib>
#include <random>
#include <string>

using namespace frame_misc_harness;
namespace owner = halo2::native_sound_frontend_dpc_run_dpc_work_detail;

namespace original {
using namespace halo2::physics_world_runtime_detail;
static constexpr std::uint32_t selected(std::uint32_t v, halo2::SourcePhysicsContactImage) { return v; }
static void run_388978(WorldState &s) {
    log_call(mix(entry_hash(s, 0x388978u), 0x389113u));
    s.pop();
    s.gp[0] = 0u;
}
static void dispatch(WorldState &s, std::uint32_t target, std::uint32_t site, bool) {
    if (target == 0x388978u) { run_388978(s); return; }
    log_call(mix(entry_hash(s, target), site));
    s.pop();
    const std::uint32_t apu = r(s.memory, s.gp[4] + 8u, 4);
    s.gp[4] += 12u;
    const std::uint32_t rem = r(s.memory, apu + 0x4c4u, 4);
    if (rem > 0u) {
        w(s.memory, s.observe, 0x41b7f4u, apu + 0x4c4u, 4, rem - 1u);
        const std::uint32_t bits = r(s.memory, apu + 0x4c8u, 4);
        w(s.memory, s.observe, 0x41b7f4u, apu + 0x4c0u, 4, bits);
    }
    s.gp[0] = 1u;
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
    const std::uint32_t apu = 0x30001000u;
    c.abi.gp[1] = apu;
    m.put(0x41b7f4u, 0x80040000u);
    const unsigned shape = n % 3u;
    m.put(apu + 0x4c0u, 0u);
    m.put(apu + 0x4c4u, (shape == 0u) ? 0u : (1u + (std::uint32_t(rng()) % 2u)));
    m.put(apu + 0x4c8u, (shape == 2u) ? 0x41u : 0x01u);
    if ((n % 31u) == 30u && shape > 0u) m.denied_write = apu + 0x4c0u;
    return c;
}

bool native(WorldState &s) {
    return owner::bridge(s, [](auto &v) { original::native_frame_misc_reference_3890f0(v); },
        [](auto &v, std::uint32_t t, std::uint32_t site) { original::dispatch(v, t, site, false); });
}
void reference(WorldState &s) { original::run_3890f0(s); }
} // namespace

int main(int argc, char **argv) try {
    const unsigned cases = argc > 1 ? unsigned(std::stoul(argv[1])) : 4000;
    const std::string mode = argc > 2 ? argv[2] : "";
    set_mode(mode, "HALO2_VERIFY_SOUND_FRONTEND_DPC_RUN_DPC_WORK");
    std::mt19937 rng(0x3890f0u + (census_mode ? 1u : 0u) + (mode == "verify" ? 2u : 0u));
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
