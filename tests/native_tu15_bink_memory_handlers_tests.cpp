// Validate native TU1.5 Bink memory allocator callbacks setter (377460) against
// its source body in source_bink_memory_startup_tu15_generated.cpp.
#include "native_tu15_frame_misc_harness.hpp"
#include "platform/media/native_tu15_bink_memory_handlers.hpp"

using namespace frame_misc_harness;
namespace owner = halo2::native_bink_memory_handlers_detail;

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
    const auto stack = 0x20010200u + pick(32u) * 4u;
    for (std::uint32_t at = stack - 0x20u; at < stack + 0x20u; at += 4u)
        m.put(at, std::uint32_t(rng()));
    m.put(0x49130cu, std::uint32_t(rng()));
    m.put(0x491310u, std::uint32_t(rng()));
    m.put(stack, 0x1589eeu);
    if ((n % 8u) == 7u) {
        m.denied_write = (pick(2u) == 0u) ? 0x49130cu : 0x491310u;
    }
    random_abi(rng, c, stack);
    return c;
}

bool native(WorldState &s) {
    return owner::bridge(s, [](auto &v) { original::native_frame_misc_reference_377460(v); });
}
void reference(WorldState &s) { original::run_377460(s); }
} // namespace

int main(int argc, char **argv) try {
    const unsigned cases = argc > 1 ? unsigned(std::stoul(argv[1])) : 4000;
    const std::string mode = argc > 2 ? argv[2] : "";
    set_mode(mode, "HALO2_VERIFY_BINK_MEMORY_HANDLERS");
    std::mt19937 rng(0x377460u + (census_mode ? 1u : 0u) + (mode == "verify" ? 2u : 0u));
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
