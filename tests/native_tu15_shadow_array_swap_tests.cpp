// Validate native TU1.5 shadow sort array swap (166C30) against its source
// body in source_shadow_array_swap_tu15_generated.cpp. Covers positive and
// negative signed 16-bit indices, aliased indices, and memory faults.
#include "native_tu15_frame_misc_harness.hpp"
#include "rendering/shadows/native_tu15_shadow_array_swap.hpp"

using namespace frame_misc_harness;
namespace owner = halo2::native_shadow_array_swap_detail;

namespace original {
using namespace halo2::physics_world_runtime_detail;
static std::uint32_t selected(std::uint32_t p, SourcePhysicsContactImage) { return p; }
#include "body.inc"
#include "reference.inc"
} // namespace original

namespace {
constexpr std::uint32_t desc_base = 0x10000000u;
constexpr std::uint32_t primary_idx_base = 0x10010000u;
constexpr std::uint32_t primary_key_base = 0x10020000u;
constexpr std::uint32_t secondary_key_base = 0x10030000u;
constexpr std::uint32_t secondary_idx_base = 0x10040000u;

Case author(std::mt19937 &rng, unsigned n) {
    Case c;
    auto &m = c.memory;
    const auto pick = [&](std::uint32_t k) { return std::uint32_t(rng() % k); };
    const unsigned shape = n % 12u;
    const auto stack = 0x20010000u + pick(64u) * 4u;

    for (std::uint32_t at = desc_base; at < desc_base + 0x40u; at += 4u) m.put(at, std::uint32_t(rng()));
    for (std::uint32_t at = primary_idx_base - 0x40u; at < primary_idx_base + 0x80u; at += 4u) m.put(at, std::uint32_t(rng()));
    for (std::uint32_t at = primary_key_base - 0x40u; at < primary_key_base + 0x80u; at += 4u) m.put(at, std::uint32_t(rng()));
    for (std::uint32_t at = secondary_key_base - 0x40u; at < secondary_key_base + 0x80u; at += 4u) m.put(at, std::uint32_t(rng()));
    for (std::uint32_t at = secondary_idx_base - 0x40u; at < secondary_idx_base + 0x80u; at += 4u) m.put(at, std::uint32_t(rng()));
    for (std::uint32_t at = stack - 0x40u; at < stack + 0x40u; at += 4u) m.put(at, std::uint32_t(rng()));

    const std::uint32_t desc = desc_base + 4u * pick(4u);
    m.put(desc + 0x8u, primary_idx_base);
    m.put(desc + 0xcu, primary_key_base);
    m.put(desc + 0x10u, secondary_key_base);
    m.put(desc + 0x14u, secondary_idx_base);

    std::int16_t idx0 = static_cast<std::int16_t>(pick(8u));
    std::int16_t idx1 = static_cast<std::int16_t>(pick(8u));
    if (shape == 1u) {
        idx0 = -3;
        idx1 = 2;
    } else if (shape == 2u) {
        idx0 = 4;
        idx1 = -2;
    } else if (shape == 3u) {
        idx0 = 3;
        idx1 = 3;
    } else if (shape == 11u) {
        const std::uint32_t targets[]{desc, primary_key_base, primary_idx_base, secondary_key_base, secondary_idx_base};
        m.drop(targets[pick(5u)]);
    }

    m.put(stack, 0x166000u + pick(0x100u));
    random_abi(rng, c, stack);
    c.abi.gp[0] = (std::uint32_t(rng()) & 0xffff0000u) | static_cast<std::uint16_t>(idx0);
    c.abi.gp[1] = (std::uint32_t(rng()) & 0xffff0000u) | static_cast<std::uint16_t>(idx1);
    c.abi.gp[2] = desc;
    return c;
}

bool native(WorldState &s) {
    return owner::bridge(s, [](auto &v) { original::native_frame_misc_reference_166c30(v); });
}
void reference(WorldState &s) { original::run_166c30(s); }
} // namespace

int main(int argc, char **argv) try {
    const unsigned cases = argc > 1 ? unsigned(std::stoul(argv[1])) : 4000;
    const std::string mode = argc > 2 ? argv[2] : "";
    set_mode(mode, "HALO2_VERIFY_SHADOW_ARRAY_SWAP");
    std::mt19937 rng(0x166c30u + (census_mode ? 1u : 0u) + (mode == "verify" ? 2u : 0u));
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
