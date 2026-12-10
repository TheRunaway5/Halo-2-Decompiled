// Validate native TU1.5 AI prop zone-iterator advance (20D2D0) against its
// source bodies in source_ai_frame and source_campaign_runtime. Covers already
// exhausted, prop override list (negative count, mode2, flag match/miss,
// exhaustion), squad area-ref list (group A/B, empty count, flag/bsp/zone
// bounds filtering, mode2/mode1 match/miss, exhaustion), BSP fallback scan
// (negative/OOB index, mode2/mode1 match/miss, exhaustion), and memory faults.
#include "campaign/ai/native_tu15_ai_prop_zone_iter_next.hpp"
#include "native_tu15_frame_misc_harness.hpp"

using namespace frame_misc_harness;
namespace owner = halo2::native_ai_prop_zone_iter_next_detail;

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
constexpr std::uint32_t bsps_data = 0x10111000u;
constexpr std::uint32_t zones_data = 0x10112000u;
constexpr std::uint32_t squad_rec = 0x10120000u;
constexpr std::uint32_t areas_a = 0x10121000u;
constexpr std::uint32_t areas_b = 0x10122000u;
constexpr std::uint32_t iter_buf = 0x10130000u;

Case author(std::mt19937 &rng, unsigned index) {
    Case c;
    auto &m = c.memory;
    const auto shape = index % 20u;
    const auto stack = 0x20030000u + std::uint32_t(rng() % 16u) * 4u;

    for (auto at = stack - 0x40u; at < stack + 0x20u; at += 4u) m.put(at, std::uint32_t(rng()));
    for (auto at = props_hdr; at < props_hdr + 0x60u; at += 4u) m.put(at, std::uint32_t(rng()));
    for (auto at = props_data; at < props_data + 0x98u * 4u; at += 4u) m.put(at, std::uint32_t(rng()));
    for (auto at = scenario; at < scenario + 0x180u; at += 4u) m.put(at, std::uint32_t(rng()));
    for (auto at = bsps_data; at < bsps_data + 0x38u * 3u; at += 4u) m.put(at, std::uint32_t(rng()));
    for (auto at = zones_data; at < zones_data + 0x88u * 4u; at += 4u) m.put(at, std::uint32_t(rng()));
    for (auto at = squad_rec; at < squad_rec + 0x80u; at += 4u) m.put(at, std::uint32_t(rng()));
    for (auto at = areas_a; at < areas_a + 0x40u; at += 4u) m.put(at, std::uint32_t(rng()));
    for (auto at = areas_b; at < areas_b + 0x40u; at += 4u) m.put(at, std::uint32_t(rng()));
    for (auto at = iter_buf; at < iter_buf + 0x20u; at += 4u) m.put(at, std::uint32_t(rng()));

    m.put(0x52be7cu, props_hdr);
    m.put(props_hdr + 0x44u, props_data);
    m.put(0x4ecc20u, scenario);
    m.put(scenario + 0x168u, 2u); // 2 BSPs
    m.put(scenario + 0x16cu, bsps_data);

    for (std::uint32_t b = 0; b < 2u; ++b) {
        m.put(bsps_data + b * 0x38u + 0x30u, 3u); // 3 zones
        m.put(bsps_data + b * 0x38u + 0x34u, zones_data);
    }
    // Zones: 0 (flags=0), 1 (flags=1), 2 (flags=0)
    m.put(zones_data + 0u * 0x88u + 0x20u, 0u);
    m.put(zones_data + 1u * 0x88u + 0x20u, 1u);
    m.put(zones_data + 2u * 0x88u + 0x20u, 0u);

    const std::uint32_t p = props_data + 1u * 0x98u;
    m.put(p + 0x30u, 2u, 1); // override_zone_count = 2
    m.put(p + 0x32u, 0u, 2); // entry 0: bsp 0, zone 0 (flags=0)
    m.put(p + 0x34u, 0u, 2);
    m.put(p + 0x36u, 1u, 2); // entry 1: bsp 1, zone 1 (flags=1)
    m.put(p + 0x38u, 1u, 2);
    m.put(p + 0x60u, 0u, 1); // not triggered (group A)
    m.put(p + 0x80u, 0xffffffffu); // no override by default

    m.put(squad_rec + 0x54u, 6u);
    m.put(squad_rec + 0x58u, areas_a);
    m.put(squad_rec + 0x5cu, 2u);
    m.put(squad_rec + 0x60u, areas_b);

    // areas_a: 6 entries testing every filter in sequence!
    // 0: type=5 (area_flag miss)
    m.put(areas_a + 0x00u, 5u, 1); m.put(areas_a + 0x04u, 0u, 2); m.put(areas_a + 0x06u, 0u, 2);
    // 1: type=1, bsp=-1 (bsp neg skip)
    m.put(areas_a + 0x08u, 1u, 1); m.put(areas_a + 0x0cu, 0xffffu, 2); m.put(areas_a + 0x0eu, 0u, 2);
    // 2: type=1, bsp=2 (bsp oob skip)
    m.put(areas_a + 0x10u, 1u, 1); m.put(areas_a + 0x14u, 2u, 2); m.put(areas_a + 0x16u, 0u, 2);
    // 3: type=1, bsp=0, zone=-1 (zone neg skip)
    m.put(areas_a + 0x18u, 1u, 1); m.put(areas_a + 0x1cu, 0u, 2); m.put(areas_a + 0x1eu, 0xffffu, 2);
    // 4: type=1, bsp=0, zone=5 (zone oob skip)
    m.put(areas_a + 0x20u, 1u, 1); m.put(areas_a + 0x24u, 0u, 2); m.put(areas_a + 0x26u, 5u, 2);
    // 5: type=1, bsp=0, zone=0 (valid; flags=0 -> miss if mode1=1, hit if mode1=0 or mode2=1!)
    m.put(areas_a + 0x28u, 1u, 1); m.put(areas_a + 0x2cu, 0u, 2); m.put(areas_a + 0x2eu, 0u, 2);

    // areas_b: 2 entries: zone 0 (flags=0), zone 1 (flags=1)
    m.put(areas_b + 0x00u, 1u, 1); m.put(areas_b + 0x04u, 0u, 2); m.put(areas_b + 0x06u, 0u, 2);
    m.put(areas_b + 0x08u, 1u, 1); m.put(areas_b + 0x0cu, 1u, 2); m.put(areas_b + 0x0eu, 1u, 2);

    // Default iterator state
    m.put(iter_buf + 0x00u, 1u, 2); // prop_index
    m.put(iter_buf + 0x02u, 0xffffu, 2);
    m.put(iter_buf + 0x04u, 0u, 2); // next_index
    m.put(iter_buf + 0x06u, 0u, 2); // bsp_index
    m.put(iter_buf + 0x08u, 0x0002u, 2); // area_flags (bit 1 set)
    m.put(iter_buf + 0x0au, 1u, 1); // mode_one_flag = 1
    m.put(iter_buf + 0x0cu, 0u, 1); // mode_two_flag = 0
    m.put(iter_buf + 0x10u, squad_rec);

    if (shape == 0u) {
        // Already exhausted (next_index == 0xffff)
        m.put(iter_buf + 0x04u, 0xffffu, 2);
    } else if (shape == 1u) {
        // Mode 1 (override): negative count -> exit
        m.put(p + 0x80u, 0x12340001u);
        m.put(p + 0x30u, 0xffu, 1);
    } else if (shape == 2u) {
        // Mode 1 (override): mode2=1 -> immediate hit on entry 0
        m.put(p + 0x80u, 0x12340001u);
        m.put(iter_buf + 0x0cu, 1u, 1);
    } else if (shape == 3u) {
        // Mode 1 (override): entry 0 misses (flags=0 != mode1=1), entry 1 hits (flags=1) and reaches end!
        m.put(p + 0x80u, 0x12340001u);
    } else if (shape == 4u) {
        // Mode 1 (override): both entries miss (set entry 1 zone=0 too) -> exhaust exit!
        m.put(p + 0x80u, 0x12340001u);
        m.put(p + 0x38u, 0u, 2);
    } else if (shape == 5u) {
        // Mode 2 (squad): group A count <= 0 (0 or -1) -> nonpositive exit
        m.put(squad_rec + 0x54u, ((index / 20u) % 2u == 0u) ? 0u : 0xffffffffu);
    } else if (shape == 6u) {
        // Mode 2 (squad): group A walks all 6 filter cases and exhausts (entry 5 zone 0 flags=0 != mode1=1)!
    } else if (shape == 7u) {
        // Mode 2 (squad): group A with mode2=1 hits entry 5!
        m.put(iter_buf + 0x0cu, 1u, 1);
    } else if (shape == 8u) {
        // Mode 2 (squad): group B (triggered=1): entry 0 misses, entry 1 hits!
        m.put(p + 0x60u, 1u, 1);
    } else if (shape == 9u) {
        // Mode 3 (fallback, squad_ptr == 0): next_index negative (0xfffe != 0xffff) -> fb_zone_neg_oob!
        m.put(iter_buf + 0x10u, 0u);
        m.put(iter_buf + 0x04u, 0xfffeu, 2);
    } else if (shape == 10u) {
        // Mode 3 (fallback): next_index >= zone_count (3) -> fb_zone_ge_cnt_oob!
        m.put(iter_buf + 0x10u, 0u);
        m.put(iter_buf + 0x04u, 3u, 2);
    } else if (shape == 11u) {
        // Mode 3 (fallback): mode2=1 -> immediate hit on zone 0!
        m.put(iter_buf + 0x10u, 0u);
        m.put(iter_buf + 0x0cu, 1u, 1);
    } else if (shape == 12u) {
        // Mode 3 (fallback): nonzero bsp_index=1; zone 0 misses (flags=0 != 1), zone 1 hits (flags=1)!
        m.put(iter_buf + 0x10u, 0u);
        m.put(iter_buf + 0x06u, 1u, 2);
    } else if (shape == 13u) {
        // Mode 3 (fallback): all 3 zones miss (set zone 1 flags=0) -> hits end and exhausts!
        m.put(iter_buf + 0x10u, 0u);
        m.put(zones_data + 1u * 0x88u + 0x20u, 0u);
    } else if (shape == 14u) {
        // Memory faults
        if (rng() % 3u == 0u) m.put(p + 0x80u, 0x12340001u);
        else if (rng() % 2u == 0u) m.put(iter_buf + 0x10u, 0u);
        const auto drop = rng() % 5u;
        if (drop == 0u) m.drop(0x52be7cu);
        else if (drop == 1u) m.drop(props_data);
        else if (drop == 2u) m.drop(0x4ecc20u);
        else if (drop == 3u) m.drop(bsps_data);
        else m.drop(zones_data);
    } else {
        // Randomized
        const auto mode = rng() % 3u;
        if (mode == 0u) m.put(p + 0x80u, 0x12340001u);
        else if (mode == 1u) m.put(iter_buf + 0x10u, 0u);
        m.put(iter_buf + 0x0au, rng() % 2u, 1);
        m.put(iter_buf + 0x0cu, rng() % 2u, 1);
        m.put(p + 0x60u, rng() % 2u, 1);
    }

    m.put(stack + 0u, 0x22223333u);
    random_abi(rng, c, stack);
    c.abi.gp[2] = iter_buf;
    return c;
}

bool native(WorldState &s) {
    return owner::bridge(s, [](auto &v) { original::native_frame_misc_reference_20d2d0(v); });
}
void reference(WorldState &s) { original::run_20d2d0(s); }
} // namespace

int main(int argc, char **argv) try {
    const unsigned cases = argc > 1 ? unsigned(std::stoul(argv[1])) : 4000;
    const std::string mode = argc > 2 ? argv[2] : "";
    set_mode(mode, "HALO2_VERIFY_AI_PROP_ZONE_ITER_NEXT");
    std::mt19937 rng(0x20d2d0u + (census_mode ? 1u : 0u) + (mode == "verify" ? 2u : 0u));
    Totals t;
    for (unsigned n = 0; n < cases; ++n) {
        const auto c = author(rng, n);
        if (!compare(n, c, native, reference, t)) return 1;
    }
    if (!census_mode) check_refusals(author(rng, 8u), native);
    report(cases, t, owner::coverage().load(), unsigned(owner::branch_count), mode);
    return 0;
} catch (const std::exception &e) {
    std::fprintf(stderr, "%s\n", e.what());
    return 1;
}
