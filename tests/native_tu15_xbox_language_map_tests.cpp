// Validate native TU1.5 Xbox language code mapper (11F440) against its source
// bodies in source_cache_startup_tu15_generated.cpp,
// source_combat_action_tu15_generated.cpp, and source_map_world_support_tu15_generated.cpp.
#include "assets/native_tu15_xbox_language_map.hpp"
#include "native_tu15_frame_misc_harness.hpp"

using namespace frame_misc_harness;
namespace owner = halo2::native_xbox_language_map_detail;

namespace original {
using namespace halo2::physics_world_runtime_detail;
static std::uint32_t selected(std::uint32_t p, SourcePhysicsContactImage) { return p; }
static std::uint32_t canonical_branch(std::uint32_t p, SourcePhysicsContactImage) {
    switch (p) {
    case 0x11f44du: case 0x11f453u: case 0x11f459u: case 0x11f45fu:
    case 0x11f465u: case 0x11f46bu: case 0x11f471u: case 0x11f477u:
        return p;
    default:
        throw std::runtime_error("Unbound TU1.5 contact dispatch target");
    }
}
#include "body.inc"
#include "reference.inc"
} // namespace original

namespace {
constexpr std::uint32_t jump_targets[9]{
    0x11f477u, // idx 0 (lang 1 = English -> 0)
    0x11f44du, // idx 1 (lang 2 -> 1)
    0x11f453u, // idx 2 (lang 3 -> 2)
    0x11f459u, // idx 3 (lang 4 -> 3)
    0x11f45fu, // idx 4 (lang 5 -> 4)
    0x11f465u, // idx 5 (lang 6 -> 5)
    0x11f46bu, // idx 6 (lang 7 -> 6)
    0x11f471u, // idx 7 (lang 8 -> 7)
    0x11f477u, // idx 8 (lang 9 -> 0)
};

Case author(std::mt19937 &rng, unsigned n) {
    Case c;
    auto &m = c.memory;
    const auto pick = [&](std::uint32_t k) { return std::uint32_t(rng() % k); };
    const unsigned shape = n % 12u;
    const auto stack = 0x20010200u + pick(32u) * 4u;
    for (std::uint32_t at = stack - 0x20u; at < stack + 0x20u; at += 4u)
        m.put(at, std::uint32_t(rng()));
    m.put(stack, 0x21c11eu);

    for (std::uint32_t i = 0u; i < 9u; ++i) {
        m.put(0x11f47cu + i * 4u, jump_targets[i]);
    }

    std::uint32_t lang = 0u;
    if (shape < 9u) {
        lang = shape + 1u; // 1..9 -> covers all 8 table cases
    } else if (shape == 9u) {
        lang = (n & 16u) ? 0u : (10u + pick(20u)); // out_of_range
    } else if (shape == 10u) {
        lang = 1u + pick(9u);
        m.put(0x11f47cu + (lang - 1u) * 4u, 0xdeadbeefu); // unbound target fault
    } else {
        lang = 1u + pick(9u);
        m.drop(0x11f47cu + (lang - 1u) * 4u); // memory fault
    }

    random_abi(rng, c, stack);
    c.abi.gp[0] = lang;
    return c;
}

bool native(WorldState &s) {
    return owner::bridge(s, [](auto &v) { original::native_frame_misc_reference_11f440(v); });
}
void reference(WorldState &s) { original::run_11f440(s); }
} // namespace

int main(int argc, char **argv) try {
    const unsigned cases = argc > 1 ? unsigned(std::stoul(argv[1])) : 4000;
    const std::string mode = argc > 2 ? argv[2] : "";
    set_mode(mode, "HALO2_VERIFY_XBOX_LANGUAGE_MAP");
    std::mt19937 rng(0x11f440u + (census_mode ? 1u : 0u) + (mode == "verify" ? 2u : 0u));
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
