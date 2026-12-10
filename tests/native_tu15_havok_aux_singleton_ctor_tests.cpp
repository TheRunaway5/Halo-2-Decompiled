// Validate native TU1.5 Havok vehicle auxiliary static instance constructor (30BAE0).
#include "native_tu15_frame_misc_harness.hpp"
#include "gameplay/vehicles/native_tu15_havok_aux_singleton_ctor.hpp"

using namespace frame_misc_harness;
namespace owner = halo2::native_havok_aux_singleton_ctor_detail;

namespace original {
using namespace halo2::physics_world_runtime_detail;
static std::uint32_t selected(std::uint32_t p, halo2::SourcePhysicsContactImage) { return p; }
#include "body.inc"
#include "reference.inc"
} // namespace original

namespace {
Case author(std::mt19937 &rng, unsigned n) {
    Case c;
    auto &m = c.memory;
    const auto pick = [&](std::uint32_t k) { return std::uint32_t(rng() % k); };
    const unsigned shape = n % 8u;
    const auto stack = 0x20010400u + pick(32u) * 4u;
    constexpr std::uint32_t obj = 0x20020000u;

    for (std::uint32_t at = stack - 0x20u; at < stack + 0x20u; at += 4u)
        m.put(at, std::uint32_t(rng()));
    m.put(stack, 0x38313au);
    for (std::uint32_t at = obj; at < obj + 0x10u; at += 4u) m.put(at, std::uint32_t(rng()));

    if (shape == 7u) m.drop(obj);

    random_abi(rng, c, stack);
    c.abi.gp[1] = obj;
    return c;
}

bool native(WorldState &s) {
    return owner::bridge(s, [](auto &v) { original::native_frame_misc_reference_30bae0(v); });
}
void reference(WorldState &s) { original::run_30bae0(s); }
} // namespace

int main(int argc, char **argv) try {
    const unsigned cases = argc > 1 ? unsigned(std::stoul(argv[1])) : 4000;
    const std::string mode = argc > 2 ? argv[2] : "";
    set_mode(mode, "HALO2_VERIFY_HAVOK_AUX_SINGLETON_CTOR");
    std::mt19937 rng(0x30bae0u + (census_mode ? 1u : 0u) + (mode == "verify" ? 2u : 0u));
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
