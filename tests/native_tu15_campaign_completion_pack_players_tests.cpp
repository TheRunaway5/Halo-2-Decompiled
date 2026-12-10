// Validate native TU1.5 campaign completion player roster packer (154F80).
#include "native_tu15_frame_misc_harness.hpp"
#include "campaign/native_tu15_campaign_completion_pack_players.hpp"

using namespace frame_misc_harness;
namespace owner = halo2::native_campaign_completion_pack_players_detail;

namespace original {
using namespace halo2::physics_world_runtime_detail;
#include "body.inc"
#include "reference.inc"
} // namespace original

namespace {
Case author(std::mt19937 &rng, unsigned n) {
    Case c;
    auto &m = c.memory;
    const auto pick = [&](std::uint32_t k) { return std::uint32_t(rng() % k); };
    const unsigned shape = n % 7u;
    const auto stack = 0x20010800u + pick(32u) * 4u;
    constexpr std::uint32_t dest = 0x20020000u;
    constexpr std::uint32_t globals = 0x20024000u;
    constexpr std::uint32_t tbl = 0x20025000u;
    constexpr std::uint32_t bmp = 0x20026000u;
    constexpr std::uint32_t data = 0x20027000u;
    constexpr std::uint32_t stride = 0xe0u;
    for (std::uint32_t at = stack - 0x40u; at < stack + 0x20u; at += 4u) m.put(at, std::uint32_t(rng()));
    m.put(stack, 0x155100u);
    for (std::uint32_t at = dest - 0x1000u; at < dest + 0x2000u; at += 4u) m.put(at, std::uint32_t(rng()));
    for (std::uint32_t at = globals - 0x100u; at < globals + 0x200u; at += 4u) m.put(at, std::uint32_t(rng()));
    m.put(0x4f54f0u, globals);
    m.put(0x4f54f4u, tbl);
    m.put(tbl + 0x24u, stride);
    m.put(tbl + 0x38u, shape == 0u ? 0u : (shape == 2u ? 20u : (1u + pick(6u))));
    m.put(tbl + 0x44u, data);
    m.put(tbl + 0x48u, bmp);
    m.put(bmp, shape == 0u ? 0u : (shape == 2u ? 0xfffffu : (std::uint32_t(rng()) | 1u)));
    for (std::uint32_t at = data - 0x200u; at < data + 22u * stride; at += 4u) m.put(at, std::uint32_t(rng()));
    if (shape == 5u) m.drop(globals + 0x90u);
    if (shape == 6u) m.denied_write = dest + 0x2d4u;
    random_abi(rng, c, stack);
    c.abi.gp[0] = dest;
    if (shape == 3u) c.abi.eflags |= 0x400u;
    else c.abi.eflags &= ~0x400u;
    return c;
}

bool native(WorldState &s) {
    return owner::bridge(s, [](auto &v) { original::native_frame_misc_reference_154f80(v); });
}
void reference(WorldState &s) { original::run_154f80(s); }
} // namespace

int main(int argc, char **argv) try {
    const unsigned cases = argc > 1 ? unsigned(std::stoul(argv[1])) : 4000;
    const std::string mode = argc > 2 ? argv[2] : "";
    set_mode(mode, "HALO2_VERIFY_CAMPAIGN_COMPLETION_PACK_PLAYERS");
    std::mt19937 rng(0x154f80u + (census_mode ? 1u : 0u) + (mode == "verify" ? 2u : 0u));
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
