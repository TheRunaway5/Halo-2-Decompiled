// Validate native TU1.5 AI prop distance sign test (2753C0).
#include "native_tu15_frame_misc_harness.hpp"
#include "campaign/ai/native_tu15_ai_prop_distance_sign_test.hpp"

using namespace frame_misc_harness;
namespace owner = halo2::native_ai_prop_distance_sign_test_detail;

namespace original {
using namespace halo2::physics_world_runtime_detail;
using frame_misc_harness::sign_extend;
#include "body.inc"
#include "reference.inc"
} // namespace original

namespace {
Case author(std::mt19937 &rng, unsigned n) {
    Case c;
    auto &m = c.memory;
    const auto pick = [&](std::uint32_t k) { return std::uint32_t(rng() % k); };
    const unsigned shape = n % 14u;
    const auto stack = 0x20010400u + pick(32u) * 4u;
    const auto input = 0x20020000u + pick(16u) * 0x20u;

    for (std::uint32_t at = stack - 0x20u; at < stack + 0x20u; at += 4u)
        m.put(at, std::uint32_t(rng()));
    m.put(stack, 0x2753c001u);
    m.put(stack + 0x0cu, input);

    static constexpr std::uint32_t kFloats[]{
        0x00000000u, 0x80000000u, 0x3f800000u, 0xbf800000u,
        0x40000000u, 0xc0000000u, 0x7fc00000u, 0x7f800000u,
    };
    m.put(input + 8u, shape < 8u ? kFloats[shape] : std::uint32_t(rng()));
    m.put(0x46a0e8u, shape < 8u ? kFloats[(shape + 2u) & 7u] : 0x00000000u);

    if (shape == 11u) m.drop(stack + 0x0cu);
    else if (shape == 12u) m.drop(input + 8u);
    else if (shape == 13u) m.drop(0x46a0e8u);

    random_abi(rng, c, stack);
    return c;
}

bool native(WorldState &s) {
    return owner::bridge(s, [](auto &v) { original::native_frame_misc_reference_2753c0(v); });
}
void reference(WorldState &s) { original::run_2753c0(s); }
} // namespace

int main(int argc, char **argv) try {
    const unsigned cases = argc > 1 ? unsigned(std::stoul(argv[1])) : 4000;
    const std::string mode = argc > 2 ? argv[2] : "";
    set_mode(mode, "HALO2_VERIFY_AI_PROP_DISTANCE_SIGN_TEST");
    std::mt19937 rng(0x2753c0u + (census_mode ? 1u : 0u) + (mode == "verify" ? 2u : 0u));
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
