// Validate native TU1.5 campaign screen state buffer clear (1FCB0)
// against its source body in source_campaign_screen_tu15_generated.cpp.
#include "native_tu15_frame_misc_harness.hpp"
#include "campaign/native_tu15_campaign_screen_clear.hpp"

using namespace frame_misc_harness;
namespace owner = halo2::native_campaign_screen_clear_detail;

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
    const unsigned shape = n % 8u;
    const auto stack = 0x20010400u + pick(32u) * 4u;
    for (std::uint32_t at = stack - 0x20u; at < stack + 0x20u; at += 4u)
        m.put(at, std::uint32_t(rng()));
    m.put(stack + 0u, 0x1fd00u);

    const std::uint32_t buf_base = 0x10020800u + pick(16u) * 4u;
    for (std::uint32_t at = buf_base - 0x420u; at < buf_base + 0x420u; at += 4u)
        m.put(at, std::uint32_t(rng()));

    random_abi(rng, c, stack);
    const bool backward = (shape == 4u);
    if (backward) c.abi.eflags |= 0x400u;
    else c.abi.eflags &= ~0x400u;

    std::uint32_t ptr = buf_base;
    std::uint32_t h18 = 0x10050000u;
    std::uint8_t d18 = 0u;

    switch (shape) {
    case 0: // null_screen_state
        ptr = 0u;
        break;
    case 1: // cleared_target18_unallocated
        h18 = 0u;
        break;
    case 2: // cleared_target18_already_disabled
        d18 = static_cast<std::uint8_t>(1u + pick(254u));
        break;
    case 3: // cleared_and_disabled_target18
        d18 = 0u;
        break;
    case 4: // cleared_backward_direction
        h18 = (n & 8u) ? 0x10050000u : 0u;
        d18 = (n & 16u) ? 1u : 0u;
        break;
    case 5:
    case 6: // randomized
        ptr = (pick(4u) == 0u) ? 0u : buf_base;
        h18 = (pick(3u) == 0u) ? 0u : (1u + pick(0xffffu));
        d18 = static_cast<std::uint8_t>(pick(3u));
        break;
    default: // fault injection
        {
            const std::uint32_t drops[]{0x515ec0u, buf_base, 0x4c1eb0u};
            m.drop(drops[pick(3u)]);
        }
        break;
    }

    if (shape != 7u || m.pages.contains(0x515ec0u >> 12)) m.put(0x515ec0u, ptr);
    if (shape != 7u || m.pages.contains(0x4c1eb0u >> 12)) {
        m.put(0x4c1eb0u, h18);
        m.put(0x4c1ebdu, d18, 1);
    }
    return c;
}

bool native(WorldState &s) {
    return owner::bridge(s, [](auto &v) { original::native_frame_misc_reference_1fcb0(v); });
}
void reference(WorldState &s) { original::run_1fcb0(s); }
} // namespace

int main(int argc, char **argv) try {
    const unsigned cases = argc > 1 ? unsigned(std::stoul(argv[1])) : 4000;
    const std::string mode = argc > 2 ? argv[2] : "";
    set_mode(mode, "HALO2_VERIFY_CAMPAIGN_SCREEN_CLEAR");
    std::mt19937 rng(0x1fcb0u + (census_mode ? 1u : 0u) + (mode == "verify" ? 2u : 0u));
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
