// Validate native TU1.5 sound class entry lookup (228220) against its source
// body in source_sound_scalar_tu15_generated.cpp.
#include "audio/native_tu15_sound_class_lookup.hpp"
#include "native_tu15_frame_misc_harness.hpp"

using namespace frame_misc_harness;
namespace owner = halo2::native_sound_class_lookup_detail;

namespace original {
using namespace halo2::physics_world_runtime_detail;
static std::uint32_t selected(std::uint32_t p, SourcePhysicsContactImage) { return p; }
#include "body.inc"
#include "reference.inc"
} // namespace original

namespace {
constexpr std::uint32_t globals_base = 0x10000000u;
constexpr std::uint32_t sg_base = 0x10010000u;
constexpr std::uint32_t tag_instances = 0x10020000u;
constexpr std::uint32_t classes_def = 0x10030000u;
constexpr std::uint32_t classes_block = 0x10040000u;

Case author(std::mt19937 &rng, unsigned n) {
    Case c;
    auto &m = c.memory;
    const auto pick = [&](std::uint32_t k) { return std::uint32_t(rng() % k); };
    const unsigned shape = n % 8u;
    const auto stack = 0x20010040u + pick(32u) * 4u;

    for (std::uint32_t at = stack - 0x20u; at < stack + 0x20u; at += 4u) m.put(at, std::uint32_t(rng()));
    const std::uint32_t tag_idx = (shape == 3u) ? (0x8002u + pick(16u)) : (2u + pick(16u));
    const std::uint32_t classes_datum = 0xabcd0000u | tag_idx;

    m.put(0x4ecc1cu, globals_base);
    m.put(globals_base + 0xc0u, 1u);
    m.put(globals_base + 0xc4u, sg_base);
    m.put(sg_base + 0x4u, classes_datum);
    m.put(0x4f0414u, tag_instances);
    m.put(tag_instances + tag_idx * 16u + 8u, classes_def);
    m.put(classes_def + 0x4u, classes_block);

    std::int16_t class_idx = (shape == 2u) ? -3 : static_cast<std::int16_t>(pick(32u));
    if (shape == 0u) {
        m.put(globals_base + 0xc0u, 0u);
        m.put(0x4u, classes_datum); // map null+4 so null_sound_globals branch completes
    } else if (shape == 7u) {
        const std::uint32_t targets[]{0x4ecc1cu, globals_base, sg_base, 0x4f0414u, classes_def};
        m.drop(targets[pick(5u)]);
    }

    m.put(stack, 0x228000u + pick(0x100u));
    m.put(stack + 4u, static_cast<std::uint16_t>(class_idx) | (pick(0x10000u) << 16));
    random_abi(rng, c, stack);
    return c;
}

bool native(WorldState &s) {
    return owner::bridge(s, [](auto &v) { original::native_frame_misc_reference_228220(v); });
}
void reference(WorldState &s) { original::run_228220(s); }
} // namespace

int main(int argc, char **argv) try {
    const unsigned cases = argc > 1 ? unsigned(std::stoul(argv[1])) : 4000;
    const std::string mode = argc > 2 ? argv[2] : "";
    set_mode(mode, "HALO2_VERIFY_SOUND_CLASS_LOOKUP");
    std::mt19937 rng(0x228220u + (census_mode ? 1u : 0u) + (mode == "verify" ? 2u : 0u));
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
