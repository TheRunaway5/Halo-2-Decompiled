// Validate native TU1.5 sound random short range evaluator (127E00) against
// its source body in source_sound_random_short_tu15_generated.cpp.
#include "audio/native_tu15_sound_random_short.hpp"
#include "native_tu15_frame_misc_harness.hpp"

using namespace frame_misc_harness;
namespace owner = halo2::native_sound_random_short_detail;

namespace original {
using namespace halo2::physics_world_runtime_detail;
static std::uint32_t selected(std::uint32_t p, SourcePhysicsContactImage) { return p; }
#include "body.inc"
#include "reference.inc"
} // namespace original

namespace {
constexpr std::uint32_t sound_def_base = 0x10000000u;
constexpr std::uint32_t gestalt_base = 0x10010000u;
constexpr std::uint32_t scales_base = 0x10020100u;
constexpr std::uint32_t seed_addr = 0x10030000u;

Case author(std::mt19937 &rng, unsigned n) {
    Case c;
    auto &m = c.memory;
    const auto pick = [&](std::uint32_t k) { return std::uint32_t(rng() % k); };
    const unsigned shape = n % 8u;
    const auto stack = 0x20010040u + pick(32u) * 4u;
    std::mt19937_64 fp_rng(rng());

    for (std::uint32_t at = stack - 0x40u; at < stack + 0x40u; at += 4u) m.put(at, std::uint32_t(rng()));
    for (std::uint32_t at = scales_base - 0x100u; at < scales_base + 0x200u; at += 4u) m.put(at, std::uint32_t(rng()));

    const std::int16_t scale_idx = (shape == 1u) ? -2 : static_cast<std::int16_t>(pick(4u));
    m.put(sound_def_base + 0x6u, static_cast<std::uint16_t>(scale_idx), 2);
    m.put(0x52d664u, gestalt_base);
    m.put(gestalt_base + 0x4u, scales_base);
    m.put(seed_addr, std::uint32_t(rng()));
    m.put(0x46a0c8u, 0x4f800000u);
    m.put(0x46a160u, (shape == 2u) ? special_float(fp_rng) : 0x37800000u);

    const std::uint32_t entry = scales_base + static_cast<std::uint32_t>(scale_idx * 0x38);
    const std::int16_t lo = static_cast<std::int16_t>(int(pick(4000u)) - 2000);
    const std::int16_t hi = static_cast<std::int16_t>(int(pick(4000u)) - 2000);
    m.put(entry + 0x18u, static_cast<std::uint16_t>(lo), 2);
    m.put(entry + 0x1au, static_cast<std::uint16_t>(hi), 2);

    if (shape == 7u) {
        const std::uint32_t targets[]{sound_def_base, 0x52d664u, gestalt_base, scales_base, seed_addr, 0x46a160u};
        m.drop(targets[pick(6u)]);
    }

    m.put(stack, 0x127e80u + pick(0x100u));
    random_abi(rng, c, stack);
    c.abi.gp[0] = sound_def_base;
    c.abi.gp[1] = seed_addr;
    return c;
}

bool native(WorldState &s) {
    return owner::bridge(s, [](auto &v) { original::native_frame_misc_reference_127e00(v); });
}
void reference(WorldState &s) { original::run_127e00(s); }
} // namespace

int main(int argc, char **argv) try {
    const unsigned cases = argc > 1 ? unsigned(std::stoul(argv[1])) : 4000;
    const std::string mode = argc > 2 ? argv[2] : "";
    set_mode(mode, "HALO2_VERIFY_SOUND_RANDOM_SHORT");
    std::mt19937 rng(0x127e00u + (census_mode ? 1u : 0u) + (mode == "verify" ? 2u : 0u));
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
