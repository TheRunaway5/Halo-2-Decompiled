// Validate native TU1.5 UI script startup init_ui_screen_globals (13BC10).
#include "native_tu15_frame_misc_harness.hpp"
#include "ui/native_tu15_ui_script_startup_init_ui_screen_globals.hpp"
#include <cstdio>
#include <cstdlib>
#include <random>
#include <string>

using namespace frame_misc_harness;
namespace owner = halo2::native_ui_script_startup_init_ui_screen_globals_detail;

namespace original {
using namespace halo2::physics_world_runtime_detail;
static constexpr std::uint32_t selected(std::uint32_t v, halo2::SourcePhysicsContactImage) { return v; }
static void run_126850(WorldState &s) {
    log_call(entry_hash(s, 0x126850u));
    s.gp[0] = 0x30001000u;
    s.pop();
}
static void run_13d710(WorldState &s) {
    log_call(entry_hash(s, 0x13d710u));
    s.pop();
}
static void dispatch(WorldState &s, std::uint32_t target, std::uint32_t site, bool) {
    if (target == 0x126850u) { run_126850(s); return; }
    if (target == 0x13d710u) { run_13d710(s); return; }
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
    if ((n & 3u) == 3u) c.abi.eflags |= 1024u;
    else c.abi.eflags &= ~1024u;
    m.put(0x51df4cu, std::uint32_t(rng()));
    fill_words(m, 0x4f3220u - 0x80u, 0x40u, rng);
    if ((n % 31u) == 30u) m.drop(0x51df4cu);
    return c;
}

bool native(WorldState &s) {
    return owner::bridge(
        s,
        [](auto &v) { original::native_frame_misc_reference_13bc10(v); },
        [](auto &v, std::uint32_t target, std::uint32_t site, bool tail) { original::dispatch(v, target, site, tail); });
}
void reference(WorldState &s) { original::run_13bc10(s); }
} // namespace

int main(int argc, char **argv) try {
    const unsigned cases = argc > 1 ? unsigned(std::stoul(argv[1])) : 4000;
    const std::string mode = argc > 2 ? argv[2] : "";
    set_mode(mode, "HALO2_VERIFY_UI_SCRIPT_STARTUP_INIT_UI_SCREEN_GLOBALS");
    std::mt19937 rng(0x13bc10u + (census_mode ? 1u : 0u) + (mode == "verify" ? 2u : 0u));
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
