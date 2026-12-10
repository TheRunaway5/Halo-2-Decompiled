// Validate native TU1.5 profile binding slot value setter (54FB0).
#include "native_tu15_frame_misc_harness.hpp"
#include "input/native_tu15_profile_binding_set_slot_value.hpp"

using namespace frame_misc_harness;
namespace owner = halo2::native_profile_binding_set_slot_value_detail;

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
    m.put(stack, 0x1929feu);
    m.put(stack + 4u, std::uint32_t(rng()));
    const std::uint32_t slot = pick(4u);
    m.put(0x4d61d8u, (shape == 0u) ? 0u : 1u);
    m.put(0x48377cu, (shape == 1u) ? 0u : 1u);
    m.put(0x4d61c8u + slot * 4u, 0u);
    if (shape == 4u) m.drop(0x4d61c8u + slot * 4u);
    random_abi(rng, c, stack);
    c.abi.gp[1] = slot;
    return c;
}

bool native(WorldState &s) {
    return owner::bridge(s, [](auto &v) { original::native_frame_misc_reference_54fb0(v); });
}
void reference(WorldState &s) { original::run_54fb0(s); }
} // namespace

int main(int argc, char **argv) try {
    const unsigned cases = argc > 1 ? unsigned(std::stoul(argv[1])) : 4000;
    const std::string mode = argc > 2 ? argv[2] : "";
    set_mode(mode, "HALO2_VERIFY_PROFILE_BINDING_SET_SLOT_VALUE");
    std::mt19937 rng(0x54fb0u + (census_mode ? 1u : 0u) + (mode == "verify" ? 2u : 0u));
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
