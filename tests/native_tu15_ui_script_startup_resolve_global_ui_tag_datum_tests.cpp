// Validate native TU1.5 UI script startup resolve_global_ui_tag_datum (1410F5).
#include "native_tu15_frame_misc_harness.hpp"
#include "ui/native_tu15_ui_script_startup_resolve_global_ui_tag_datum.hpp"
#include <cstdio>
#include <cstdlib>
#include <random>
#include <string>

using namespace frame_misc_harness;
namespace owner = halo2::native_ui_script_startup_resolve_global_ui_tag_datum_detail;

namespace original {
using namespace halo2::physics_world_runtime_detail;
static constexpr std::uint32_t selected(std::uint32_t v, halo2::SourcePhysicsContactImage) { return v; }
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
    const std::uint32_t globals = 0x30001000u;
    const std::uint32_t table = 0x30002000u;
    const bool empty = (n & 1u) == 0u;
    const std::int16_t idx = std::int16_t(int(n % 7u) - 1);
    c.abi.gp[1] = (c.abi.gp[1] & 0xffff0000u) | std::uint32_t(std::uint16_t(idx));
    m.put(0x4ecc1cu, globals);
    m.put(globals + 0x110u, empty ? 0u : (1u + (n % 8u)));
    m.put(globals + 0x114u, table);
    const std::uint32_t target_base = empty ? 0u : table;
    const std::uint32_t entry_addr = target_base + std::uint32_t(std::int32_t(idx)) * 8u + 4u;
    m.put(entry_addr, std::uint32_t(rng()));
    if ((n % 31u) == 30u) m.drop(entry_addr);
    return c;
}

bool native(WorldState &s) {
    return owner::bridge(s, [](auto &v) { original::native_frame_misc_reference_1410f5(v); });
}
void reference(WorldState &s) { original::run_1410f5(s); }
} // namespace

int main(int argc, char **argv) try {
    const unsigned cases = argc > 1 ? unsigned(std::stoul(argv[1])) : 4000;
    const std::string mode = argc > 2 ? argv[2] : "";
    set_mode(mode, "HALO2_VERIFY_UI_SCRIPT_STARTUP_RESOLVE_GLOBAL_UI_TAG_DATUM");
    std::mt19937 rng(0x1410f5u + (census_mode ? 1u : 0u) + (mode == "verify" ? 2u : 0u));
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
