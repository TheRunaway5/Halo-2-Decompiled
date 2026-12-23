// Validate native TU1.5 UI script startup reset_ui_globals_and_screens (1976FE).
#include "native_tu15_frame_misc_harness.hpp"
#include "ui/native_tu15_ui_script_startup_reset_ui_globals_and_screens.hpp"
#include <cstdio>
#include <cstdlib>
#include <random>
#include <string>

using namespace frame_misc_harness;
namespace owner = halo2::native_ui_script_startup_reset_ui_globals_and_screens_detail;

namespace original {
using namespace halo2::physics_world_runtime_detail;
static constexpr std::uint32_t selected(std::uint32_t v, halo2::SourcePhysicsContactImage) { return v; }
static void run_1410f5(WorldState &s) {
    log_call(entry_hash(s, 0x1410f5u));
    s.gp[0] = 0x12340005u;
    s.pop();
}
static void run_13bc32(WorldState &s) { log_call(entry_hash(s, 0x13bc32u)); s.pop(); }
static void dispatch(WorldState &s, std::uint32_t target, std::uint32_t site, bool) {
    if (target == 0x1410f5u) { run_1410f5(s); return; }
    if (target == 0x13bc32u) { run_13bc32(s); return; }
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
    if ((n & 2u) != 0u) c.abi.eflags |= 1024u;
    else c.abi.eflags &= ~1024u;
    const std::uint32_t flags_buf = 0x30001000u;
    const std::uint32_t tags_buf = 0x30002000u;
    const std::uint32_t dialog_buf = 0x30005000u;
    const std::uint32_t toast_buf = 0x30008000u;
    const std::uint32_t alert_buf = 0x3000c000u;
    m.put(0x51df98u, flags_buf);
    m.put(0x4fadb0u, (n & 1u) ? 1u : 0u);
    m.put(0x4f0414u, tags_buf);
    m.put(0x50eeccu, dialog_buf);
    m.put(0x50eed0u, toast_buf);
    m.put(0x52be3cu, alert_buf);
    m.put(0x51df94u, std::uint32_t(rng()));
    fill_words(m, flags_buf - 0x10u, 0x10u, rng);
    m.put(tags_buf + 5u * 0x10u + 8u, std::uint32_t(rng()));
    if (c.abi.eflags & 1024u) {
        fill_words(m, dialog_buf - 0x13a4u, 0x4eau, rng);
        fill_words(m, toast_buf - 0xbcu, 0x30u, rng);
        fill_words(m, alert_buf - 0xbc4u, 0x2f2u, rng);
    } else {
        fill_words(m, dialog_buf, 0x4eau, rng);
        fill_words(m, toast_buf, 0x30u, rng);
        fill_words(m, alert_buf, 0x2f2u, rng);
    }
    if ((n % 31u) == 30u) m.drop(0x51df98u);
    return c;
}

bool native(WorldState &s) {
    return owner::bridge(
        s,
        [](auto &v) { original::native_frame_misc_reference_1976fe(v); },
        [](auto &v, std::uint32_t target, std::uint32_t site, bool tail) { original::dispatch(v, target, site, tail); });
}
void reference(WorldState &s) { original::run_1976fe(s); }
} // namespace

int main(int argc, char **argv) try {
    const unsigned cases = argc > 1 ? unsigned(std::stoul(argv[1])) : 4000;
    const std::string mode = argc > 2 ? argv[2] : "";
    set_mode(mode, "HALO2_VERIFY_UI_SCRIPT_STARTUP_RESET_UI_GLOBALS_AND_SCREENS");
    std::mt19937 rng(0x1976feu + (census_mode ? 1u : 0u) + (mode == "verify" ? 2u : 0u));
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
