// Validate native TU1.5 UI script startup construct_saved_game_ui_context (14A17D).
#include "native_tu15_frame_misc_harness.hpp"
#include "ui/native_tu15_ui_script_startup_construct_saved_game_ui_context.hpp"
#include <cstdio>
#include <cstdlib>
#include <random>
#include <string>

using namespace frame_misc_harness;
namespace owner = halo2::native_ui_script_startup_construct_saved_game_ui_context_detail;

namespace original {
using namespace halo2::physics_world_runtime_detail;
static constexpr std::uint32_t selected(std::uint32_t v, halo2::SourcePhysicsContactImage) { return v; }
static void run_23b649(WorldState &s) { log_call(entry_hash(s, 0x23b649u)); s.pop(); }
static void run_20650(WorldState &s) { log_call(entry_hash(s, 0x20650u)); s.pop(); s.gp[4] += 16u; }
static void run_23c17a(WorldState &s) { log_call(entry_hash(s, 0x23c17au)); s.pop(); }
static void run_23c1be(WorldState &s) { log_call(entry_hash(s, 0x23c1beu)); s.pop(); }
static void run_23b823(WorldState &s) { log_call(entry_hash(s, 0x23b823u)); s.pop(); }
static void dispatch(WorldState &s, std::uint32_t target, std::uint32_t site, bool) {
    if (target == 0x23b649u) { run_23b649(s); return; }
    if (target == 0x20650u) { run_20650(s); return; }
    if (target == 0x23c17au) { run_23c17a(s); return; }
    if (target == 0x23c1beu) { run_23c1be(s); return; }
    if (target == 0x23b823u) { run_23b823(s); return; }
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
    const std::uint32_t ctx = 0x30001000u;
    c.abi.gp[6] = ctx;
    fill_words(m, ctx + 0x1248u, 8u, rng);
    if ((n % 31u) == 30u) m.drop(ctx + 0x1258u);
    return c;
}

bool native(WorldState &s) {
    return owner::bridge(
        s,
        [](auto &v) { original::native_frame_misc_reference_14a17d(v); },
        [](auto &v, std::uint32_t target, std::uint32_t site, bool tail) { original::dispatch(v, target, site, tail); });
}
void reference(WorldState &s) { original::run_14a17d(s); }
} // namespace

int main(int argc, char **argv) try {
    const unsigned cases = argc > 1 ? unsigned(std::stoul(argv[1])) : 4000;
    const std::string mode = argc > 2 ? argv[2] : "";
    set_mode(mode, "HALO2_VERIFY_UI_SCRIPT_STARTUP_CONSTRUCT_SAVED_GAME_UI_CONTEXT");
    std::mt19937 rng(0x14a17du + (census_mode ? 1u : 0u) + (mode == "verify" ? 2u : 0u));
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
