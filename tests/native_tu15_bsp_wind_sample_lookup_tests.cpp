// Validate native TU1.5 BSP wind sample vector lookup (83050).
#include "native_tu15_frame_misc_harness.hpp"
#include "gameplay/vehicles/native_tu15_bsp_wind_sample_lookup.hpp"

using namespace frame_misc_harness;
namespace owner = halo2::native_bsp_wind_sample_lookup_detail;

namespace original {
using namespace halo2::physics_world_runtime_detail;
using frame_misc_harness::sign_extend;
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

    constexpr std::uint32_t bsp_globals = 0x10010000u;
    constexpr std::uint32_t def_vec = 0x10012000u;
    constexpr std::uint32_t tag_table = 0x10014000u;
    constexpr std::uint32_t tag_data = 0x10016000u;
    constexpr std::uint32_t holder = 0x10018000u;
    constexpr std::uint32_t elems = 0x1001a000u;
    constexpr std::uint32_t out_vec = 0x1001c000u;

    const std::uint16_t tag_idx = std::uint16_t(1u + pick(15u));
    const std::uint32_t tag_datum = (shape == 0u) ? 0xffffffffu : ((std::uint32_t(rng()) << 16u) | tag_idx);

    std::int16_t req_idx = std::int16_t(pick(6u));
    if (shape == 1u) req_idx = std::int16_t(-1 - int(pick(10u)));
    else if (shape == 2u) req_idx = std::int16_t(6 + int(pick(10u)));

    m.put(stack, 0x830bcu);
    m.put(stack + 4u, std::uint16_t(req_idx), 2);

    m.put(0x4ecc1cu, bsp_globals);
    m.put(bsp_globals + 0x16cu, tag_datum);
    m.put(0x474c94u, def_vec);
    for (std::uint32_t off = 0u; off < 12u; off += 4u) m.put(def_vec + off, std::uint32_t(rng()));
    m.put(0x4f0414u, tag_table);
    m.put(tag_table + std::uint32_t(tag_idx) * 16u + 8u, tag_data);
    m.put(tag_data + 4u, holder);
    m.put(holder + 0x10u, 6u);
    m.put(holder + 0x14u, elems);
    for (std::uint32_t i = 0; i < 6u * 3u; ++i) m.put(elems + i * 4u, std::uint32_t(rng()));
    for (std::uint32_t off = 0u; off < 12u; off += 4u) m.put(out_vec + off, 0u);

    if (shape == 5u) {
        const std::uint32_t drops[]{0x4ecc1cu, def_vec, holder, elems, out_vec};
        m.drop(drops[pick(5u)]);
    }

    random_abi(rng, c, stack);
    c.abi.gp[0] = out_vec;
    return c;
}

bool native(WorldState &s) {
    return owner::bridge(s, [](auto &v) { original::native_frame_misc_reference_83050(v); });
}
void reference(WorldState &s) { original::run_83050(s); }
} // namespace

int main(int argc, char **argv) try {
    const unsigned cases = argc > 1 ? unsigned(std::stoul(argv[1])) : 4000;
    const std::string mode = argc > 2 ? argv[2] : "";
    set_mode(mode, "HALO2_VERIFY_BSP_WIND_SAMPLE_LOOKUP");
    std::mt19937 rng(0x83050u + (census_mode ? 1u : 0u) + (mode == "verify" ? 2u : 0u));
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
