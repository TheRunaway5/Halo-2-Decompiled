// Validate native TU1.5 UI globals tag resolver (14AE25).
#include "native_tu15_frame_misc_harness.hpp"
#include "input/native_tu15_profile_binding_resolve_ui_globals_tag.hpp"

using namespace frame_misc_harness;
namespace owner = halo2::native_profile_binding_resolve_ui_globals_tag_detail;

namespace original {
using namespace halo2::physics_world_runtime_detail;
static constexpr std::uint32_t selected(std::uint32_t v, halo2::SourcePhysicsContactImage) { return v; }
#include "body.inc"
#include "reference.inc"
} // namespace original

namespace {
Case author(std::mt19937 &rng, unsigned n) {
    Case c;
    auto &m = c.memory;
    const auto pick = [&](std::uint32_t k) { return std::uint32_t(rng() % k); };
    const unsigned shape = n % 10u;
    const auto stack = 0x20010800u + pick(32u) * 4u;
    constexpr std::uint32_t mh = 0x20020000u;
    constexpr std::uint32_t meta = 0x20021000u;
    constexpr std::uint32_t block = 0x20022000u;
    constexpr std::uint32_t instances = 0x20024000u;

    for (std::uint32_t at = stack - 0x20u; at < stack + 0x20u; at += 4u) m.put(at, std::uint32_t(rng()));
    m.put(stack, 0x14ae95u);

    m.put(0x4ecc20u, (shape == 0u) ? 0u : mh);
    m.put(0x4ecc1cu, (shape == 1u) ? 0u : meta);
    m.put(meta + 0x110u, (shape == 2u) ? 0u : 1u);
    m.put(meta + 0x114u, (shape == 3u) ? 0u : block);

    std::uint16_t stype = 0u;
    if (shape == 4u) stype = 0u;
    else if (shape == 5u) stype = 1u;
    else if (shape == 6u) stype = 2u;
    else if (shape == 7u) stype = 3u;
    else stype = std::uint16_t(pick(3u));
    m.put(mh + 0x10u, stype);

    m.put(block + 0x8cu, (shape == 8u) ? 0xffffffffu : 0x80010002u);
    m.put(block + 0x94u, (shape == 8u) ? 0xffffffffu : 0x80020003u);
    m.put(block + 0x84u, (shape == 8u) ? 0xffffffffu : 0x80030004u);

    m.put(0x4f0414u, instances);
    for (std::uint32_t i = 0u; i < 8u; ++i) {
        m.put(instances + i * 0x10u + 8u, 0x30000000u + i * 0x100u);
    }
    if (shape == 9u) m.drop(0x4f0414u);

    random_abi(rng, c, stack);
    return c;
}

bool native(WorldState &s) {
    return owner::bridge(s, [](auto &v) { original::native_frame_misc_reference_14ae25(v); });
}
void reference(WorldState &s) { original::run_14ae25(s); }
} // namespace

int main(int argc, char **argv) try {
    const unsigned cases = argc > 1 ? unsigned(std::stoul(argv[1])) : 4000;
    const std::string mode = argc > 2 ? argv[2] : "";
    set_mode(mode, "HALO2_VERIFY_PROFILE_BINDING_RESOLVE_UI_GLOBALS_TAG");
    std::mt19937 rng(0x14ae25u + (census_mode ? 1u : 0u) + (mode == "verify" ? 2u : 0u));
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
