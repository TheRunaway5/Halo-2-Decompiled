// Validate native TU1.5 player control facing angles setter (18A2A0).
#include "native_tu15_frame_misc_harness.hpp"
#include "gameplay/vehicles/native_tu15_player_control_set_facing_angles.hpp"

using namespace frame_misc_harness;
namespace owner = halo2::native_player_control_set_facing_angles_detail;

namespace {
std::uint32_t native_single_spill(long double x, std::uint16_t &status) {
    return halo2::native_sound_x87_detail::single_spill(x, status);
}
long double native_fpatan(long double y, long double x) {
    return owner::x87_fpatan(y, x);
}
} // namespace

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
    const auto stack = 0x20010400u + pick(32u) * 4u;
    for (std::uint32_t at = stack - 0x20u; at < stack + 0x10u; at += 4u)
        m.put(at, std::uint32_t(rng()));
    m.put(stack, 0x18a300u);

    constexpr std::uint32_t dir = 0x10020000u;
    constexpr std::uint32_t ctrl = 0x10040000u;
    const std::uint32_t idx = pick(4u);
    const std::uint32_t entry = ctrl + 0x14u + idx * 0x94u;
    m.put(0x4f9b54u, ctrl);
    m.put(0x44923cu, std::bit_cast<std::uint32_t>(6.2831855f));
    m.put(entry + 0x10u, std::uint32_t(rng()));
    m.put(entry + 0x14u, std::uint32_t(rng()));

    auto rf = [&]() { return float(int(rng() % 2001) - 1000) * 0.01f; };
    float x = rf();
    float y = rf();
    float z = rf();
    if (n % 4u == 0u) { y = std::abs(y) + 0.1f; } // yaw >= 0
    else if (n % 4u == 1u) { y = -std::abs(y) - 0.1f; } // yaw < 0 -> wrapped!
    else if (n % 4u == 2u) { x = 0.0f; y = 0.0f; z = (n & 1u) ? 1.0f : -1.0f; }

    m.put(dir + 0x0u, std::bit_cast<std::uint32_t>(x));
    m.put(dir + 0x4u, std::bit_cast<std::uint32_t>(y));
    m.put(dir + 0x8u, std::bit_cast<std::uint32_t>(z));

    random_abi(rng, c, stack);
    c.abi.gp[0] = dir;
    c.abi.gp[1] = idx;
    return c;
}

bool native(WorldState &s) {
    return owner::bridge(s, [](auto &v) { original::native_frame_misc_reference_18a2a0(v); });
}
void reference(WorldState &s) { original::run_18a2a0(s); }
} // namespace

int main(int argc, char **argv) try {
    const unsigned cases = argc > 1 ? unsigned(std::stoul(argv[1])) : 4000;
    const std::string mode = argc > 2 ? argv[2] : "";
    set_mode(mode, "HALO2_VERIFY_PLAYER_CONTROL_SET_FACING_ANGLES");
    std::mt19937 rng(0x18a2a0u + (census_mode ? 1u : 0u) + (mode == "verify" ? 2u : 0u));
    Totals t;
    for (unsigned n = 0; n < cases; ++n) {
        if (!compare(n, author(rng, n), native, reference, t)) return 1;
    }
    static constexpr std::uint32_t fault_addrs[]{0x4f9b54u, 0x10020004u};
    for (unsigned f = 0; f < sizeof(fault_addrs) / sizeof(fault_addrs[0]); ++f) {
        auto fc = author(rng, cases + f);
        fc.memory.drop(fault_addrs[f]);
        if (!compare(cases + f, fc, native, reference, t)) return 1;
    }
    if (!census_mode) check_refusals(author(rng, 2u), native);
    report(cases, t, owner::coverage().load(), unsigned(owner::branch_count), mode);
    return 0;
} catch (const std::exception &e) {
    std::fprintf(stderr, "%s\n", e.what());
    return 1;
}
