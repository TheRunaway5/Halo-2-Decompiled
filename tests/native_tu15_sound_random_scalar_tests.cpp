// Validate native TU1.5 sound random scalar range evaluator (127D70) against
// its source body in source_sound_random_scalar_tu15_generated.cpp.
#include "audio/native_tu15_sound_random_scalar.hpp"
#include "native_tu15_frame_misc_harness.hpp"

using namespace frame_misc_harness;
namespace owner = halo2::native_sound_random_scalar_detail;

namespace original {
using namespace halo2::physics_world_runtime_detail;
static std::uint32_t selected(std::uint32_t p, SourcePhysicsContactImage) { return p; }
static std::uint32_t native_single_spill(long double x, std::uint16_t &status) {
    return owner::x87_single_spill(x, status);
}
#include "body.inc"
#include "reference.inc"
} // namespace original

namespace {
constexpr std::uint32_t sound_def_base = 0x10000000u;
constexpr std::uint32_t gestalt_base = 0x10010000u;
constexpr std::uint32_t scales_base = 0x10020100u;
constexpr std::uint32_t rng_state_base = 0x10030000u;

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
    m.put(0x4f3cd8u, rng_state_base);
    m.put(rng_state_base + 0x4u, std::uint32_t(rng()));
    m.put(0x46a0c8u, 0x4f800000u); // 2^32
    m.put(0x46a160u, (shape == 2u) ? special_float(fp_rng) : 0x37800000u); // 1/65536

    const std::uint32_t entry = scales_base + static_cast<std::uint32_t>(scale_idx * 0x38);
    if (shape == 3u) {
        m.put(entry + 0x10u, special_float(fp_rng));
        m.put(entry + 0x14u, special_float(fp_rng));
    } else {
        m.put(entry + 0x10u, std::bit_cast<std::uint32_t>(float(int(pick(200u)) - 100) * 0.25f));
        m.put(entry + 0x14u, std::bit_cast<std::uint32_t>(float(int(pick(200u)) - 100) * 0.25f));
    }

    if (shape == 7u) {
        const std::uint32_t targets[]{sound_def_base, 0x52d664u, 0x4f3cd8u, rng_state_base, 0x46a160u, scales_base};
        m.drop(targets[pick(6u)]);
    }

    m.put(stack, 0x127000u + pick(0x100u));
    random_abi(rng, c, stack);
    c.abi.gp[0] = sound_def_base;
    return c;
}

bool native(WorldState &s) {
    return owner::bridge(s, [](auto &v) { original::native_frame_misc_reference_127d70(v); });
}
void reference(WorldState &s) { original::run_127d70(s); }
} // namespace

int main(int argc, char **argv) try {
    const unsigned cases = argc > 1 ? unsigned(std::stoul(argv[1])) : 4000;
    const std::string mode = argc > 2 ? argv[2] : "";
    set_mode(mode, "HALO2_VERIFY_SOUND_RANDOM_SCALAR");
    std::mt19937 rng(0x127d70u + (census_mode ? 1u : 0u) + (mode == "verify" ? 2u : 0u));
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
