// Validate native TU1.5 CRT strrchr (32C0A0).
#include "native_tu15_frame_misc_harness.hpp"
#include "campaign/native_tu15_crt_strrchr.hpp"

using namespace frame_misc_harness;
namespace owner = halo2::native_crt_strrchr_detail;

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
    const unsigned shape = n % 7u;
    const auto stack = 0x20010800u + pick(32u) * 4u;
    constexpr std::uint32_t str = 0x20020100u;
    for (std::uint32_t at = stack - 0x40u; at < stack + 0x20u; at += 4u) m.put(at, std::uint32_t(rng()));
    m.put(stack, 0x32c100u);
    m.put(stack + 4u, str);
    const std::uint32_t len = (shape == 0u) ? 0u : (1u + pick(24u));
    for (std::uint32_t i = 0u; i < 40u; ++i) {
        m.put(str - 40u + i, 0x41u + (i % 20u), 1);
        m.put(str + i, 0x41u + (i % 20u), 1);
    }
    if (shape == 4u) {
        m.put(str - len, 0u, 1);
    } else {
        m.put(str + len, 0u, 1);
    }
    const std::uint32_t ch = (shape == 1u) ? 0x7au : ((shape == 2u) ? 0u : (0x41u + pick(20u)));
    m.put(stack + 8u, ch);
    if (shape == 6u) m.drop(str);
    random_abi(rng, c, stack);
    if (shape == 4u) c.abi.eflags |= 0x400u;
    else c.abi.eflags &= ~0x400u;
    return c;
}

bool native(WorldState &s) {
    return owner::bridge(s, [](auto &v) { original::native_frame_misc_reference_32c0a0(v); });
}
void reference(WorldState &s) { original::run_32c0a0(s); }
} // namespace

int main(int argc, char **argv) try {
    const unsigned cases = argc > 1 ? unsigned(std::stoul(argv[1])) : 4000;
    const std::string mode = argc > 2 ? argv[2] : "";
    set_mode(mode, "HALO2_VERIFY_CRT_STRRCHR");
    std::mt19937 rng(0x32c0a0u + (census_mode ? 1u : 0u) + (mode == "verify" ? 2u : 0u));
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
