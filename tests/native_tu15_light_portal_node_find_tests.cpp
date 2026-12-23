// Validate native TU1.5 portal visibility node chain search (1761B0).
#include "native_tu15_frame_misc_harness.hpp"
#include "pstencil/native_tu15_light_portal_node_find.hpp"

using namespace frame_misc_harness;
namespace owner = halo2::native_light_portal_node_find_detail;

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
    m.put(stack, 0x176200u);

    const std::uint32_t pool = 0x10010000u;
    for (std::uint32_t at = pool; at < pool + 12u * 0x6cu + 0x20u; at += 4u) m.put(at, 0u);

    const std::uint16_t target_key = std::uint16_t(0x100u + pick(0x100u));
    const unsigned scenario = n % 4u;
    std::uint16_t head = 0xffffu;
    if (scenario == 0u) {
        head = 0xffffu;
    } else if (scenario == 1u) {
        head = std::uint16_t(pick(8u));
        m.put(pool + 0xau + head * 0x6cu, target_key, 2);
        m.put(pool + 8u + head * 0x6cu, 0xffffu, 2);
    } else {
        const unsigned len = 2u + pick(5u);
        head = 0u;
        for (unsigned i = 0; i < len; ++i) {
            const std::uint16_t next = (i + 1u < len) ? std::uint16_t(i + 1u) : 0xffffu;
            const std::uint16_t key = (scenario == 2u && i + 1u == len) ? target_key : std::uint16_t(target_key + 1u + i);
            m.put(pool + 0xau + i * 0x6cu, key, 2);
            m.put(pool + 8u + i * 0x6cu, next, 2);
        }
    }

    random_abi(rng, c, stack);
    c.abi.gp[0] = (c.abi.gp[0] & 0xffff0000u) | head;
    c.abi.gp[2] = (c.abi.gp[2] & 0xffff0000u) | target_key;
    c.abi.gp[6] = pool;
    return c;
}

bool native(WorldState &s) {
    return owner::bridge(s, [](auto &v) { original::native_frame_misc_reference_1761b0(v); });
}
void reference(WorldState &s) { original::run_1761b0(s); }
} // namespace

int main(int argc, char **argv) try {
    const unsigned cases = argc > 1 ? unsigned(std::stoul(argv[1])) : 4000;
    const std::string mode = argc > 2 ? argv[2] : "";
    set_mode(mode, "HALO2_VERIFY_LIGHT_PORTAL_NODE_FIND");
    std::mt19937 rng(0x1761b0u + (census_mode ? 1u : 0u) + (mode == "verify" ? 2u : 0u));
    Totals t;
    for (unsigned n = 0; n < cases; ++n) {
        if (!compare(n, author(rng, n), native, reference, t)) return 1;
    }
    auto fc = author(rng, 2u);
    fc.memory.drop(0x1001000au);
    if (!compare(cases, fc, native, reference, t)) return 1;
    if (!census_mode) check_refusals(author(rng, 1u), native);
    report(cases, t, owner::coverage().load(), unsigned(owner::branch_count), mode);
    return 0;
} catch (const std::exception &e) {
    std::fprintf(stderr, "%s\n", e.what());
    return 1;
}
