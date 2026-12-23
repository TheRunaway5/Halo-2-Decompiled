// Validate native TU1.5 UI script startup init_ui_globals_and_screens (1976CF).
#include "native_tu15_frame_misc_harness.hpp"
#include "ui/native_tu15_ui_script_startup_init_ui_globals_and_screens.hpp"
#include <cstdio>
#include <cstdlib>
#include <random>
#include <string>

using namespace frame_misc_harness;
namespace owner = halo2::native_ui_script_startup_init_ui_globals_and_screens_detail;

namespace original {
using namespace halo2::physics_world_runtime_detail;
static constexpr std::uint32_t selected(std::uint32_t v, halo2::SourcePhysicsContactImage) { return v; }
static void run_126850(WorldState &s) { log_call(entry_hash(s, 0x126850u)); s.gp[0] = 0x30001000u; s.pop(); }
static void run_25a71c(WorldState &s) { log_call(entry_hash(s, 0x25a71cu)); s.pop(); }
static void run_25b5ca(WorldState &s) { log_call(entry_hash(s, 0x25b5cau)); s.pop(); }
static void run_1ab975(WorldState &s) { log_call(entry_hash(s, 0x1ab975u)); s.pop(); }
static void run_13bc10(WorldState &s) { log_call(entry_hash(s, 0x13bc10u)); s.pop(); }
static void dispatch(WorldState &s, std::uint32_t target, std::uint32_t site, bool) {
    if (target == 0x126850u) { run_126850(s); return; }
    if (target == 0x25a71cu) { run_25a71c(s); return; }
    if (target == 0x25b5cau) { run_25b5ca(s); return; }
    if (target == 0x1ab975u) { run_1ab975(s); return; }
    if (target == 0x13bc10u) { run_13bc10(s); return; }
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
    m.put(0x51df98u, std::uint32_t(rng()));
    m.put(0x4fadb0u, std::uint32_t(rng()));
    if ((n % 31u) == 30u) m.drop(0x51df98u);
    return c;
}

bool native(WorldState &s) {
    return owner::bridge(
        s,
        [](auto &v) { original::native_frame_misc_reference_1976cf(v); },
        [](auto &v, std::uint32_t target, std::uint32_t site, bool tail) { original::dispatch(v, target, site, tail); });
}
void reference(WorldState &s) { original::run_1976cf(s); }
} // namespace

int main(int argc, char **argv) try {
    const unsigned cases = argc > 1 ? unsigned(std::stoul(argv[1])) : 4000;
    const std::string mode = argc > 2 ? argv[2] : "";
    set_mode(mode, "HALO2_VERIFY_UI_SCRIPT_STARTUP_INIT_UI_GLOBALS_AND_SCREENS");
    std::mt19937 rng(0x1976cfu + (census_mode ? 1u : 0u) + (mode == "verify" ? 2u : 0u));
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
