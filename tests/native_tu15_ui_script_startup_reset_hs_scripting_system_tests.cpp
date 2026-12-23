// Validate native TU1.5 UI script startup reset_hs_scripting_system (212A20).
#include "native_tu15_frame_misc_harness.hpp"
#include "ui/native_tu15_ui_script_startup_reset_hs_scripting_system.hpp"
#include <cstdio>
#include <cstdlib>
#include <random>
#include <string>

using namespace frame_misc_harness;
namespace owner = halo2::native_ui_script_startup_reset_hs_scripting_system_detail;

namespace original {
using namespace halo2::physics_world_runtime_detail;
static constexpr std::uint32_t selected(std::uint32_t v, halo2::SourcePhysicsContactImage) { return v; }
static void run_16e510(WorldState &s) { log_call(entry_hash(s, 0x16e510u)); s.pop(); }
static void run_2aa6d0(WorldState &s) { log_call(entry_hash(s, 0x2aa6d0u)); s.pop(); }
static void run_16e600(WorldState &s) { log_call(entry_hash(s, 0x16e600u)); s.pop(); }
static void run_211360(WorldState &s) { log_call(entry_hash(s, 0x211360u)); s.pop(); }
static void dispatch(WorldState &s, std::uint32_t target, std::uint32_t site, bool) {
    if (target == 0x16e510u) { run_16e510(s); return; }
    if (target == 0x2aa6d0u) { run_2aa6d0(s); return; }
    if (target == 0x16e600u) { run_16e600(s); return; }
    if (target == 0x211360u) { run_211360(s); return; }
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
    const std::uint32_t scen = 0x30001000u;
    const std::uint32_t syntax = 0x30002000u;
    const std::uint32_t globals = 0x30003000u;
    const std::uint32_t secondary = 0x30004000u;
    fill_words(m, scen, 0x98u, rng);
    fill_words(m, syntax, 0x10u, rng);
    fill_words(m, globals, 0x10u, rng);
    fill_words(m, secondary, 0x10u, rng);
    m.put(0x505e6cu, syntax);
    m.put(0x5020b0u, globals);
    m.put(0x5020acu, secondary);

    const unsigned kind = n % 5u;
    m.put(0x474c20u, (kind == 0u) ? 0xffffffffu : 0x00010002u);
    m.put(0x4ecc20u, (kind == 1u) ? 0u : scen);
    m.put(syntax + 0x28u, (kind == 4u) ? 0x00000000u : 0x00020000u);
    if (kind == 2u) {
        m.put(scen + 0x1b8u, 0u);
        m.put(scen + 0x1d0u, 3u);
    } else if (kind == 3u) {
        m.put(scen + 0x1b8u, 2u);
        m.put(scen + 0x1d0u, 0u);
    } else {
        m.put(scen + 0x1b8u, 0u);
        m.put(scen + 0x1d0u, (n & 1u) ? 0u : 0xffffffffu);
    }
    if ((n % 31u) == 30u) m.drop(0x474c20u);
    return c;
}

bool native(WorldState &s) {
    return owner::bridge(
        s,
        [](auto &v) { original::native_frame_misc_reference_212a20(v); },
        [](auto &v, std::uint32_t target, std::uint32_t site, bool tail) { original::dispatch(v, target, site, tail); });
}
void reference(WorldState &s) { original::run_212a20(s); }
} // namespace

int main(int argc, char **argv) try {
    const unsigned cases = argc > 1 ? unsigned(std::stoul(argv[1])) : 4000;
    const std::string mode = argc > 2 ? argv[2] : "";
    set_mode(mode, "HALO2_VERIFY_UI_SCRIPT_STARTUP_RESET_HS_SCRIPTING_SYSTEM");
    std::mt19937 rng(0x212a20u + (census_mode ? 1u : 0u) + (mode == "verify" ? 2u : 0u));
    Totals t;
    for (unsigned n = 0; n < cases; ++n) {
        if (!compare(n, author(rng, n), native, reference, t)) return 1;
    }
    if (!census_mode) check_refusals(author(rng, 2u), native);
    report(cases, t, owner::coverage().load(), unsigned(owner::branch_count), mode);
    return 0;
} catch (const std::exception &e) {
    std::fprintf(stderr, "%s\n", e.what());
    return 1;
}
