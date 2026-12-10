// Validate native TU1.5 character placement settings block lookup (1ECC80)
// against its source body in source_campaign_ai_placement_settings_tu15_generated.cpp.
#include "campaign/ai/native_tu15_character_placement_lookup.hpp"
#include "native_tu15_frame_misc_harness.hpp"

using namespace frame_misc_harness;
namespace owner = halo2::native_character_placement_lookup_detail;

namespace original {
using namespace halo2::physics_world_runtime_detail;
static std::uint32_t selected(std::uint32_t p, SourcePhysicsContactImage) { return p; }
#include "body.inc"
#include "reference.inc"
} // namespace original

namespace {
constexpr std::uint32_t tag_instances = 0x10000000u;
constexpr std::uint32_t char_def_0 = 0x10010000u;
constexpr std::uint32_t char_def_1 = 0x10010100u;
constexpr std::uint32_t char_def_2 = 0x10010200u;

Case author(std::mt19937 &rng, unsigned n) {
    Case c;
    auto &m = c.memory;
    const auto pick = [&](std::uint32_t k) { return std::uint32_t(rng() % k); };
    const unsigned shape = n % 8u;
    const auto stack = 0x20010040u + pick(32u) * 4u;

    for (std::uint32_t at = stack - 0x20u; at < stack + 0x20u; at += 4u) m.put(at, std::uint32_t(rng()));
    m.put(0x4f0414u, tag_instances);
    m.put(tag_instances + 2u * 16u + 8u, char_def_0);
    m.put(tag_instances + 0x8002u * 16u + 8u, char_def_0);
    m.put(tag_instances + 3u * 16u + 8u, char_def_1);
    m.put(tag_instances + 4u * 16u + 8u, char_def_2);

    m.put(char_def_0 + 0x8u, 0x11110003u);
    m.put(char_def_0 + 0x44u, 0u);
    m.put(char_def_0 + 0x48u, 0x20000010u);

    m.put(char_def_1 + 0x8u, 0x22220004u);
    m.put(char_def_1 + 0x44u, 0xffffffffu); // negative count also keeps walking
    m.put(char_def_1 + 0x48u, 0x20000020u);

    m.put(char_def_2 + 0x8u, 0xffffffffu);
    m.put(char_def_2 + 0x44u, 2u);
    m.put(char_def_2 + 0x48u, 0x20000030u);

    std::uint32_t datum = (shape == 2u) ? 0xaaaa8002u : 0xaaaa0002u;
    if (shape == 0u) {
        datum = 0xffffffffu;
    } else if (shape == 1u || shape == 2u) {
        m.put(char_def_0 + 0x44u, 1u);
    } else if (shape == 3u || shape == 4u) {
        // walks 0 -> 1 -> 2 and finds at 2
    } else if (shape == 5u || shape == 6u) {
        m.put(char_def_2 + 0x44u, 0u); // walks 0 -> 1 -> 2 -> -1 exhausted
    } else {
        const std::uint32_t targets[]{0x4f0414u, char_def_0, tag_instances};
        m.drop(targets[pick(3u)]);
    }

    m.put(stack, 0x1ecc00u + pick(0x100u));
    random_abi(rng, c, stack);
    c.abi.gp[1] = datum;
    return c;
}

bool native(WorldState &s) {
    return owner::bridge(s, [](auto &v) { original::native_frame_misc_reference_1ecc80(v); });
}
void reference(WorldState &s) { original::run_1ecc80(s); }
} // namespace

int main(int argc, char **argv) try {
    const unsigned cases = argc > 1 ? unsigned(std::stoul(argv[1])) : 4000;
    const std::string mode = argc > 2 ? argv[2] : "";
    set_mode(mode, "HALO2_VERIFY_CHARACTER_PLACEMENT_LOOKUP");
    std::mt19937 rng(0x1ecc80u + (census_mode ? 1u : 0u) + (mode == "verify" ? 2u : 0u));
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
