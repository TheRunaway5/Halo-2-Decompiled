// Validate native TU1.5 vehicle director default pitch initializer (382380).
#include "native_tu15_frame_misc_harness.hpp"
#include "gameplay/vehicles/native_tu15_vehicle_director_default_pitch.hpp"

using namespace frame_misc_harness;
namespace owner = halo2::native_vehicle_director_default_pitch_detail;

namespace original {
using namespace halo2::physics_world_runtime_detail;
#include "body.inc"
#include "reference.inc"
} // namespace original

namespace {
Case author(std::mt19937 &rng, unsigned n) {
    Case c;
    auto &m = c.memory;
    const auto pick = [&](std::uint32_t k) { return std::uint32_t(rng() % k); };
    const auto stack = 0x20010400u + pick(32u) * 4u;
    for (std::uint32_t at = stack - 0x20u; at < stack + 0x20u; at += 4u)
        m.put(at, std::uint32_t(rng()));
    m.put(stack, 0x382390u);

    const std::uint32_t vals[]{0x00000000u, 0x3f800000u, 0xbf800000u, 0x40490fdbu, 0x7fc00001u, std::uint32_t(rng())};
    m.put(0x46a5f8u, vals[n % 6u]);
    m.put(0x56d328u, std::uint32_t(rng()));
    if (n % 5u == 4u) {
        m.drop((n & 1u) ? 0x46a5f8u : 0x56d328u);
    }

    random_abi(rng, c, stack);
    return c;
}

bool native(WorldState &s) {
    return owner::bridge(s, [](auto &v) { original::native_frame_misc_reference_382380(v); });
}
void reference(WorldState &s) { original::run_382380(s); }
} // namespace

int main(int argc, char **argv) try {
    const unsigned cases = argc > 1 ? unsigned(std::stoul(argv[1])) : 4000;
    const std::string mode = argc > 2 ? argv[2] : "";
    set_mode(mode, "HALO2_VERIFY_VEHICLE_DIRECTOR_DEFAULT_PITCH");
    std::mt19937 rng(0x382380u + (census_mode ? 1u : 0u) + (mode == "verify" ? 2u : 0u));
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
