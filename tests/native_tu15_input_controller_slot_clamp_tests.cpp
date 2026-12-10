// Validate native TU1.5 input controller slot clamp (193ED6).
#include "native_tu15_frame_misc_harness.hpp"
#include "input/native_tu15_input_controller_slot_clamp.hpp"

using namespace frame_misc_harness;
namespace owner = halo2::native_input_controller_slot_clamp_detail;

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
    const unsigned shape = n % 7u;
    const auto stack = 0x20010400u + pick(32u) * 4u;

    for (std::uint32_t at = stack - 0x20u; at < stack + 0x10u; at += 4u) m.put(at, std::uint32_t(rng()));
    m.put(stack, 0x193f00u);
    if (shape == 6u) m.drop(stack);

    random_abi(rng, c, stack);
    if (shape < 4u) c.abi.gp[0] = shape;
    else if (shape == 4u) c.abi.gp[0] = 0xffffffffu;
    else c.abi.gp[0] = 4u + pick(100u);
    return c;
}

bool native(WorldState &s) {
    return owner::bridge(s, [](auto &v) { original::native_frame_misc_reference_193ed6(v); });
}
void reference(WorldState &s) { original::run_193ed6(s); }
} // namespace

int main(int argc, char **argv) try {
    const unsigned cases = argc > 1 ? unsigned(std::stoul(argv[1])) : 4000;
    const std::string mode = argc > 2 ? argv[2] : "";
    set_mode(mode, "HALO2_VERIFY_INPUT_CONTROLLER_SLOT_CLAMP");
    std::mt19937 rng(0x193ed6u + (census_mode ? 1u : 0u) + (mode == "verify" ? 2u : 0u));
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
