// Validate native TU1.5 observer next spectator player selector (246F30)
// against its source body in source_unit_view_reset_tu15_generated.cpp.
#include "native_tu15_frame_misc_harness.hpp"
#include "gameplay/units/native_tu15_observer_next_player.hpp"

using namespace frame_misc_harness;
namespace owner = halo2::native_observer_next_player_detail;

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
    const unsigned shape = n % 6u;
    const auto stack = 0x20010400u + pick(32u) * 4u;
    for (std::uint32_t at = stack - 0x40u; at < stack + 0x20u; at += 4u)
        m.put(at, std::uint32_t(rng()));
    m.put(stack + 0u, 0x247200u);

    const std::uint32_t arr = 0x10010000u;
    const std::uint32_t data = 0x10020000u;
    const std::uint32_t bmp = 0x10030000u;
    const std::uint32_t stride = 0x21cu;
    const std::uint32_t count = 8u;

    m.put(0x4f54f4u, arr);
    m.put(arr + 0x24u, stride);
    m.put(arr + 0x38u, count);
    m.put(arr + 0x44u, data);
    m.put(arr + 0x48u, bmp);

    for (std::uint32_t i = 0u; i < count; ++i) {
        m.put(data + i * stride + 0u, static_cast<std::uint16_t>(0x2000u + i), 2);
        m.put(data + i * stride + 0x2cu, 0x30000000u + i);
        m.put(data + i * stride + 0xc0u, static_cast<std::uint8_t>(i & 1u), 1);
    }

    std::uint32_t self_idx = 0u;
    std::uint32_t self_datum = (0x2000u << 16u) | self_idx;
    std::uint32_t cur_target = (0x2002u << 16u) | 2u;
    std::uint32_t team_only = pick(2u);
    std::uint32_t mask = 0xffu;

    switch (shape) {
    case 0: // selected_after_current (team_only=0)
        team_only = 0u;
        cur_target = (0x2002u << 16u) | 2u;
        mask = (1u << 0u) | (1u << 1u) | (1u << 5u);
        break;
    case 1: // selected_after_current (team_only=1, non-zero self_idx so stride matters)
        team_only = 1u;
        self_idx = 2u;
        self_datum = ((0x2000u + self_idx) << 16u) | self_idx;
        cur_target = (0x2001u << 16u) | 1u;
        mask = (1u << 2u) | (1u << 3u) | (1u << 4u);
        m.put(data + 2u * stride + 0xc0u, 0u, 1);
        m.put(data + 4u * stride + 0xc0u, 0u, 1);
        break;
    case 2: // selected_wrapped_first (only indices <= cur_target eligible)
        team_only = pick(2u);
        cur_target = (0x2006u << 16u) | 6u;
        mask = (1u << 0u) | (1u << 2u) | (1u << 4u);
        m.put(data + 2u * stride + 0xc0u, 0u, 1);
        m.put(data + 4u * stride + 0xc0u, 0u, 1);
        break;
    case 3: // fallback_none_found (dead units or wrong team)
        team_only = pick(2u);
        mask = (1u << 0u) | (1u << 1u) | (1u << 3u);
        if (!team_only) {
            m.put(data + 1u * stride + 0x2cu, 0xffffffffu);
            m.put(data + 3u * stride + 0x2cu, 0xffffffffu);
        }
        break;
    case 4: // empty bitmap / high_water=0
        mask = 0u;
        if (pick(2u)) m.put(arr + 0x38u, 0u);
        break;
    default: // fault injection
        {
            const std::uint32_t drops[]{0x4f54f4u, arr, bmp, data + 2u * stride + 0x2cu};
            m.drop(drops[pick(4u)]);
        }
        break;
    }

    m.put(bmp, mask);
    m.put(stack + 4u, self_datum);
    m.put(stack + 8u, cur_target);
    m.put(stack + 12u, team_only);

    random_abi(rng, c, stack);
    return c;
}

bool native(WorldState &s) {
    return owner::bridge(s, [](auto &v) { original::native_frame_misc_reference_246f30(v); });
}
void reference(WorldState &s) { original::run_246f30(s); }
} // namespace

int main(int argc, char **argv) try {
    const unsigned cases = argc > 1 ? unsigned(std::stoul(argv[1])) : 4000;
    const std::string mode = argc > 2 ? argv[2] : "";
    set_mode(mode, "HALO2_VERIFY_OBSERVER_NEXT_PLAYER");
    std::mt19937 rng(0x246f30u + (census_mode ? 1u : 0u) + (mode == "verify" ? 2u : 0u));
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
