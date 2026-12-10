// Validate native TU1.5 AI prop zone-iterator initializer (20D180) against its
// source bodies in source_ai_frame and source_campaign_runtime. Covers invalid
// prop index, squad redirect chain (follow, invalid redirect, null squad, no
// squad), area_flags bit2/bit0 type-2 scan on group A/B, no-squad BSP zone
// fallback (valid/invalid BSP, positive/zero zone count), mode 0/1/2, and faults.
#include "campaign/ai/native_tu15_ai_prop_zone_iter_init.hpp"
#include "native_tu15_frame_misc_harness.hpp"

using namespace frame_misc_harness;
namespace owner = halo2::native_ai_prop_zone_iter_init_detail;

namespace original {
using namespace halo2::physics_world_runtime_detail;
static std::uint32_t selected(std::uint32_t p, SourcePhysicsContactImage) { return p; }
#include "body.inc"
#include "reference.inc"
} // namespace original

namespace {
constexpr std::uint32_t props_hdr = 0x10100000u;
constexpr std::uint32_t props_data = 0x10101000u;
constexpr std::uint32_t scenario = 0x10110000u;
constexpr std::uint32_t squads_data = 0x10111000u;
constexpr std::uint32_t sqdefs_data = 0x10112000u;
constexpr std::uint32_t bsps_data = 0x10113000u;
constexpr std::uint32_t areas_a = 0x10120000u;
constexpr std::uint32_t areas_b = 0x10121000u;
constexpr std::uint32_t iter_buf = 0x10130000u;

Case author(std::mt19937 &rng, unsigned index) {
    Case c;
    auto &m = c.memory;
    const auto shape = index % 16u;
    const auto stack = 0x20030000u + std::uint32_t(rng() % 16u) * 4u;

    for (auto at = stack - 0x40u; at < stack + 0x30u; at += 4u) m.put(at, std::uint32_t(rng()));
    for (auto at = props_hdr; at < props_hdr + 0x60u; at += 4u) m.put(at, std::uint32_t(rng()));
    for (auto at = props_data; at < props_data + 0x98u * 4u; at += 4u) m.put(at, std::uint32_t(rng()));
    for (auto at = scenario; at < scenario + 0x260u; at += 4u) m.put(at, std::uint32_t(rng()));
    for (auto at = squads_data; at < squads_data + 0x7cu * 4u; at += 4u) m.put(at, std::uint32_t(rng()));
    for (auto at = sqdefs_data; at < sqdefs_data + 0x74u * 4u; at += 4u) m.put(at, std::uint32_t(rng()));
    for (auto at = bsps_data; at < bsps_data + 0x38u * 4u; at += 4u) m.put(at, std::uint32_t(rng()));
    for (auto at = areas_a; at < areas_a + 0x20u; at += 4u) m.put(at, 0u);
    for (auto at = areas_b; at < areas_b + 0x20u; at += 4u) m.put(at, 0u);
    for (auto at = iter_buf; at < iter_buf + 0x20u; at += 4u) m.put(at, std::uint32_t(rng()));

    m.put(0x52be7cu, props_hdr);
    m.put(props_hdr + 0x44u, props_data);
    m.put(0x4ecc20u, scenario);
    m.put(scenario + 0x164u, sqdefs_data);
    m.put(scenario + 0x16cu, bsps_data);
    m.put(scenario + 0x244u, squads_data);

    for (std::uint32_t k = 0; k < 4u; ++k) {
        const std::uint32_t p = props_data + k * 0x98u;
        m.put(p + 0x2au, k, 2);
        m.put(p + 0x60u, 0u, 1);
        const std::uint32_t sq = squads_data + k * 0x7cu;
        m.put(sq + 0x24u, 0u, 1);
        m.put(sq + 0x4eu, 0xffffu, 2);
        m.put(sq + 0x54u, 2u);
        m.put(sq + 0x58u, areas_a);
        m.put(sq + 0x5cu, 2u);
        m.put(sq + 0x60u, areas_b);
        m.put(sqdefs_data + k * 0x74u + 0x38u, 1u, 2);
        m.put(bsps_data + k * 0x38u + 0x30u, 3u);
    }

    // Default areas: areas_a has [type=1, type=2], areas_b has [type=0, type=1] (no type 2)
    m.put(areas_a + 0x00u, 1u, 2);
    m.put(areas_a + 0x08u, 2u, 2);
    m.put(areas_b + 0x00u, 0u, 2);
    m.put(areas_b + 0x08u, 1u, 2);

    std::uint32_t prop_idx = 0u;
    std::uint32_t area_flags = 0x04u; // bit 2 set, bit 0 clear
    std::uint32_t mode = 0u;

    if (shape == 0u) {
        prop_idx = 0xffffu;
    } else if (shape == 1u) {
        // Redirect prop 0 -> squad 0 bit5 -> prop 1 -> squad 1 (no redirect), group A finds type 2, mode 2
        m.put(squads_data + 0u * 0x7cu + 0x24u, 0x20u, 1);
        m.put(squads_data + 0u * 0x7cu + 0x4eu, 1u, 2);
        mode = 2u;
    } else if (shape == 2u) {
        // Squad 0 bit5 set, redirect == -1 -> stops; group B (triggered=1) misses type 2 -> sets bit 0, mode 1
        m.put(squads_data + 0u * 0x7cu + 0x24u, 0x20u, 1);
        m.put(squads_data + 0u * 0x7cu + 0x4eu, 0xffffu, 2);
        m.put(props_data + 0u * 0x98u + 0x60u, 1u, 1);
        mode = 1u;
    } else if (shape == 3u) {
        // Squad area_flags bit2 clear -> skip scan
        area_flags = 0x02u;
    } else if (shape == 4u) {
        // Squad area_flags bit2 set + bit0 set -> skip scan
        area_flags = 0x05u;
    } else if (shape == 5u) {
        // Squad areas non-positive (0 or -1) -> sets bit 0
        m.put(squads_data + 0u * 0x7cu + 0x54u, ((index / 16u) % 2u == 0u) ? 0u : 0xffffffffu);
    } else if (shape == 6u) {
        // Prop no squad (squad_index == -1) + nonzero prop_idx + valid sqdef BSP + positive zone count
        prop_idx = 2u;
        m.put(props_data + 2u * 0x98u + 0x2au, 0xffffu, 2);
    } else if (shape == 7u) {
        // Prop no squad + sqdef BSP == -1
        m.put(props_data + 0u * 0x98u + 0x2au, 0xffffu, 2);
        m.put(sqdefs_data + 0u * 0x74u + 0x38u, 0xffffu, 2);
    } else if (shape == 8u) {
        // Prop no squad + valid sqdef BSP + zero zone count
        m.put(props_data + 0u * 0x98u + 0x2au, 0xffffu, 2);
        m.put(bsps_data + 1u * 0x38u + 0x30u, 0u);
    } else if (shape == 9u) {
        // Squad ptr == 0 (scenario squads == 0, prop squad_index == 0)
        m.put(scenario + 0x244u, 0u);
    } else if (shape == 10u) {
        // Memory faults
        if (rng() % 2u) m.put(props_data + 0u * 0x98u + 0x2au, 0xffffu, 2);
        const auto drop = rng() % 5u;
        if (drop == 0u) m.drop(0x52be7cu);
        else if (drop == 1u) m.drop(props_data);
        else if (drop == 2u) m.drop(0x4ecc20u);
        else if (drop == 3u) m.drop(squads_data);
        else m.drop(bsps_data);
    } else {
        prop_idx = rng() % 4u;
        area_flags = rng() & 0x0fu;
        mode = rng() % 3u;
        m.put(props_data + prop_idx * 0x98u + 0x60u, rng() % 2u, 1);
    }

    m.put(stack + 0u, 0x22223333u);
    m.put(stack + 4u, area_flags);
    m.put(stack + 8u, mode);
    random_abi(rng, c, stack);
    c.abi.gp[2] = (std::uint32_t(rng()) << 16u) | prop_idx;
    c.abi.gp[6] = iter_buf;
    return c;
}

bool native(WorldState &s) {
    return owner::bridge(s, [](auto &v) { original::native_frame_misc_reference_20d180(v); });
}
void reference(WorldState &s) { original::run_20d180(s); }
} // namespace

int main(int argc, char **argv) try {
    const unsigned cases = argc > 1 ? unsigned(std::stoul(argv[1])) : 4000;
    const std::string mode = argc > 2 ? argv[2] : "";
    set_mode(mode, "HALO2_VERIFY_AI_PROP_ZONE_ITER_INIT");
    std::mt19937 rng(0x20d180u + (census_mode ? 1u : 0u) + (mode == "verify" ? 2u : 0u));
    Totals t;
    for (unsigned n = 0; n < cases; ++n) {
        const auto c = author(rng, n);
        if (!compare(n, c, native, reference, t)) return 1;
    }
    if (!census_mode) check_refusals(author(rng, 1u), native);
    report(cases, t, owner::coverage().load(), unsigned(owner::branch_count), mode);
    return 0;
} catch (const std::exception &e) {
    std::fprintf(stderr, "%s\n", e.what());
    return 1;
}
