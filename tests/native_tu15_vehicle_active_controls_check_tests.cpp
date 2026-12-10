// Validate native TU1.5 vehicle active-control deactivation check (F20C0)
// against its source body in source_physics_deactivation_tu15_generated.cpp.
#include "native_tu15_frame_misc_harness.hpp"
#include "physics/native_tu15_vehicle_active_controls_check.hpp"
#include <bit>

using namespace frame_misc_harness;
namespace owner = halo2::native_vehicle_active_controls_check_detail;

namespace original {
using namespace halo2::physics_world_runtime_detail;
static std::uint32_t selected(std::uint32_t p, SourcePhysicsContactImage) { return p; }
#include "body.inc"
#include "reference.inc"
} // namespace original

namespace {
constexpr std::uint32_t obj_arr_base = 0x10000000u;
constexpr std::uint32_t obj_data_base = 0x10010000u;
constexpr std::uint32_t obj_base = 0x10020000u;
constexpr std::uint32_t tags_base = 0x10040000u;
constexpr std::uint32_t def_base = 0x10050000u;

std::uint32_t fbits(float v) { return std::bit_cast<std::uint32_t>(v); }

Case author(std::mt19937 &rng, unsigned n) {
    Case c;
    auto &m = c.memory;
    const auto pick = [&](std::uint32_t k) { return std::uint32_t(rng() % k); };
    const unsigned shape = n % 10u;
    const auto stack = 0x20010200u + pick(32u) * 4u;
    for (std::uint32_t at = stack - 0x20u; at < stack + 0x20u; at += 4u)
        m.put(at, std::uint32_t(rng()));
    m.put(stack, 0x1d9c39u);

    const std::uint32_t obj_idx = pick(32u);
    const std::uint32_t datum = ((1u + pick(0x7ffeu)) << 16u) | obj_idx;
    const std::uint32_t obj = obj_base + pick(4u) * 0x500u;
    const std::uint32_t tag_idx = pick(32u);

    m.put(0x4ecbd0u, obj_arr_base);
    m.put(obj_arr_base + 0x44u, obj_data_base);
    m.put(obj_data_base + obj_idx * 12u + 8u, obj);
    m.put(0x4f0414u, tags_base);
    m.put(tags_base + tag_idx * 16u + 8u, def_base);
    m.put(obj + 0x00u, ((1u + pick(0x7ffeu)) << 16u) | tag_idx);

    const std::uint32_t z = (n & 16u) ? 0x80000000u : 0x00000000u; // test +0.0f and -0.0f
    m.put(obj + 0x25cu, z);
    m.put(obj + 0x260u, z);
    m.put(obj + 0x354u, z);
    m.put(obj + 0x358u, z);
    m.put(obj + 0x35cu, z);
    m.put(obj + 0x38bu, 0xffu, 1);

    std::uint32_t fl = 0x2fu; // all 5 check bits enabled
    switch (shape) {
    case 0: // active_bit0_float
        m.put(obj + 0x354u, (n & 32u) ? 0x7fc00001u : fbits(0.5f));
        break;
    case 1: // active_bit0_aux
        m.put(obj + 0x38bu, static_cast<std::uint8_t>(pick(0xffu)), 1);
        break;
    case 2: // active_bit1
        m.put(obj + 0x35cu, fbits(-0.25f));
        break;
    case 3: // active_bit2
        m.put(obj + 0x25cu, fbits(1.25f));
        break;
    case 4: // active_bit3
        m.put(obj + 0x260u, fbits(0.1f));
        break;
    case 5: // active_bit5
        m.put(obj + 0x358u, (n & 32u) ? 0x7fc01234u : fbits(-2.0f));
        break;
    case 6: // inactive (all flags enabled, all zeros + aux 0xff)
        break;
    case 7: // inactive (all flags disabled, non-zero controls ignored)
        fl = 0u;
        m.put(obj + 0x354u, fbits(1.0f));
        m.put(obj + 0x35cu, fbits(1.0f));
        m.put(obj + 0x25cu, fbits(1.0f));
        m.put(obj + 0x260u, fbits(1.0f));
        m.put(obj + 0x358u, fbits(1.0f));
        m.put(obj + 0x38bu, 0u, 1);
        break;
    case 8: // random subset of flags/controls
        fl = pick(64u);
        if (pick(2u)) m.put(obj + 0x354u, fbits(0.5f));
        if (pick(2u)) m.put(obj + 0x35cu, fbits(0.5f));
        if (pick(2u)) m.put(obj + 0x25cu, fbits(0.5f));
        if (pick(2u)) m.put(obj + 0x260u, fbits(0.5f));
        if (pick(2u)) m.put(obj + 0x358u, fbits(0.5f));
        break;
    default: // fault injection
        {
            const std::uint32_t drops[]{0x4ecbd0u, 0x4f0414u, def_base + 0x1ecu, obj + 0x354u};
            m.drop(drops[pick(4u)]);
        }
        break;
    }

    m.put(def_base + 0x1ecu, fl);
    random_abi(rng, c, stack);
    c.abi.gp[0] = datum;
    return c;
}

bool native(WorldState &s) {
    return owner::bridge(s, [](auto &v) { original::native_frame_misc_reference_f20c0(v); });
}
void reference(WorldState &s) { original::run_f20c0(s); }
} // namespace

int main(int argc, char **argv) try {
    const unsigned cases = argc > 1 ? unsigned(std::stoul(argv[1])) : 4000;
    const std::string mode = argc > 2 ? argv[2] : "";
    set_mode(mode, "HALO2_VERIFY_VEHICLE_ACTIVE_CONTROLS_CHECK");
    std::mt19937 rng(0xf20c0u + (census_mode ? 1u : 0u) + (mode == "verify" ? 2u : 0u));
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
