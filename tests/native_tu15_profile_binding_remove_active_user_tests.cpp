// Validate native TU1.5 active profile user remover (21DCB0).
#include "native_tu15_frame_misc_harness.hpp"
#include "input/native_tu15_profile_binding_remove_active_user.hpp"

using namespace frame_misc_harness;
namespace owner = halo2::native_profile_binding_remove_active_user_detail;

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
    const unsigned shape = n % 7u;
    const auto stack = 0x20010800u + pick(32u) * 4u;

    for (std::uint32_t at = stack - 0x20u; at < stack + 0x20u; at += 4u) m.put(at, std::uint32_t(rng()));
    m.put(stack, 0x192998u);

    for (std::uint32_t at = 0x56af00u; at < 0x56b200u; at += 4u) m.put(at, std::uint32_t(rng()));
    const std::uint32_t count = (shape == 0u) ? 0u : 4u;
    m.put(0x56b000u, count);
    m.put(0x56b004u + 0u * 0x44u, 0xffffffffu); // skipped sentinel
    m.put(0x56b004u + 1u * 0x44u, 0x101u);
    m.put(0x56b004u + 2u * 0x44u, 0x202u);
    m.put(0x56b004u + 3u * 0x44u, 0x303u);

    if (shape == 6u) m.drop(0x56b000u);

    random_abi(rng, c, stack);
    if (shape == 1u) c.abi.gp[0] = 0x999u;      // not_found
    else if (shape == 2u) c.abi.gp[0] = 0x303u; // removed_last
    else c.abi.gp[0] = 0x202u;                  // removed_and_compacted
    if (shape == 4u) c.abi.eflags |= 0x400u;  // DF=1
    else c.abi.eflags &= ~0x400u;
    return c;
}

bool native(WorldState &s) {
    return owner::bridge(s, [](auto &v) { original::native_frame_misc_reference_21dcb0(v); });
}
void reference(WorldState &s) { original::run_21dcb0(s); }
} // namespace

int main(int argc, char **argv) try {
    const unsigned cases = argc > 1 ? unsigned(std::stoul(argv[1])) : 4000;
    const std::string mode = argc > 2 ? argv[2] : "";
    set_mode(mode, "HALO2_VERIFY_PROFILE_BINDING_REMOVE_ACTIVE_USER");
    std::mt19937 rng(0x21dcb0u + (census_mode ? 1u : 0u) + (mode == "verify" ? 2u : 0u));
    Totals t;
    for (unsigned n = 0; n < cases; ++n) {
        if (!compare(n, author(rng, n), native, reference, t)) return 1;
    }
    if (!census_mode) check_refusals(author(rng, 3u), native);
    report(cases, t, owner::coverage().load(), unsigned(owner::branch_count), mode);
    return 0;
} catch (const std::exception &e) {
    std::fprintf(stderr, "%s\n", e.what());
    return 1;
}
