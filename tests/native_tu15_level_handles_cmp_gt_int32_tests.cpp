// Validate native TU1.5 level-handle signed int32 greater-than comparator (1A6000).
#include "native_tu15_frame_misc_harness.hpp"
#include "campaign/native_tu15_level_handles_cmp_gt_int32.hpp"

using namespace frame_misc_harness;
namespace owner = halo2::native_level_handles_cmp_gt_int32_detail;

namespace original {
using namespace halo2::physics_world_runtime_detail;
static constexpr std::uint32_t selected(std::uint32_t v, halo2::SourcePhysicsContactImage) { return v; }
#include "body.inc"
#include "reference.inc"
} // namespace original

namespace {
Case author(std::mt19937 &rng, unsigned n) {
    Case c;
    auto &m = c.memory;
    const auto pick = [&](std::uint32_t k) { return std::uint32_t(rng() % k); };
    const unsigned shape = n % 5u;
    const auto stack = 0x20010800u + pick(32u) * 4u;

    for (std::uint32_t at = stack - 0x20u; at < stack + 0x20u; at += 4u) m.put(at, std::uint32_t(rng()));
    m.put(stack, 0x1a6010u);
    if (shape == 0u) {
        m.put(stack + 4u, 100u);
        m.put(stack + 8u, 50u);
    } else if (shape == 1u) {
        m.put(stack + 4u, 50u);
        m.put(stack + 8u, 50u);
    } else if (shape == 2u) {
        m.put(stack + 4u, 0x80000000u);
        m.put(stack + 8u, 0x7fffffffu);
    } else if (shape == 3u) {
        m.put(stack + 4u, 0x7fffffffu);
        m.put(stack + 8u, 0x80000000u);
    } else {
        m.drop(stack);
    }

    random_abi(rng, c, stack);
    return c;
}

bool native(WorldState &s) {
    return owner::bridge(s, [](auto &v) { original::native_frame_misc_reference_1a6000(v); });
}
void reference(WorldState &s) { original::run_1a6000(s); }
} // namespace

int main(int argc, char **argv) try {
    const unsigned cases = argc > 1 ? unsigned(std::stoul(argv[1])) : 4000;
    const std::string mode = argc > 2 ? argv[2] : "";
    set_mode(mode, "HALO2_VERIFY_LEVEL_HANDLES_CMP_GT_INT32");
    std::mt19937 rng(0x1a6000u + (census_mode ? 1u : 0u) + (mode == "verify" ? 2u : 0u));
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
