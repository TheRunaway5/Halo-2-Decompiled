// Validate native TU1.5 Xbox D3D surface format descriptor packer (1D6D0)
// against its source body in source_renderer_target_storage_tu15_generated.cpp.
#include "native_tu15_frame_misc_harness.hpp"
#include "rendering/renderer/native_tu15_d3d_surface_format_pack.hpp"

using namespace frame_misc_harness;
namespace owner = halo2::native_d3d_surface_format_pack_detail;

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
    const unsigned shape = n % 6u;
    const auto stack = 0x20010400u + pick(32u) * 4u;
    for (std::uint32_t at = stack - 0x20u; at < stack + 0x20u; at += 4u)
        m.put(at, std::uint32_t(rng()));
    m.put(stack + 0u, 0x1d750u);

    std::uint32_t w = 2u;
    std::uint32_t h = 2u;
    std::uint32_t linear = 0u;
    switch (shape) {
    case 0: // linear_format
        linear = 1u;
        w = 64u + pick(640u);
        h = 64u + pick(480u);
        break;
    case 1: // swizzled_small
        w = 1u + pick(2u);
        h = 1u + pick(2u);
        break;
    case 2: // swizzled_scaled_w_only
        w = 4u << pick(8u);
        h = 1u + pick(2u);
        break;
    case 3: // swizzled_scaled_h_only
        w = 1u + pick(2u);
        h = 4u << pick(8u);
        break;
    case 4: // swizzled_scaled_both
        w = 4u << pick(8u);
        h = 4u << pick(8u);
        break;
    default: // fault injection
        w = 64u;
        h = 64u;
        m.drop(stack + 4u + pick(2u) * 4u);
        break;
    }

    m.put(stack + 4u, w);
    m.put(stack + 8u, h);

    random_abi(rng, c, stack);
    c.abi.gp[0] = pick(16u);
    c.abi.gp[1] = (c.abi.gp[1] & 0xffffff00u) | (pick(2u));
    c.abi.gp[2] = (c.abi.gp[2] & 0xffffff00u) | linear;
    return c;
}

bool native(WorldState &s) {
    return owner::bridge(s, [](auto &v) { original::native_frame_misc_reference_1d6d0(v); });
}
void reference(WorldState &s) { original::run_1d6d0(s); }
} // namespace

int main(int argc, char **argv) try {
    const unsigned cases = argc > 1 ? unsigned(std::stoul(argv[1])) : 4000;
    const std::string mode = argc > 2 ? argv[2] : "";
    set_mode(mode, "HALO2_VERIFY_D3D_SURFACE_FORMAT_PACK");
    std::mt19937 rng(0x1d6d0u + (census_mode ? 1u : 0u) + (mode == "verify" ? 2u : 0u));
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
