// Validate native TU1.5 AI actors all-flag227 check (20B500).
#include "native_tu15_frame_misc_harness.hpp"
#include "campaign/ai/native_tu15_ai_actors_all_flag227.hpp"

using namespace frame_misc_harness;
namespace owner = halo2::native_ai_actors_all_flag227_detail;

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
    for (std::uint32_t at = stack - 0x40u; at < stack + 0x20u; at += 4u)
        m.put(at, std::uint32_t(rng()));
    m.put(stack, 0x20b56fu);

    constexpr std::uint32_t ai_g = 0x10010000u;
    constexpr std::uint32_t squads_tbl = 0x10012000u;
    constexpr std::uint32_t squads_data = 0x10014000u;
    constexpr std::uint32_t actors_tbl = 0x10016000u;
    constexpr std::uint32_t actors_data = 0x10020000u;
    constexpr std::uint32_t actor_stride = 0x888u;

    const std::uint16_t squad_slot = std::uint16_t(pick(8u));
    const std::uint32_t squad_handle = (std::uint32_t(rng()) << 16u) | squad_slot;

    m.put(0x5020a8u, ai_g);
    m.put(ai_g + 0x1u, (shape == 0u) ? std::uint8_t(0u) : std::uint8_t(1u), 1);
    m.put(0x52be7cu, squads_tbl);
    m.put(squads_tbl + 0x44u, squads_data);
    m.put(0x5020c8u, actors_tbl);
    m.put(actors_tbl + 0x44u, actors_data);

    const std::uint32_t first_datum = (shape == 4u) ? 0xffffffffu : 0x10000000u;
    m.put(ai_g + 0x14u, first_datum);
    m.put(squads_data + std::uint32_t(squad_slot) * 0x98u + 0x68u, first_datum);

    // 3-actor chain: 0 -> 1 -> 2 -> -1.
    for (std::uint32_t i = 0; i < 3u; ++i) {
        const std::uint32_t a = actors_data + i * actor_stride;
        m.put(a + 0x20u, (i == 2u) ? 0xffffffffu : (0x10000000u | (i + 1u)));
        const std::uint8_t f = (shape == 3u && i == 1u) ? 0u : std::uint8_t((rng() & 0xfeu) | 1u);
        m.put(a + 0x227u, f, 1);
    }

    if (shape >= 5u) {
        const std::uint32_t drops[]{0x5020a8u, 0x52be7cu, actors_data};
        m.drop(drops[shape - 5u]);
    }

    random_abi(rng, c, stack);
    c.abi.gp[1] = (shape == 1u || (shape == 4u && (n & 1u))) ? 0xffffffffu : squad_handle;
    return c;
}

bool native(WorldState &s) {
    return owner::bridge(s, [](auto &v) { original::native_frame_misc_reference_20b500(v); });
}
void reference(WorldState &s) { original::run_20b500(s); }
} // namespace

int main(int argc, char **argv) try {
    const unsigned cases = argc > 1 ? unsigned(std::stoul(argv[1])) : 4000;
    const std::string mode = argc > 2 ? argv[2] : "";
    set_mode(mode, "HALO2_VERIFY_AI_ACTORS_ALL_FLAG227");
    std::mt19937 rng(0x20b500u + (census_mode ? 1u : 0u) + (mode == "verify" ? 2u : 0u));
    Totals t;
    for (unsigned n = 0; n < cases; ++n) {
        if (!compare(n, author(rng, n), native, reference, t)) return 1;
    }
    if (!census_mode) check_refusals(author(rng, 2u), native);
    report(cases, t, owner::coverage().load(), unsigned(owner::branch_count), mode);
    return 0;
} catch (const std::exception &e) {
    std::fprintf(stderr, "%s\n", e.what());
    return 1;
}
