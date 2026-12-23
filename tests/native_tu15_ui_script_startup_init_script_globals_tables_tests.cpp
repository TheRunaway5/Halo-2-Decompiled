// Validate native TU1.5 UI script startup init_script_globals_tables (1E6FB0).
#include "native_tu15_frame_misc_harness.hpp"
#include "ui/native_tu15_ui_script_startup_init_script_globals_tables.hpp"
#include <cstdio>
#include <cstdlib>
#include <random>
#include <string>

using namespace frame_misc_harness;
namespace owner = halo2::native_ui_script_startup_init_script_globals_tables_detail;

namespace original {
using namespace halo2::physics_world_runtime_detail;
static constexpr std::uint32_t selected(std::uint32_t v, halo2::SourcePhysicsContactImage) { return v; }
static void run_16e450(WorldState &s) { log_call(entry_hash(s, 0x16e450u)); s.pop(); s.gp[4] += 12u; }
static void run_29ff80(WorldState &s) { log_call(entry_hash(s, 0x29ff80u)); s.gp[0] = 0x30004000u; s.pop(); s.gp[4] += 4u; }
static void dispatch(WorldState &s, std::uint32_t target, std::uint32_t site, bool) {
    if (target == 0x16e450u) { run_16e450(s); return; }
    if (target == 0x29ff80u) { run_29ff80(s); return; }
    log_call(mix(entry_hash(s, target), site));
    s.gp[0] = (target == 0x00300001u) ? 0u : 0x30003000u;
    s.pop();
    s.gp[4] += 4u;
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
    const std::uint32_t alloc_obj = 0x30001000u;
    const std::uint32_t vtable = 0x30002000u;
    m.put(0x51df2cu, alloc_obj);
    m.put(alloc_obj, vtable);
    m.put(vtable, (n & 1u) ? 0x00300002u : 0x00300001u);
    m.put(0x5020b0u, std::uint32_t(rng()));
    m.put(0x5020acu, std::uint32_t(rng()));
    fill_words(m, 0x30003000u, 0x10u, rng);
    if ((n % 31u) == 30u) m.drop(0x51df2cu);
    return c;
}

bool native(WorldState &s) {
    return owner::bridge(
        s,
        [](auto &v) { original::native_frame_misc_reference_1e6fb0(v); },
        [](auto &v, std::uint32_t target, std::uint32_t site, bool tail) { original::dispatch(v, target, site, tail); });
}
void reference(WorldState &s) { original::run_1e6fb0(s); }
} // namespace

int main(int argc, char **argv) try {
    const unsigned cases = argc > 1 ? unsigned(std::stoul(argv[1])) : 4000;
    const std::string mode = argc > 2 ? argv[2] : "";
    set_mode(mode, "HALO2_VERIFY_UI_SCRIPT_STARTUP_INIT_SCRIPT_GLOBALS_TABLES");
    std::mt19937 rng(0x1e6fb0u + (census_mode ? 1u : 0u) + (mode == "verify" ? 2u : 0u));
    Totals t;
    for (unsigned n = 0; n < cases; ++n) {
        if (!compare(n, author(rng, n), native, reference, t)) return 1;
    }
    if (!census_mode) check_refusals(author(rng, 1u), native);
    report(cases, t, owner::coverage().load(), unsigned(owner::branch_count), mode);
    return 0;
} catch (const std::exception &e) {
    std::fprintf(stderr, "%s\n", e.what());
    return 1;
}
