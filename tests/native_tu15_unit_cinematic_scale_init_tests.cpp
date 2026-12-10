// Validate native TU1.5 unit cinematic scale initializer (380DF0) against
// its source body in source_unit_cinematic_tu15_generated.cpp.
#include "campaign/native_tu15_unit_cinematic_scale_init.hpp"
#include "native_tu15_frame_misc_harness.hpp"

using namespace frame_misc_harness;
namespace owner = halo2::native_unit_cinematic_scale_init_detail;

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
    const auto stack = 0x20010200u + std::uint32_t(rng() % 32u) * 4u;
    for (std::uint32_t at = stack - 0x20u; at < stack + 0x20u; at += 4u)
        m.put(at, std::uint32_t(rng()));
    std::mt19937_64 fp_rng(rng());
    m.put(0x46a49cu, (n % 4u == 0u) ? special_float(fp_rng) : std::uint32_t(rng()));
    m.put(0x5564dcu, std::uint32_t(rng()));
    m.put(stack, 0x110000u);
    if ((n % 8u) == 7u) m.denied_write = 0x5564dcu;
    random_abi(rng, c, stack);
    return c;
}

bool native(WorldState &s) {
    return owner::bridge(s, [](auto &v) { original::native_frame_misc_reference_380df0(v); });
}
void reference(WorldState &s) { original::run_380df0(s); }
} // namespace

int main(int argc, char **argv) try {
    const unsigned cases = argc > 1 ? unsigned(std::stoul(argv[1])) : 4000;
    const std::string mode = argc > 2 ? argv[2] : "";
    set_mode(mode, "HALO2_VERIFY_UNIT_CINEMATIC_SCALE_INIT");
    std::mt19937 rng(0x380df0u + (census_mode ? 1u : 0u) + (mode == "verify" ? 2u : 0u));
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
