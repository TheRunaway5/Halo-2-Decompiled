// Validate native TU1.5 UI script startup create_named_datum_array (29FF80).
#include "native_tu15_frame_misc_harness.hpp"
#include "ui/native_tu15_ui_script_startup_create_named_datum_array.hpp"
#include <cstdio>
#include <cstdlib>
#include <random>
#include <string>

using namespace frame_misc_harness;
namespace owner = halo2::native_ui_script_startup_create_named_datum_array_detail;

namespace original {
using namespace halo2::physics_world_runtime_detail;
static constexpr std::uint32_t selected(std::uint32_t v, halo2::SourcePhysicsContactImage) { return v; }
static void run_11f390(WorldState &s) { log_call(entry_hash(s, 0x11f390u)); s.pop(); }
static void run_16e3d0(WorldState &s) { log_call(entry_hash(s, 0x16e3d0u)); s.gp[0] = 0x30005000u; s.pop(); s.gp[4] += 12u; }
static void dispatch(WorldState &s, std::uint32_t target, std::uint32_t site, bool) {
    if (target == 0x11f390u) { run_11f390(s); return; }
    if (target == 0x16e3d0u) { run_16e3d0(s); return; }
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
    fill_words(m, stack - 0x140u, 0x70u, rng);
    m.put(stack, 0x00123456u);
    random_abi(rng, c, stack);
    m.put(stack + 4u, (n & 1u) ? 0x14u : (0x4u + (n % 0x40u)));
    m.put(0x51df2cu, 0x30001000u);
    if ((n % 31u) == 30u) m.drop(0x51df2cu);
    return c;
}

bool native(WorldState &s) {
    return owner::bridge(
        s,
        [](auto &v) { original::native_frame_misc_reference_29ff80(v); },
        [](auto &v, std::uint32_t target, std::uint32_t site, bool tail) { original::dispatch(v, target, site, tail); });
}
void reference(WorldState &s) { original::run_29ff80(s); }
} // namespace

int main(int argc, char **argv) try {
    const unsigned cases = argc > 1 ? unsigned(std::stoul(argv[1])) : 4000;
    const std::string mode = argc > 2 ? argv[2] : "";
    set_mode(mode, "HALO2_VERIFY_UI_SCRIPT_STARTUP_CREATE_NAMED_DATUM_ARRAY");
    std::mt19937 rng(0x29ff80u + (census_mode ? 1u : 0u) + (mode == "verify" ? 2u : 0u));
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
