// Validate native TU1.5 portal visibility mode classifier (30D80).
#include "native_tu15_frame_misc_harness.hpp"
#include "pstencil/native_tu15_light_portal_visibility_mode.hpp"

using namespace frame_misc_harness;
namespace owner = halo2::native_light_portal_visibility_mode_detail;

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

    const std::uint32_t stack = 0x20010800u + pick(16u) * 4u;
    for (std::uint32_t at = stack - 0x40u; at < stack + 0x40u; at += 4u) m.put(at, std::uint32_t(rng()));
    m.put(stack, 0x30f00u);

    const std::uint32_t state_ptr = 0x10020000u;
    m.put(0x4920e4u, state_ptr);

    const unsigned scenario = n % 5u;
    std::uint32_t flags = (pick(0x1000u) << 3u);
    std::uint8_t state_byte = std::uint8_t(pick(256u) & ~0x20u);
    std::uint8_t arg1 = 0u, arg2 = 0u;
    if (scenario == 0u) {
        flags |= 1u;
    } else if (scenario == 1u) {
        state_byte |= 0x20u;
    } else if (scenario == 2u) {
        flags |= 2u;
        arg1 = std::uint8_t(1u + pick(255u));
    } else if (scenario == 3u) {
        flags |= 4u;
        if (pick(2u)) flags |= 2u;
        arg1 = 0u;
        arg2 = std::uint8_t(1u + pick(255u));
    } else {
        if (pick(2u)) flags |= 2u;
        if (pick(2u)) flags |= 4u;
        arg1 = 0u;
        arg2 = 0u;
    }
    m.put(0x4c6834u, flags);
    m.put(state_ptr, state_byte, 1);
    m.put(stack + 4u, arg1, 1);
    m.put(stack + 8u, arg2, 1);

    random_abi(rng, c, stack);
    return c;
}

bool native(WorldState &s) {
    return owner::bridge(s, [](auto &v) { original::native_frame_misc_reference_30d80(v); });
}
void reference(WorldState &s) { original::run_30d80(s); }
} // namespace

int main(int argc, char **argv) try {
    const unsigned cases = argc > 1 ? unsigned(std::stoul(argv[1])) : 4000;
    const std::string mode = argc > 2 ? argv[2] : "";
    set_mode(mode, "HALO2_VERIFY_LIGHT_PORTAL_VISIBILITY_MODE");
    std::mt19937 rng(0x30d80u + (census_mode ? 1u : 0u) + (mode == "verify" ? 2u : 0u));
    Totals t;
    for (unsigned n = 0; n < cases; ++n) {
        if (!compare(n, author(rng, n), native, reference, t)) return 1;
    }
    auto fc = author(rng, 1u);
    fc.memory.drop(0x4c6834u);
    if (!compare(cases, fc, native, reference, t)) return 1;
    if (!census_mode) check_refusals(author(rng, 2u), native);
    report(cases, t, owner::coverage().load(), unsigned(owner::branch_count), mode);
    return 0;
} catch (const std::exception &e) {
    std::fprintf(stderr, "%s\n", e.what());
    return 1;
}
