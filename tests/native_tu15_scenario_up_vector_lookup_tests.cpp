// Validate native TU1.5 scenario up-vector lookup (1AA2B0).
#include "native_tu15_frame_misc_harness.hpp"
#include "gameplay/vehicles/native_tu15_scenario_up_vector_lookup.hpp"

using namespace frame_misc_harness;
namespace owner = halo2::native_scenario_up_vector_lookup_detail;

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
    for (std::uint32_t at = stack - 0x40u; at < stack + 0x20u; at += 4u)
        m.put(at, std::uint32_t(rng()));
    m.put(stack, 0x1aa2feu);

    constexpr std::uint32_t bsp_globals = 0x10010000u;
    constexpr std::uint32_t def_vec = 0x10012000u;
    constexpr std::uint32_t arr = 0x10014000u;
    constexpr std::uint32_t out_vec = 0x10016000u;

    m.put(0x4ecc20u, (shape == 0u) ? 0u : (std::uint32_t(rng()) | 1u));
    m.put(0x474c70u, def_vec);
    for (std::uint32_t off = 0u; off < 12u; off += 4u) m.put(def_vec + off, std::uint32_t(rng()));
    m.put(0x4ecc1cu, bsp_globals);
    m.put(bsp_globals + 0x160u, 8u);
    m.put(bsp_globals + 0x164u, arr);
    for (std::uint32_t i = 0; i < 8u * 3u; ++i) m.put(arr + i * 4u, std::uint32_t(rng()));
    for (std::uint32_t off = 0u; off < 12u; off += 4u) m.put(out_vec + off, 0u);

    std::int32_t idx = std::int32_t(pick(8u));
    if (shape == 1u) idx = -1 - std::int32_t(pick(20u));
    else if (shape == 2u) idx = 8 + std::int32_t(pick(20u));

    if (shape == 5u) {
        const std::uint32_t drops[]{0x4ecc20u, def_vec, bsp_globals, arr, out_vec};
        m.drop(drops[pick(5u)]);
    }

    random_abi(rng, c, stack);
    c.abi.gp[0] = out_vec;
    c.abi.gp[1] = std::uint32_t(idx);
    return c;
}

bool native(WorldState &s) {
    return owner::bridge(s, [](auto &v) { original::native_frame_misc_reference_1aa2b0(v); });
}
void reference(WorldState &s) { original::run_1aa2b0(s); }
} // namespace

int main(int argc, char **argv) try {
    const unsigned cases = argc > 1 ? unsigned(std::stoul(argv[1])) : 4000;
    const std::string mode = argc > 2 ? argv[2] : "";
    set_mode(mode, "HALO2_VERIFY_SCENARIO_UP_VECTOR_LOOKUP");
    std::mt19937 rng(0x1aa2b0u + (census_mode ? 1u : 0u) + (mode == "verify" ? 2u : 0u));
    Totals t;
    for (unsigned n = 0; n < cases; ++n) {
        if (!compare(n, author(rng, n), native, reference, t)) return 1;
    }
    if (!census_mode) check_refusals(author(rng, 3u), native);
    report(cases, t, owner::coverage().load(), unsigned(owner::branch_count), mode);
    return 0;
} catch (const std::exception &e) {
    std::fprintf(stderr, "%s\n", e.what());
    return 1;
}
