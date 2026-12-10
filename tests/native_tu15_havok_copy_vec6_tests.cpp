// Validate native TU1.5 Havok 6x128-bit vector block copy (2F1DA0).
#include "native_tu15_frame_misc_harness.hpp"
#include "physics/native_tu15_havok_copy_vec6.hpp"

using namespace frame_misc_harness;
namespace owner = halo2::native_havok_copy_vec6_detail;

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
    const auto stack = 0x20010400u + pick(32u) * 4u;
    for (std::uint32_t at = stack - 0x20u; at < stack + 0x20u; at += 4u)
        m.put(at, std::uint32_t(rng()));

    constexpr std::uint32_t src = 0x10020000u;
    constexpr std::uint32_t dst = 0x10021000u;
    m.put(stack, 0x2f1dd4u);
    m.put(stack + 4u, src);
    for (std::uint32_t off = 0u; off < 0x60u; off += 4u) {
        m.put(src + off, std::uint32_t(rng()));
        m.put(dst + off, std::uint32_t(rng()));
    }
    if (n % 6u == 5u) {
        m.drop((n & 1u) ? src : dst);
    }

    random_abi(rng, c, stack);
    c.abi.gp[1] = dst;
    return c;
}

bool native(WorldState &s) {
    return owner::bridge(s, [](auto &v) { original::native_frame_misc_reference_2f1da0(v); });
}
void reference(WorldState &s) { original::run_2f1da0(s); }
} // namespace

int main(int argc, char **argv) try {
    const unsigned cases = argc > 1 ? unsigned(std::stoul(argv[1])) : 4000;
    const std::string mode = argc > 2 ? argv[2] : "";
    set_mode(mode, "HALO2_VERIFY_HAVOK_COPY_VEC6");
    std::mt19937 rng(0x2f1da0u + (census_mode ? 1u : 0u) + (mode == "verify" ? 2u : 0u));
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
