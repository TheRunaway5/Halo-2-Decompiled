// Validate native TU1.5 integer floor(log2(x)) helper (140E80) against its
// source body in source_renderer_debug_storage_tu15_generated.cpp.
#include "native_tu15_frame_misc_harness.hpp"
#include "rendering/renderer/native_tu15_floor_log2_u32.hpp"

using namespace frame_misc_harness;
namespace owner = halo2::native_floor_log2_u32_detail;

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
    const unsigned shape = n % 5u;
    const auto stack = 0x20010200u + pick(32u) * 4u;
    for (std::uint32_t at = stack - 0x20u; at < stack + 0x20u; at += 4u)
        m.put(at, std::uint32_t(rng()));
    m.put(stack + 0u, 0x140f00u);

    std::uint32_t val = 0u;
    switch (shape) {
    case 0: val = 0u; break;
    case 1: val = 1u; break;
    case 2: val = 1u << (1u + pick(31u)); break;
    case 3: val = 2u + pick(1024u); break;
    default: val = std::uint32_t(rng()) | 2u; break;
    }

    random_abi(rng, c, stack);
    c.abi.gp[1] = val;
    return c;
}

bool native(WorldState &s) {
    return owner::bridge(s, [](auto &v) { original::native_frame_misc_reference_140e80(v); });
}
void reference(WorldState &s) { original::run_140e80(s); }
} // namespace

int main(int argc, char **argv) try {
    const unsigned cases = argc > 1 ? unsigned(std::stoul(argv[1])) : 4000;
    const std::string mode = argc > 2 ? argv[2] : "";
    set_mode(mode, "HALO2_VERIFY_FLOOR_LOG2_U32");
    std::mt19937 rng(0x140e80u + (census_mode ? 1u : 0u) + (mode == "verify" ? 2u : 0u));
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
