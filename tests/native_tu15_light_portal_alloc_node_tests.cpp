// Validate native TU1.5 portal visibility node allocator (175A10).
#include "native_tu15_frame_misc_harness.hpp"
#include "pstencil/native_tu15_light_portal_alloc_node.hpp"

using namespace frame_misc_harness;
namespace owner = halo2::native_light_portal_alloc_node_detail;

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
    for (std::uint32_t at = stack - 0x60u; at < stack + 0x40u; at += 4u) m.put(at, std::uint32_t(rng()));
    m.put(stack, 0x175b00u);
    m.put(stack + 4u, std::uint32_t(rng()));
    m.put(stack + 8u, std::uint32_t(rng()));

    const std::uint32_t pool = 0x10010000u;
    const std::uint32_t src = 0x10020000u;
    // Populate node area + vertex pool area (pool+0x6c00..pool+0x7400) + src
    for (std::uint32_t at = pool; at < pool + 8u * 0x6cu + 0x40u; at += 4u) m.put(at, 0u);
    for (std::uint32_t at = pool + 0x6c00u; at < pool + 0x7400u; at += 4u) m.put(at, 0u);
    for (std::uint32_t at = src; at < src + 0x300u; at += 4u) m.put(at, std::uint32_t(rng()));

    const std::uint32_t node_idx = pick(6u);
    const std::uint32_t vert_pool_idx = pick(16u);
    const std::uint32_t vert_count = (n % 2u == 0u) ? 0u : (1u + pick(10u));
    m.put(pool, node_idx);
    m.put(pool + 0x6c04u, vert_pool_idx);
    m.put(src + 0x198u, vert_count);

    random_abi(rng, c, stack);
    c.abi.gp[0] = pool;
    c.abi.gp[3] = src;
    return c;
}

bool native(WorldState &s) {
    return owner::bridge(s, [](auto &v) { original::native_frame_misc_reference_175a10(v); });
}
void reference(WorldState &s) { original::run_175a10(s); }
} // namespace

int main(int argc, char **argv) try {
    const unsigned cases = argc > 1 ? unsigned(std::stoul(argv[1])) : 4000;
    const std::string mode = argc > 2 ? argv[2] : "";
    set_mode(mode, "HALO2_VERIFY_LIGHT_PORTAL_ALLOC_NODE");
    std::mt19937 rng(0x175a10u + (census_mode ? 1u : 0u) + (mode == "verify" ? 2u : 0u));
    Totals t;
    for (unsigned n = 0; n < cases; ++n) {
        if (!compare(n, author(rng, n), native, reference, t)) return 1;
    }
    auto fc = author(rng, 1u);
    fc.memory.drop(0x10010000u);
    if (!compare(cases, fc, native, reference, t)) return 1;
    if (!census_mode) check_refusals(author(rng, 1u), native);
    report(cases, t, owner::coverage().load(), unsigned(owner::branch_count), mode);
    return 0;
} catch (const std::exception &e) {
    std::fprintf(stderr, "%s\n", e.what());
    return 1;
}
