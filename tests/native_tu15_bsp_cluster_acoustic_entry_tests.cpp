// Validate native TU1.5 BSP cluster acoustic matrix entry lookup (2531E0)
// against its source body in source_sound_listener_selection_tu15_generated.cpp.
#include "native_tu15_frame_misc_harness.hpp"
#include "audio/native_tu15_bsp_cluster_acoustic_entry.hpp"

using namespace frame_misc_harness;
namespace owner = halo2::native_bsp_cluster_acoustic_entry_detail;

namespace original {
using namespace halo2::physics_world_runtime_detail;
static std::uint32_t sign_extend(std::uint32_t x, unsigned n) {
    if (n == 1) return std::uint32_t(std::int32_t(std::bit_cast<std::int8_t>(std::uint8_t(x))));
    if (n == 2) return std::uint32_t(std::int32_t(std::bit_cast<std::int16_t>(std::uint16_t(x))));
    throw std::runtime_error("Unverified sign-extension width");
}
#include "body.inc"
#include "reference.inc"
} // namespace original

namespace {
Case author(std::mt19937 &rng, unsigned n) {
    Case c;
    auto &m = c.memory;
    const auto pick = [&](std::uint32_t k) { return std::uint32_t(rng() % k); };
    const unsigned shape = n % 5u;
    const auto stack = 0x20010400u + pick(32u) * 4u;
    for (std::uint32_t at = stack - 0x20u; at < stack + 0x20u; at += 4u)
        m.put(at, std::uint32_t(rng()));
    m.put(stack + 0u, 0x253300u);

    const std::uint32_t bsp = 0x10010000u + pick(16u) * 4u;
    const std::uint32_t tbl = 0x10020100u;
    const std::uint32_t count = 8u + pick(16u);
    m.put(bsp + 0x9cu, count);
    m.put(bsp + 0xe8u, tbl);
    for (std::uint32_t i = 0u; i < 512u; ++i)
        m.put(tbl + i, static_cast<std::uint8_t>(rng()), 1);

    random_abi(rng, c, stack);
    c.abi.gp[7] = bsp;

    std::uint16_t a = static_cast<std::uint16_t>(pick(count));
    std::uint16_t b = static_cast<std::uint16_t>(pick(count));
    switch (shape) {
    case 0: // same_cluster_zero
        b = a;
        break;
    case 1: // ordered_pair (a < b)
        if (a == b) b = static_cast<std::uint16_t>((a + 1u) % count);
        if (a > b) std::swap(a, b);
        break;
    case 2: // swapped_pair (a > b)
        if (a == b) a = static_cast<std::uint16_t>((b + 1u) % count);
        if (a < b) std::swap(a, b);
        break;
    case 3: // random distinct
        if (a == b) b = static_cast<std::uint16_t>((a + 1u) % count);
        break;
    default: // fault injection
        if (a == b) b = static_cast<std::uint16_t>((a + 1u) % count);
        if (pick(2u)) m.drop(bsp);
        else m.drop(tbl);
        break;
    }
    c.abi.gp[0] = (c.abi.gp[0] & 0xffff0000u) | a;
    c.abi.gp[1] = (c.abi.gp[1] & 0xffff0000u) | b;
    return c;
}

bool native(WorldState &s) {
    return owner::bridge(s, [](auto &v) { original::native_frame_misc_reference_2531e0(v); });
}
void reference(WorldState &s) { original::run_2531e0(s); }
} // namespace

int main(int argc, char **argv) try {
    const unsigned cases = argc > 1 ? unsigned(std::stoul(argv[1])) : 4000;
    const std::string mode = argc > 2 ? argv[2] : "";
    set_mode(mode, "HALO2_VERIFY_BSP_CLUSTER_ACOUSTIC_ENTRY");
    std::mt19937 rng(0x2531e0u + (census_mode ? 1u : 0u) + (mode == "verify" ? 2u : 0u));
    Totals t;
    for (unsigned n = 0; n < cases; ++n) {
        if (!compare(n, author(rng, n), native, reference, t)) return 1;
    }
    if (!census_mode) check_refusals(author(rng, 1u), native);
    report(cases, t, owner::coverage().load(), unsigned(owner::branch_count), mode);
    return 0;
} catch (const std::exception &e) {
    std::fprintf(stderr, "%s\n", e.what());
    return 1;
}
