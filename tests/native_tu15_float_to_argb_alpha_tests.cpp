// Validate native TU1.5 float-to-ARGB-alpha byte packer (134AD0)
// against its source body in source_campaign_dof_recipe_tu15_generated.cpp.
#include "native_tu15_frame_misc_harness.hpp"
#include "campaign/native_tu15_float_to_argb_alpha.hpp"
#include <bit>

using namespace frame_misc_harness;
namespace owner = halo2::native_float_to_argb_alpha_detail;

namespace original {
using namespace halo2::physics_world_runtime_detail;
#include "body.inc"
#include "reference.inc"
} // namespace original

namespace {
std::uint32_t fbits(float v) { return std::bit_cast<std::uint32_t>(v); }

Case author(std::mt19937 &rng, unsigned n) {
    Case c;
    auto &m = c.memory;
    const auto pick = [&](std::uint32_t k) { return std::uint32_t(rng() % k); };
    const unsigned shape = n % 5u;
    const auto stack = 0x20010400u + pick(32u) * 4u;
    for (std::uint32_t at = stack - 0x20u; at < stack + 0x20u; at += 4u)
        m.put(at, std::uint32_t(rng()));
    m.put(stack + 0u, 0x134c00u);

    std::mt19937_64 frng(rng());
    m.put(0x46a148u, (shape == 2u) ? special_float(frng) : fbits(255.0f));
    m.put(stack + 4u, (shape == 1u) ? special_float(frng) : fbits(float(pick(101u)) / 100.0f));

    if (shape == 4u) {
        if (pick(2u)) m.drop(0x46a148u);
        else m.drop(stack + 4u);
    }

    random_abi(rng, c, stack);
    if (c.abi.x87_depth > 5u) c.abi.x87_depth = 0u;
    return c;
}

bool native(WorldState &s) {
    return owner::bridge(s, [](auto &v) { original::native_frame_misc_reference_134ad0(v); });
}
void reference(WorldState &s) { original::run_134ad0(s); }
} // namespace

int main(int argc, char **argv) try {
    const unsigned cases = argc > 1 ? unsigned(std::stoul(argv[1])) : 4000;
    const std::string mode = argc > 2 ? argv[2] : "";
    set_mode(mode, "HALO2_VERIFY_FLOAT_TO_ARGB_ALPHA");
    std::mt19937 rng(0x134ad0u + (census_mode ? 1u : 0u) + (mode == "verify" ? 2u : 0u));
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
