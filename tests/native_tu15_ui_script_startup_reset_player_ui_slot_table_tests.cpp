// Validate native TU1.5 UI script startup reset_player_ui_slot_table (59670).
#include "native_tu15_frame_misc_harness.hpp"
#include "ui/native_tu15_ui_script_startup_reset_player_ui_slot_table.hpp"
#include <cstdio>
#include <cstdlib>
#include <random>
#include <string>

using namespace frame_misc_harness;
namespace owner = halo2::native_ui_script_startup_reset_player_ui_slot_table_detail;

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
    const std::uint32_t slot = n % 4u;
    c.abi.gp[2] = slot;
    if ((n & 3u) == 3u) c.abi.eflags |= 1024u;
    else c.abi.eflags &= ~1024u;
    m.put(0x4d61e0u, std::uint32_t(rng()));
    m.put(0x4d61e4u + slot * 4u, std::uint32_t(rng()));
    m.put(0x4da074u + slot * 4u, std::uint32_t(rng()));
    const std::uint32_t entry = 0x4d61f4u + slot * 0xfa0u;
    if (c.abi.eflags & 1024u) {
        fill_words(m, entry - 0xf9cu, 0x3e8u, rng);
    } else {
        fill_words(m, entry, 0x3e8u, rng);
    }
    if ((n % 31u) == 30u) m.drop(0x4d61e0u);
    return c;
}

bool native(WorldState &s) {
    return owner::bridge(s, [](auto &v) { original::native_frame_misc_reference_59670(v); });
}
void reference(WorldState &s) { original::run_59670(s); }
} // namespace

int main(int argc, char **argv) try {
    const unsigned cases = argc > 1 ? unsigned(std::stoul(argv[1])) : 4000;
    const std::string mode = argc > 2 ? argv[2] : "";
    set_mode(mode, "HALO2_VERIFY_UI_SCRIPT_STARTUP_RESET_PLAYER_UI_SLOT_TABLE");
    std::mt19937 rng(0x59670u + (census_mode ? 1u : 0u) + (mode == "verify" ? 2u : 0u));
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
