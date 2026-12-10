// Validate native TU1.5 sound property string-id mapper (1974B0) against its
// source bodies in source_sound_properties_tu15_generated.cpp and
// source_combat_action_tu15_generated.cpp.
#include "audio/native_tu15_sound_property_id_map.hpp"
#include "native_tu15_frame_misc_harness.hpp"

using namespace frame_misc_harness;
namespace owner = halo2::native_sound_property_id_map_detail;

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
    const unsigned shape = n % 10u;
    const auto stack = 0x20010200u + pick(32u) * 4u;
    for (std::uint32_t at = stack - 0x20u; at < stack + 0x20u; at += 4u)
        m.put(at, std::uint32_t(rng()));
    m.put(stack, 0x229161u);

    std::uint32_t id = 0u;
    switch (shape) {
    case 0: id = 0x1300012du; break;
    case 1: id = 0x14000135u; break;
    case 2: id = 0x1600013cu; break;
    case 3: id = 0x1600013du; break;
    case 4: id = 0x1600013eu; break;
    case 5: id = 0x1600013fu; break;
    case 6: id = 0x16000140u + pick(0x100u); break; // > pivot, unmapped_high
    case 7: id = 0x80000000u | pick(0x10000u); break; // negative signed -> unmapped_low
    case 8: id = 0x15000000u + pick(0x1000u); break; // positive < pivot -> unmapped_low
    default: id = std::uint32_t(rng()); break;
    }

    random_abi(rng, c, stack);
    c.abi.gp[1] = id;
    return c;
}

bool native(WorldState &s) {
    return owner::bridge(s, [](auto &v) { original::native_frame_misc_reference_1974b0(v); });
}
void reference(WorldState &s) { original::run_1974b0(s); }
} // namespace

int main(int argc, char **argv) try {
    const unsigned cases = argc > 1 ? unsigned(std::stoul(argv[1])) : 4000;
    const std::string mode = argc > 2 ? argv[2] : "";
    set_mode(mode, "HALO2_VERIFY_SOUND_PROPERTY_ID_MAP");
    std::mt19937 rng(0x1974b0u + (census_mode ? 1u : 0u) + (mode == "verify" ? 2u : 0u));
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
