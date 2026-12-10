// Validate native TU1.5 render-target indexed surface descriptor getter (1DD00)
// against its source body in source_particle_target_tu15_generated.cpp.
#include "native_tu15_frame_misc_harness.hpp"
#include "rendering/effects/native_tu15_render_target_surface_at.hpp"

using namespace frame_misc_harness;
namespace owner = halo2::native_render_target_surface_at_detail;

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
    m.put(stack, 0x14c84u);

    const std::uint32_t idx = pick(24u);
    const std::uint32_t entry = 0x4c1378u + idx * 0x98u;
    std::uint32_t handle = 1u + pick(0x1000u);
    std::uint8_t disabled = 0u;
    std::uint32_t count = 1u + pick(6u);
    std::uint32_t surf_idx = pick(count);

    switch (shape) {
    case 0: handle = 0u; break;
    case 1: disabled = 1u + static_cast<std::uint8_t>(pick(255u)); break;
    case 2: surf_idx = 0xffffffffu - pick(10u); break; // negative_index
    case 3: surf_idx = count + pick(4u); break; // index_out_of_range (>= count)
    case 4: count = 0xffffffffu - pick(4u); surf_idx = 0u; break; // signed compare: 0 >= negative count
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
    c.abi.gp[2] = surf_idx;
    return c;
}

bool native(WorldState &s) {
    return owner::bridge(s, [](auto &v) { original::native_frame_misc_reference_1dd00(v); });
}
void reference(WorldState &s) { original::run_1dd00(s); }
} // namespace

int main(int argc, char **argv) try {
    const unsigned cases = argc > 1 ? unsigned(std::stoul(argv[1])) : 4000;
    const std::string mode = argc > 2 ? argv[2] : "";
    set_mode(mode, "HALO2_VERIFY_RENDER_TARGET_SURFACE_AT");
    std::mt19937 rng(0x1dd00u + (census_mode ? 1u : 0u) + (mode == "verify" ? 2u : 0u));
    Totals t;
    for (unsigned n = 0; n < cases; ++n) {
        if (!compare(n, author(rng, n), native, reference, t)) return 1;
    }
    if (!census_mode) check_refusals(author(rng, 5u), native);
    report(cases, t, owner::coverage().load(), unsigned(owner::branch_count), mode);
    return 0;
} catch (const std::exception &e) {
    std::fprintf(stderr, "%s\n", e.what());
    return 1;
}
