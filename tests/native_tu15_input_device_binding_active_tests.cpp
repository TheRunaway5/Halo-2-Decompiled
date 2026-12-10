// Validate native TU1.5 input device binding activity predicate (149E96).
#include "native_tu15_frame_misc_harness.hpp"
#include "input/native_tu15_input_device_binding_active.hpp"

using namespace frame_misc_harness;
namespace owner = halo2::native_input_device_binding_active_detail;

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
    const unsigned shape = n % 5u;
    const auto stack = 0x20010400u + pick(32u) * 4u;
    constexpr std::uint32_t binding = 0x20020000u;

    m.put(stack, 0x149eb0u);
    m.put(binding + 8u, (shape == 1u) ? (pick(0xfffeu) | 1u) : 0u);
    m.put(binding + 12u, (shape == 2u) ? (pick(0xfffeu) | 1u) : 0u);
    if (shape == 3u) m.drop(binding);
    else if (shape == 4u) m.drop(stack);

    random_abi(rng, c, stack);
    c.abi.gp[0] = binding;
    return c;
}

bool native(WorldState &s) {
    return owner::bridge(s, [](auto &v) { original::native_frame_misc_reference_149e96(v); });
}
void reference(WorldState &s) { original::run_149e96(s); }
} // namespace

int main(int argc, char **argv) try {
    const unsigned cases = argc > 1 ? unsigned(std::stoul(argv[1])) : 4000;
    const std::string mode = argc > 2 ? argv[2] : "";
    set_mode(mode, "HALO2_VERIFY_INPUT_DEVICE_BINDING_ACTIVE");
    std::mt19937 rng(0x149e96u + (census_mode ? 1u : 0u) + (mode == "verify" ? 2u : 0u));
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
