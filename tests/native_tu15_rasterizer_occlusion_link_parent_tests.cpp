// Validate native TU1.5 rasterizer occlusion query parent linker (20B20).
#include "native_tu15_frame_misc_harness.hpp"
#include "rendering/effects/native_tu15_rasterizer_occlusion_link_parent.hpp"

using namespace frame_misc_harness;
namespace owner = halo2::native_rasterizer_occlusion_link_parent_detail;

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
    const unsigned shape = n % 9u;
    const auto stack = 0x20010400u + pick(32u) * 4u;
    for (std::uint32_t at = stack - 0x20u; at < stack + 0x20u; at += 4u)
        m.put(at, std::uint32_t(rng()));
    m.put(stack, 0x20b8fu);

    const std::uint32_t count = 8u;
    m.put(0x52dfd8u, (shape == 0u) ? std::uint8_t(0u) : std::uint8_t(1u), 1);
    m.put(0x532094u, (shape == 1u) ? 0xffffffffu : 2u);
    m.put(0x531fbcu, count);
    for (std::uint32_t i = 0; i < count; ++i)
        m.put(0x52dfdcu + (i << 5u) + 4u, std::uint32_t(rng()));

    std::uint32_t child = pick(count);
    std::uint32_t parent = pick(count);
    if (shape == 2u) child = (n & 1u) ? 0xfffffffeu : count + 2u;
    else if (shape == 3u) parent = (n & 1u) ? 0xfffffffeu : count + 2u;
    else if (shape == 5u) parent = 0xffffffffu;

    if (shape >= 6u) {
        const std::uint32_t drops[]{0x52dfd8u, 0x531fbcu, 0x52dfdcu};
        m.drop(drops[shape - 6u]);
    }

    random_abi(rng, c, stack);
    c.abi.gp[1] = child;
    c.abi.gp[0] = parent;
    return c;
}

bool native(WorldState &s) {
    return owner::bridge(s, [](auto &v) { original::native_frame_misc_reference_20b20(v); });
}
void reference(WorldState &s) { original::run_20b20(s); }
} // namespace

int main(int argc, char **argv) try {
    const unsigned cases = argc > 1 ? unsigned(std::stoul(argv[1])) : 4000;
    const std::string mode = argc > 2 ? argv[2] : "";
    set_mode(mode, "HALO2_VERIFY_RASTERIZER_OCCLUSION_LINK_PARENT");
    std::mt19937 rng(0x20b20u + (census_mode ? 1u : 0u) + (mode == "verify" ? 2u : 0u));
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
