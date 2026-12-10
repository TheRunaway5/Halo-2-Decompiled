// Validate native TU1.5 object function globals reset (10FA90).
#include "native_tu15_frame_misc_harness.hpp"
#include "gameplay/objects/native_tu15_object_function_globals_reset.hpp"

using namespace frame_misc_harness;
namespace owner = halo2::native_object_function_globals_reset_detail;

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
    const unsigned shape = n % 6u;
    const auto stack = 0x20010400u + pick(32u) * 4u;
    for (std::uint32_t at = stack - 0x20u; at < stack + 0x20u; at += 4u)
        m.put(at, std::uint32_t(rng()));
    m.put(stack, 0x10fb5fu);

    constexpr std::uint32_t globals = 0x10010000u;
    m.put(0x51daf4u, globals);
    for (std::uint32_t off = 0x280u; off <= 0x300u; off += 4u)
        m.put(globals + off, std::uint32_t(rng()));

    if (shape == 4u) m.drop(0x51daf4u);
    else if (shape == 5u) m.drop(globals);
    random_abi(rng, c, stack);
    return c;
}

bool native(WorldState &s) {
    return owner::bridge(s, [](auto &v) { original::native_frame_misc_reference_10fa90(v); });
}
void reference(WorldState &s) { original::run_10fa90(s); }
} // namespace

int main(int argc, char **argv) try {
    const unsigned cases = argc > 1 ? unsigned(std::stoul(argv[1])) : 4000;
    const std::string mode = argc > 2 ? argv[2] : "";
    set_mode(mode, "HALO2_VERIFY_OBJECT_FUNCTION_GLOBALS_RESET");
    std::mt19937 rng(0x10fa90u + (census_mode ? 1u : 0u) + (mode == "verify" ? 2u : 0u));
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
