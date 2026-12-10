// Validate native TU1.5 AC97 DSP engine initialization (38E2E0).
#include "native_tu15_frame_misc_harness.hpp"
#include "audio/native_tu15_sound_ac97_init_dsp_engine.hpp"

using namespace frame_misc_harness;
namespace owner = halo2::native_sound_ac97_init_dsp_engine_detail;

namespace original {
using namespace halo2::physics_world_runtime_detail;
static constexpr std::uint32_t selected(std::uint32_t v, halo2::SourcePhysicsContactImage) { return v; }
static void dispatch(WorldState &s, std::uint32_t target, std::uint32_t site, bool) {
    log_call(mix(entry_hash(s, target), site));
    if (policy == 3u) throw std::runtime_error("Child rejected");
    s.pop();
    if (target == 0x387a32u) {
        s.gp[4] += 12u;
        s.gp[0] = (policy == 0u) ? 0u : 0x20026000u;
    }
}
static void run_38f5e2(WorldState &s) { log_call(entry_hash(s, 0x38f5e2u)); s.pop(); s.gp[0] = s.gp[1]; }
static void run_38f6f4(WorldState &s) { log_call(entry_hash(s, 0x38f6f4u)); s.pop(); s.gp[4] += 4u; }
static void run_38f66a(WorldState &s) { log_call(entry_hash(s, 0x38f66au)); s.pop(); s.gp[4] += 8u; }
static void run_38f692(WorldState &s) { log_call(entry_hash(s, 0x38f692u)); s.pop(); s.gp[4] += 8u; }
static void run_38851e(WorldState &s) { log_call(entry_hash(s, 0x38851eu)); s.pop(); s.gp[4] += 8u; }
static void run_38f5ef(WorldState &s) { log_call(entry_hash(s, 0x38f5efu)); s.pop(); s.gp[0] = 0x20027000u; }
#include "body.inc"
#include "reference.inc"
} // namespace original

namespace {
Case author(std::mt19937 &rng, unsigned n) {
    Case c;
    auto &m = c.memory;
    const auto pick = [&](std::uint32_t k) { return std::uint32_t(rng() % k); };
    const unsigned shape = n % 9u;
    const auto stack = 0x20010800u + pick(32u) * 4u;
    constexpr std::uint32_t eng = 0x20020000u, pt = 0x20022000u, st = 0x20027000u;
    for (std::uint32_t at = stack - 0x60u; at < stack + 0x20u; at += 4u) m.put(at, std::uint32_t(rng()));
    m.put(stack, 0x38e500u);
    m.put(eng + 0xcu, 0x20023000u);
    m.put(eng + 0x10u, shape == 0u ? 0x20025000u : 0u);
    m.put(0x391404u, 0x11220000u);
    m.put(0x391378u, 0x8000u);
    m.put(0x391400u, pt);
    m.put(0x391374u, 0x40000000u);
    m.put(0x390b70u, shape == 0u ? 0x0u : 0x2000u);
    m.put(0x390b74u, shape == 0u ? 0x0u : 0x1000u);
    for (std::uint32_t off = 0u; off < 0x80u; off += 4u) m.put(pt + off, std::uint32_t(rng()));
    for (std::uint32_t reg : {0xfe85fffcu, 0xfe80204cu, 0xfe85ff00u, 0xfe85ff04u, 0xfe8020e0u,
                              0xfe804024u, 0xfe804028u, 0xfe804034u, 0xfe804038u,
                              0xfe85ff5cu, 0xfe85ff10u, 0xfe85ff14u}) m.put(reg, 0u);
    for (std::uint32_t off = 0u; off < 0x14u; off += 4u) m.put(st + off, 0u);
    std::uint32_t cfg = 0u;
    if (shape == 2u) cfg = 2u;
    else if (shape == 3u) cfg = 0x10001u;
    else if (shape == 4u) cfg = 1u;
    else cfg = 0u;
    m.put(0x390be4u, cfg);
    if (shape == 6u) m.drop(0x391404u);
    if (shape == 7u) m.denied_write = 0xfe85ff10u;
    random_abi(rng, c, stack);
    c.abi.gp[1] = eng;
    c.policy = (shape == 1u) ? 0u : (shape == 8u ? 3u : 1u);
    return c;
}
bool native(WorldState &s) {
    return owner::bridge(s, [](auto &v) { original::native_frame_misc_reference_38e2e0(v); },
        [](auto &v, std::uint32_t target, std::uint32_t site) { original::dispatch(v, target, site, false); },
        [](auto &v) { original::run_38f5e2(v); },
        [](auto &v) { original::run_38f6f4(v); },
        [](auto &v) { original::run_38f66a(v); },
        [](auto &v) { original::run_38f692(v); },
        [](auto &v) { original::run_38851e(v); },
        [](auto &v) { original::run_38f5ef(v); });
}
void reference(WorldState &s) { original::run_38e2e0(s); }
} // namespace

int main(int argc, char **argv) try {
    const unsigned cases = argc > 1 ? unsigned(std::stoul(argv[1])) : 4000;
    const std::string mode = argc > 2 ? argv[2] : "";
    set_mode(mode, "HALO2_VERIFY_SOUND_AC97_INIT_DSP_ENGINE");
    std::mt19937 rng(0x38e2e0u + (census_mode ? 1u : 0u) + (mode == "verify" ? 2u : 0u));
    Totals t;
    for (unsigned n = 0; n < cases; ++n) if (!compare(n, author(rng, n), native, reference, t)) return 1;
    if (!census_mode) check_refusals(author(rng, 4u), native);
    report(cases, t, owner::coverage().load(), unsigned(owner::branch_count), mode);
    return 0;
} catch (const std::exception &e) { std::fprintf(stderr, "%s\n", e.what()); return 1; }
