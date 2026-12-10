// Validate native TU1.5 renderer state reset (16AF0) against its source body
// in source_renderer_state_tu15_generated.cpp (and source_effect_particle_draw).
#include "rendering/renderer/native_tu15_renderer_state_reset.hpp"
#include "native_tu15_frame_misc_harness.hpp"

using namespace frame_misc_harness;
namespace owner = halo2::native_renderer_state_reset_detail;

namespace {
constexpr std::uint32_t state_base = 0x10000000u;
constexpr std::uint32_t scratch = 0x10010000u;

void dispatch_child(WorldState &s, std::uint32_t target, std::uint32_t site, bool tail) {
    if (tail || target != 0x188e0u || site != 0x16b01u) {
        throw std::runtime_error("Unexpected 16af0 dispatch");
    }
    auto hash = mix(entry_hash(s, target), site);
    hash = mix(hash, r(s.memory, s.gp[4] + 4u, 4));
    hash = mix(hash, r(s.memory, s.gp[4] + 8u, 4));
    log_call(hash);
    w(s.memory, s.observe, site, scratch, 4, std::uint32_t(hash));
    std::mt19937_64 random(hash);
    s.gp[0] = std::uint32_t(random());
    s.gp[1] = std::uint32_t(random());
    s.gp[2] = std::uint32_t(random());
    s.flags.load(std::uint32_t(random()) & 0x8d5u);
    s.gp[4] += 12u; // ret 8 (return addr + 2 pushed args)
}
} // namespace

namespace original {
using namespace halo2::physics_world_runtime_detail;
static std::uint32_t selected(std::uint32_t p, SourcePhysicsContactImage) { return p; }
static void dispatch(WorldState &s, std::uint32_t target, std::uint32_t site, bool tail) {
    dispatch_child(s, target, site, tail);
}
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
    m.put(0x46a0e4u, std::bit_cast<std::uint32_t>(float(int(pick(200u)) - 100) * 0.25f));

    for (std::uint32_t off : {0x0u, 0xcu, 0x10u, 0x14u, 0x18u, 0x1cu, 0x20u, 0x24u, 0x40u,
                              0x1320u, 0x1330u, 0x1360u, 0x1370u, 0x13a0u, 0x13b0u, 0x13e0u, 0x13f0u}) {
        m.put(state_base + off, std::uint32_t(rng()));
    }

    const std::uint32_t active_shader = (shape < 3u) ? 0u : (0x10020000u + pick(0x1000u) * 4u);
    m.put(state_base + 0x24u, active_shader);

    if (shape == 7u) {
        const std::uint32_t targets[]{state_base + 0x24u, 0x46a0e4u};
        m.drop(targets[pick(2u)]);
    }

    m.put(stack + 0x0u, 0x16a00u + pick(0x100u));
    random_abi(rng, c, stack);
    c.abi.gp[6] = state_base; // ESI
    return c;
}

bool native(WorldState &s) {
    return owner::bridge(s, [](auto &v) { original::native_frame_misc_reference_16af0(v); }, dispatch_child);
}
void reference(WorldState &s) { original::run_16af0(s); }
} // namespace

int main(int argc, char **argv) try {
    const unsigned cases = argc > 1 ? unsigned(std::stoul(argv[1])) : 4000;
    const std::string mode = argc > 2 ? argv[2] : "";
    set_mode(mode, "HALO2_VERIFY_RENDERER_STATE_RESET");
    std::mt19937 rng(0x16af0u + (census_mode ? 1u : 0u) + (mode == "verify" ? 2u : 0u));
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
