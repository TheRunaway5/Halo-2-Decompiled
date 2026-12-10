// Validate native TU1.5 Havok conveyor contact constraint memory requirements (325E90).
#include "native_tu15_frame_misc_harness.hpp"
#include "rendering/world/native_tu15_havok_conveyor_mem_requirements_base.hpp"

using namespace frame_misc_harness;
namespace owner = halo2::native_havok_conveyor_mem_requirements_base_detail;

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
    for (std::uint32_t at = stack - 0x20u; at < stack + 0x10u; at += 4u)
        m.put(at, std::uint32_t(rng()));

    constexpr std::uint32_t self = 0x10020000u;
    constexpr std::uint32_t out = 0x10030000u;
    m.put(stack, 0x325ef0u);
    m.put(stack + 4u, out);
    for (std::uint32_t off = 0u; off < 0x10u; off += 4u)
        m.put(out + off, std::uint32_t(rng()));

    const std::uint32_t cnt = (n % 3u == 0u) ? pick(2u)
        : (n % 3u == 1u) ? (2u + pick(16u))
        : std::uint32_t(-1 - int(pick(4u)));
    m.put(self + 0x94u, cnt);

    random_abi(rng, c, stack);
    c.abi.gp[1] = self;
    return c;
}

bool native(WorldState &s) {
    return owner::bridge(s, [](auto &v) { original::native_frame_misc_reference_325e90(v); });
}
void reference(WorldState &s) { original::run_325e90(s); }
} // namespace

int main(int argc, char **argv) try {
    const unsigned cases = argc > 1 ? unsigned(std::stoul(argv[1])) : 4000;
    const std::string mode = argc > 2 ? argv[2] : "";
    set_mode(mode, "HALO2_VERIFY_HAVOK_CONVEYOR_MEM_REQUIREMENTS_BASE");
    std::mt19937 rng(0x325e90u + (census_mode ? 1u : 0u) + (mode == "verify" ? 2u : 0u));
    Totals t;
    for (unsigned n = 0; n < cases; ++n) {
        if (!compare(n, author(rng, n), native, reference, t)) return 1;
    }
    static constexpr std::uint32_t fault_addrs[]{0x10020094u};
    for (unsigned f = 0; f < sizeof(fault_addrs) / sizeof(fault_addrs[0]); ++f) {
        auto fc = author(rng, cases + f);
        fc.memory.drop(fault_addrs[f]);
        if (!compare(cases + f, fc, native, reference, t)) return 1;
    }
    if (!census_mode) check_refusals(author(rng, 2u), native);
    report(cases, t, owner::coverage().load(), unsigned(owner::branch_count), mode);
    return 0;
} catch (const std::exception &e) {
    std::fprintf(stderr, "%s\n", e.what());
    return 1;
}
