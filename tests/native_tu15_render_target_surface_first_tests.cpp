// Validate native TU1.5 render-target primary surface descriptor getter (1DCD0)
// against its source body in source_particle_target_tu15_generated.cpp.
#include "native_tu15_frame_misc_harness.hpp"
#include "rendering/effects/native_tu15_render_target_surface_first.hpp"

using namespace frame_misc_harness;
namespace owner = halo2::native_render_target_surface_first_detail;

namespace original {
using namespace halo2::physics_world_runtime_detail;
static std::uint32_t selected(std::uint32_t p, SourcePhysicsContactImage) { return p; }
#include "body.inc"
#include "reference.inc"
} // namespace original

namespace {
Case author(std::mt19937 &rng, unsigned n) {
    Case c;
    auto &m = c.memory;
    const auto pick = [&](std::uint32_t k) { return std::uint32_t(rng() % k); };
    const unsigned shape = n % 8u;
    const auto stack = 0x20010200u + pick(32u) * 4u;
    for (std::uint32_t at = stack - 0x20u; at < stack + 0x20u; at += 4u)
        m.put(at, std::uint32_t(rng()));
    m.put(stack, 0x14c21u);

    const std::uint32_t idx = pick(24u);
    const std::uint32_t entry = 0x4c1378u + idx * 0x98u;
    std::uint32_t handle = 1u + pick(0x1000u);
    std::uint8_t disabled = 0u;
    std::uint32_t count = 1u + pick(6u);

    switch (shape) {
    case 0: handle = 0u; break;
    case 1: disabled = 1u + static_cast<std::uint8_t>(pick(255u)); break;
    case 2: count = 0u; break;
    case 3: count = 0xffffffffu - pick(100u); break; // negative signed count
    case 4:
    case 5:
    case 6: break; // surface_found
    default: break;
    }

    m.put(entry + 0x88u, handle);
    m.put(entry + 0x95u, disabled, 1);
    m.put(entry + 0x78u, count);
    if (shape == 7u) {
        const std::uint32_t drops[]{entry + 0x88u, entry + 0x95u, entry + 0x78u};
        m.drop(drops[pick(3u)]);
    }

    random_abi(rng, c, stack);
    c.abi.gp[0] = idx;
    return c;
}

bool native(WorldState &s) {
    return owner::bridge(s, [](auto &v) { original::native_frame_misc_reference_1dcd0(v); });
}
void reference(WorldState &s) { original::run_1dcd0(s); }
} // namespace

int main(int argc, char **argv) try {
    const unsigned cases = argc > 1 ? unsigned(std::stoul(argv[1])) : 4000;
    const std::string mode = argc > 2 ? argv[2] : "";
    set_mode(mode, "HALO2_VERIFY_RENDER_TARGET_SURFACE_FIRST");
    std::mt19937 rng(0x1dcd0u + (census_mode ? 1u : 0u) + (mode == "verify" ? 2u : 0u));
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
