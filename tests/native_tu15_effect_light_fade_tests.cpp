// Validate native TU1.5 effect light distance fade calculation (C2A80) against
// its source body in source_effect_light_view_tu15_generated.cpp.
#include "native_tu15_frame_misc_harness.hpp"
#include "rendering/effects/native_tu15_effect_light_fade.hpp"

using namespace frame_misc_harness;
namespace owner = halo2::native_effect_light_fade_detail;

namespace original {
using namespace halo2::physics_world_runtime_detail;
static std::uint32_t selected(std::uint32_t p, SourcePhysicsContactImage) { return p; }

static std::uint32_t native_single_spill(long double value, std::uint16_t &status) {
    std::uint32_t result;
    std::uint16_t actual;
    asm volatile("fldt %2\n\tfstps %0\n\tfnstsw %1"
        : "=m"(result), "=m"(actual) : "m"(value) : "st");
    status = (status & ~0x200u) | (actual & 0x200u);
    return result;
}

#include "body.inc"
#include "reference.inc"
} // namespace original

namespace {
constexpr std::uint32_t pos_base = 0x10000000u;
constexpr std::uint32_t table_base = 0x10010000u;

Case author(std::mt19937 &rng, unsigned n) {
    Case c;
    auto &m = c.memory;
    const auto pick = [&](std::uint32_t k) { return std::uint32_t(rng() % k); };
    const unsigned shape = n % 14u;
    const auto stack = 0x20010200u + pick(32u) * 4u;

    for (std::uint32_t at = stack - 0x40u; at < stack + 0x40u; at += 4u)
        m.put(at, std::uint32_t(rng()));

    const std::uint32_t pos = pos_base + pick(16u) * 0x20u;
    const std::uint32_t idx = pick(8u);

    const float cam_x = float(int(pick(41u)) - 20) * 0.5f;
    const float cam_y = float(int(pick(41u)) - 20) * 0.5f;
    const float cam_z = float(int(pick(41u)) - 20) * 0.5f;
    float dx = 3.0f, dy = 4.0f, dz = 0.0f; // dist = 5.0f
    float radius = 1.0f;
    float table_off = 1.0f; // excess = 5.0 - 1.0 - 1.0 = 3.0f
    float range_scale = 6.0f;
    const float min_range = 0.5f;

    std::mt19937_64 fp_rng(rng());
    switch (shape) {
    case 0: // excess < 0, range > min -> clamped_below_gt_min
        radius = 8.0f; table_off = 1.0f; range_scale = 4.0f;
        break;
    case 1: // excess < 0, range <= min -> clamped_below_le_min
        radius = 8.0f; table_off = 1.0f; range_scale = 0.25f;
        break;
    case 2: // ratio > 1, range > min -> clamped_above_gt_min
        dx = 12.0f; dy = 0.0f; dz = 0.0f; radius = 1.0f; table_off = 1.0f; range_scale = 2.0f;
        break;
    case 3: // ratio > 1, range <= min -> clamped_above_le_min
        dx = 12.0f; dy = 0.0f; dz = 0.0f; radius = 1.0f; table_off = 1.0f; range_scale = 0.1f;
        break;
    case 4: // 0 <= ratio <= 1, range > min -> interpolated_gt_min
        dx = 3.0f; dy = 4.0f; dz = 0.0f; radius = 1.0f; table_off = 1.0f; range_scale = 6.0f;
        break;
    case 5: // 0 <= ratio <= 1, range <= min -> interpolated_le_min
        dx = 2.0f; dy = 0.0f; dz = 0.0f; radius = 1.0f; table_off = 0.75f; range_scale = 0.25f;
        break;
    case 6: // exact tie: range == min_range (falls into le_min!)
        dx = 2.0f; dy = 0.0f; dz = 0.0f; radius = 1.0f; table_off = 0.75f; range_scale = min_range;
        break;
    case 7: // exact tie: ratio == 0.0f (excess == 0.0f -> NOT below zero, interpolated!)
        dx = 3.0f; dy = 4.0f; dz = 0.0f; radius = 3.0f; table_off = 2.0f; range_scale = 4.0f;
        break;
    case 8: // exact tie: ratio == 1.0f (excess == range_scale -> NOT above one, interpolated!)
        dx = 3.0f; dy = 4.0f; dz = 0.0f; radius = 1.0f; table_off = 1.0f; range_scale = 3.0f;
        break;
    case 9: // special floats / NaNs / infs
        m.put(pos + 0u, special_float(fp_rng));
        m.put(pos + 4u, special_float(fp_rng));
        m.put(pos + 8u, special_float(fp_rng));
        break;
    case 10: // negative/zero/varied 3D components
        dx = float(int(pick(21u)) - 10) * 0.75f;
        dy = float(int(pick(21u)) - 10) * 0.75f;
        dz = float(int(pick(21u)) - 10) * 0.75f;
        radius = float(int(pick(11u)) - 3) * 0.5f;
        table_off = float(int(pick(11u)) - 3) * 0.5f;
        range_scale = float(int(pick(20u)) - 2) * 0.4f;
        break;
    case 11: // x87 stack depth overflow (depth 4..7)
        break;
    case 12: // memory read fault
        break;
    default: // write denial on stack spill
        break;
    }

    if (shape != 9u) {
        m.put(pos + 0u, u(cam_x + dx));
        m.put(pos + 4u, u(cam_y + dy));
        m.put(pos + 8u, u(cam_z + dz));
    }
    m.put(0x4c65c0u, u(cam_x));
    m.put(0x4c65c4u, u(cam_y));
    m.put(0x4c65c8u, u(cam_z));
    m.put(0x46a178u, u(min_range));
    m.put(0x46a0d0u, u(1.0f));
    m.put(table_base + idx * 4u, u(table_off));

    m.put(stack + 0u, 0xc3350u);
    m.put(stack + 4u, shape == 9u ? special_float(fp_rng) : u(radius));
    m.put(stack + 8u, table_base);

    random_abi(rng, c, stack);
    c.abi.gp[0] = pos;
    c.abi.gp[1] = idx;
    c.abi.xmm[2][0] = (shape == 9u) ? special_float(fp_rng) : u(range_scale);
    if (shape != 11u && c.abi.x87_depth > 3u) {
        c.abi.x87_depth = pick(4u);
    } else if (shape == 11u) {
        c.abi.x87_depth = 4u + pick(4u);
    }

    if (shape == 12u) {
        const std::uint32_t drops[]{pos + 0u, 0x46a178u, 0x4c65c0u, table_base + idx * 4u, 0x46a0d0u};
        m.drop(drops[pick(5u)]);
    } else if (shape == 13u) {
        m.denied_write = stack + 4u;
    }
    return c;
}

bool native(WorldState &s) {
    return owner::bridge(s,
        [](auto &v) { original::native_frame_misc_reference_c2a80(v); },
        original::native_single_spill);
}
void reference(WorldState &s) { original::run_c2a80(s); }
} // namespace

int main(int argc, char **argv) try {
    const unsigned cases = argc > 1 ? unsigned(std::stoul(argv[1])) : 4000;
    const std::string mode = argc > 2 ? argv[2] : "";
    set_mode(mode, "HALO2_VERIFY_EFFECT_LIGHT_FADE");
    std::mt19937 rng(0xc2a80u + (census_mode ? 1u : 0u) + (mode == "verify" ? 2u : 0u));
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
