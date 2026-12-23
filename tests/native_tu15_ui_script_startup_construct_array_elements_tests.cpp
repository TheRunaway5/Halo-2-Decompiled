// Validate native TU1.5 UI script startup construct_array_elements (20650).
#include "native_tu15_frame_misc_harness.hpp"
#include "ui/native_tu15_ui_script_startup_construct_array_elements.hpp"
#include <cstdio>
#include <cstdlib>
#include <random>
#include <string>

using namespace frame_misc_harness;
namespace owner = halo2::native_ui_script_startup_construct_array_elements_detail;

namespace original {
using namespace halo2::physics_world_runtime_detail;
static constexpr std::uint32_t selected(std::uint32_t v, halo2::SourcePhysicsContactImage) { return v; }
static void dispatch(WorldState &s, std::uint32_t target, std::uint32_t site, bool) {
    log_call(mix(entry_hash(s, target), site));
    s.gp[0] = s.gp[1];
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
    fill_words(m, stack - 0x40u, 0x30u, rng);
    m.put(stack, 0x00123456u);
    random_abi(rng, c, stack);
    const std::uint32_t base = 0x30001000u + (std::uint32_t(rng() % 16u) * 4u);
    const std::uint32_t stride = 4u + (std::uint32_t(rng() % 16u) * 4u);
    const std::uint32_t counts[6]{0u, 0xffffffffu, 0xfffffffeu, 1u, 2u, 4u};
    const std::uint32_t count = counts[n % 6u];
    const std::uint32_t ctor = 0x0023b813u + ((n % 3u) * 0x10u);
    m.put(stack + 0x4u, base);
    m.put(stack + 0x8u, stride);
    m.put(stack + 0xcu, count);
    m.put(stack + 0x10u, ctor);
    if ((n % 31u) == 30u) m.drop(stack + 0xcu);
    return c;
}

bool native(WorldState &s) {
    return owner::bridge(
        s,
        [](auto &v) { original::native_frame_misc_reference_20650(v); },
        [](auto &v, std::uint32_t target, std::uint32_t site, bool tail) { original::dispatch(v, target, site, tail); });
}
void reference(WorldState &s) { original::run_20650(s); }
} // namespace

int main(int argc, char **argv) try {
    const unsigned cases = argc > 1 ? unsigned(std::stoul(argv[1])) : 4000;
    const std::string mode = argc > 2 ? argv[2] : "";
    set_mode(mode, "HALO2_VERIFY_UI_SCRIPT_STARTUP_CONSTRUCT_ARRAY_ELEMENTS");
    std::mt19937 rng(0x20650u + (census_mode ? 1u : 0u) + (mode == "verify" ? 2u : 0u));
    Totals t;
    for (unsigned n = 0; n < cases; ++n) {
        if (!compare(n, author(rng, n), native, reference, t)) return 1;
    }
    if (!census_mode) check_refusals(author(rng, 4u), native);
    report(cases, t, owner::coverage().load(), unsigned(owner::branch_count), mode);
    return 0;
} catch (const std::exception &e) {
    std::fprintf(stderr, "%s\n", e.what());
    return 1;
}
