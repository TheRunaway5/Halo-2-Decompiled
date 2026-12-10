// Validate native TU1.5 active primary render-target selector (25940) against
// its source bodies in source_particle_target_tu15_generated.cpp and
// source_texture_camera_producer_tu15_generated.cpp.
#include "native_tu15_frame_misc_harness.hpp"
#include "rendering/effects/native_tu15_render_target_active_id.hpp"

using namespace frame_misc_harness;
namespace owner = halo2::native_render_target_active_id_detail;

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
    m.put(stack, 0x14d6cu);

    std::uint32_t h20 = 1u + pick(0x100u);
    std::uint8_t d20 = 0u;
    std::uint32_t h18 = 1u + pick(0x100u);
    std::uint8_t d18 = 0u;

    switch (shape) {
    case 0: break; // selected_20
    case 1: h20 = 0u; break; // selected_18 via null h20
    case 2: d20 = 1u + static_cast<std::uint8_t>(pick(255u)); break; // selected_18 via disabled 20
    case 3: h20 = 0u; h18 = 0u; break; // none_active
    case 4: h20 = 0u; d18 = 1u + static_cast<std::uint8_t>(pick(255u)); break; // none_active
    case 5: d20 = 1u; d18 = 2u; break; // none_active both disabled
    case 6: d20 = 1u; h18 = 0u; break; // none_active
    default: break;
    }

    m.put(0x4c1fe0u, h20);
    m.put(0x4c1fedu, d20, 1);
    m.put(0x4c1eb0u, h18);
    m.put(0x4c1ebdu, d18, 1);

    if (shape == 7u) {
        const std::uint32_t drops[]{0x4c1fe0u, 0x4c1fedu, 0x4c1eb0u, 0x4c1ebdu};
        m.drop(drops[pick(4u)]);
    }

    random_abi(rng, c, stack);
    return c;
}

bool native(WorldState &s) {
    return owner::bridge(s, [](auto &v) { original::native_frame_misc_reference_25940(v); });
}
void reference(WorldState &s) { original::run_25940(s); }
} // namespace

int main(int argc, char **argv) try {
    const unsigned cases = argc > 1 ? unsigned(std::stoul(argv[1])) : 4000;
    const std::string mode = argc > 2 ? argv[2] : "";
    set_mode(mode, "HALO2_VERIFY_RENDER_TARGET_ACTIVE_ID");
    std::mt19937 rng(0x25940u + (census_mode ? 1u : 0u) + (mode == "verify" ? 2u : 0u));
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
