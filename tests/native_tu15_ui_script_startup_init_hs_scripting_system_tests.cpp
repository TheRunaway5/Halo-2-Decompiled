// Validate native TU1.5 UI script startup init_hs_scripting_system (2129D0).
#include "native_tu15_frame_misc_harness.hpp"
#include "ui/native_tu15_ui_script_startup_init_hs_scripting_system.hpp"
#include <cstdio>
#include <cstdlib>
#include <random>
#include <string>

using namespace frame_misc_harness;
namespace owner = halo2::native_ui_script_startup_init_hs_scripting_system_detail;

namespace original {
using namespace halo2::physics_world_runtime_detail;
static constexpr std::uint32_t selected(std::uint32_t v, halo2::SourcePhysicsContactImage) { return v; }
static void run_16e4b0(WorldState &s) { log_call(entry_hash(s, 0x16e4b0u)); s.pop(); s.gp[4] += 24u; }
static void run_1e6fb0(WorldState &s) { log_call(entry_hash(s, 0x1e6fb0u)); s.pop(); }
static void run_2112b0(WorldState &s) { log_call(entry_hash(s, 0x2112b0u)); s.pop(); }
static void run_212a20(WorldState &s) { log_call(entry_hash(s, 0x212a20u)); s.pop(); }
static void dispatch(WorldState &s, std::uint32_t target, std::uint32_t site, bool) {
    if (target == 0x16e4b0u) { run_16e4b0(s); return; }
    if (target == 0x1e6fb0u) { run_1e6fb0(s); return; }
    if (target == 0x2112b0u) { run_2112b0(s); return; }
    if (target == 0x212a20u) { run_212a20(s); return; }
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
    m.put(0x474cb8u, alloc_obj);
    m.put(alloc_obj, vtable);
    m.put(vtable, (n & 1u) ? 0x00300002u : 0x00300001u);
    m.put(0x505e6cu, std::uint32_t(rng()));
    if ((n % 31u) == 30u) m.drop(0x474cb8u);
    return c;
}

bool native(WorldState &s) {
    return owner::bridge(
        s,
        [](auto &v) { original::native_frame_misc_reference_2129d0(v); },
        [](auto &v, std::uint32_t target, std::uint32_t site, bool tail) { original::dispatch(v, target, site, tail); });
}
void reference(WorldState &s) { original::run_2129d0(s); }
} // namespace

int main(int argc, char **argv) try {
    const unsigned cases = argc > 1 ? unsigned(std::stoul(argv[1])) : 4000;
    const std::string mode = argc > 2 ? argv[2] : "";
    set_mode(mode, "HALO2_VERIFY_UI_SCRIPT_STARTUP_INIT_HS_SCRIPTING_SYSTEM");
    std::mt19937 rng(0x2129d0u + (census_mode ? 1u : 0u) + (mode == "verify" ? 2u : 0u));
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
