// Validate native TU1.5 scenario placement lights initializer (C29F0) against
// its source body in native_scenario_lights_tu15_generated.cpp.
#include "pstencil/native_tu15_scenario_lights_spawn.hpp"
#include "native_tu15_frame_misc_harness.hpp"

using namespace frame_misc_harness;
namespace owner = halo2::native_scenario_lights_spawn_detail;

namespace {
constexpr std::uint32_t scen_base = 0x10000000u;
constexpr std::uint32_t placements_base = 0x10010000u;
constexpr std::uint32_t palette_base = 0x10020000u;
constexpr std::uint32_t scratch = 0x10030000u;

void spawn_child(WorldState &s) {
    auto hash = entry_hash(s, 0xc2550u);
    hash = mix(hash, r(s.memory, s.gp[4] + 4u, 4));
    hash = mix(hash, r(s.memory, s.gp[4] + 8u, 4));
    hash = mix(hash, r(s.memory, s.gp[4] + 12u, 4));
    log_call(hash);
    w(s.memory, s.observe, 0xc2550u, scratch, 4, std::uint32_t(hash));
    std::mt19937_64 random(hash);
    s.gp[0] = std::uint32_t(random());
    s.gp[1] = std::uint32_t(random());
    s.gp[2] = std::uint32_t(random());
    s.flags.load(std::uint32_t(random()) & 0x8d5u);
    s.gp[4] += 16u; // ret 12
}
} // namespace

namespace original {
using namespace halo2::physics_world_runtime_detail;
static std::uint32_t selected(std::uint32_t p, SourcePhysicsContactImage) { return p; }
static void run_c2550(WorldState &s) { spawn_child(s); }
#include "body.inc"
#include "reference.inc"
} // namespace original

namespace {
Case author(std::mt19937 &rng, unsigned n) {
    Case c;
    auto &m = c.memory;
    const auto pick = [&](std::uint32_t k) { return std::uint32_t(rng() % k); };
    const unsigned shape = n % 8u;
    const auto stack = 0x20010080u + pick(32u) * 4u;

    for (std::uint32_t at = stack - 0x40u; at < stack + 0x40u; at += 4u) m.put(at, std::uint32_t(rng()));
    m.put(scratch, 0u);
    m.put(0x4ecc20u, scen_base);
    m.put(scen_base + 0xe8u, 5u);
    m.put(scen_base + 0xecu, placements_base);
    m.put(scen_base + 0xf0u, 3u);
    m.put(scen_base + 0xf4u, palette_base);

    // Palette entries 0..2: entry 0 valid, entry 1 invalid (-1), entry 2 valid
    m.put(palette_base + 0u * 0x28u + 4u, 0x11110001u);
    m.put(palette_base + 1u * 0x28u + 4u, 0xffffffffu);
    m.put(palette_base + 2u * 0x28u + 4u, 0x22220002u);

    // 5 placements hitting every filter path in one sweep: -1, -2, 3 (oob), 1 (tag -1), 2 (spawn)
    const std::int16_t indices[5]{-1, -2, 3, 1, 2};
    for (unsigned i = 0u; i < 5u; ++i) {
        m.put(placements_base + i * 0x6cu, static_cast<std::uint16_t>(indices[i]), 2);
    }

    std::uint32_t mode = 5u;
    if (shape == 0u) {
        m.put(scen_base + 0xe8u, 0u); // empty_placements
    } else if (shape == 1u) {
        mode = 4u;
    } else if (shape == 2u) {
        mode = 2u;
    } else if (shape == 3u) {
        m.put(scen_base + 0xe8u, 0xffffffffu); // negative count -> empty_placements
    } else if (shape == 7u) {
        const std::uint32_t targets[]{0x4ecc20u, scen_base + 0xe8u, placements_base, palette_base};
        m.drop(targets[pick(4u)]);
    }

    m.put(stack + 0x0u, 0xc29e0u + pick(0x100u));
    random_abi(rng, c, stack);
    c.abi.gp[0] = mode; // EAX
    return c;
}

bool native(WorldState &s) {
    return owner::bridge(s, [](auto &v) { original::native_frame_misc_reference_c29f0(v); }, spawn_child);
}
void reference(WorldState &s) { original::run_c29f0(s); }
} // namespace

int main(int argc, char **argv) try {
    const unsigned cases = argc > 1 ? unsigned(std::stoul(argv[1])) : 4000;
    const std::string mode = argc > 2 ? argv[2] : "";
    set_mode(mode, "HALO2_VERIFY_SCENARIO_LIGHTS_SPAWN");
    std::mt19937 rng(0xc29f0u + (census_mode ? 1u : 0u) + (mode == "verify" ? 2u : 0u));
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
