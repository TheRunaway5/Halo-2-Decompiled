// Validate native TU1.5 portal cluster ring queue enqueue (1769F0).
#include "native_tu15_frame_misc_harness.hpp"
#include "pstencil/native_tu15_light_portal_queue_push.hpp"

using namespace frame_misc_harness;
namespace owner = halo2::native_light_portal_queue_push_detail;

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
    m.put(stack, 0x176b00u);

    const std::uint32_t queue = 0x10010000u + pick(8u) * 0x400u;
    for (std::uint32_t at = queue; at < queue + 0x220u; at += 4u) m.put(at, std::uint32_t(rng()));

    const std::uint32_t tail = (n % 3u == 0u) ? 0xffu : pick(0x100u);
    m.put(queue + 4u, tail);

    random_abi(rng, c, stack);
    c.abi.gp[0] = queue;
    return c;
}

bool native(WorldState &s) {
    return owner::bridge(s, [](auto &v) { original::native_frame_misc_reference_1769f0(v); });
}
void reference(WorldState &s) { original::run_1769f0(s); }
} // namespace

int main(int argc, char **argv) try {
    const unsigned cases = argc > 1 ? unsigned(std::stoul(argv[1])) : 4000;
    const std::string mode = argc > 2 ? argv[2] : "";
    set_mode(mode, "HALO2_VERIFY_LIGHT_PORTAL_QUEUE_PUSH");
    std::mt19937 rng(0x1769f0u + (census_mode ? 1u : 0u) + (mode == "verify" ? 2u : 0u));
    Totals t;
    for (unsigned n = 0; n < cases; ++n) {
        if (!compare(n, author(rng, n), native, reference, t)) return 1;
    }
    auto fc = author(rng, cases);
    fc.memory.drop(fc.abi.gp[0] + 4u);
    if (!compare(cases, fc, native, reference, t)) return 1;
    if (!census_mode) check_refusals(author(rng, 0u), native);
    report(cases, t, owner::coverage().load(), unsigned(owner::branch_count), mode);
    return 0;
} catch (const std::exception &e) {
    std::fprintf(stderr, "%s\n", e.what());
    return 1;
}
